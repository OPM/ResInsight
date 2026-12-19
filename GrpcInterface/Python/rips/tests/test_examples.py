"""Smoke-run every script in PythonExamples against a running ResInsight.

Each example is run in a separate Python process, connected to the ResInsight
instance started by conftest.py. An example passes when it exits with code 0.

Examples are run with a clean project and a case (TEST10K_FLT_LGR_NNC) loaded,
unless they are listed in SETUP_OVERRIDES or SKIPPED_EXAMPLES. A new example is
run by default, so it must either pass or be added to SKIPPED_EXAMPLES with a
reason.
"""

import os
import signal
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(1, os.path.join(sys.path[0], "../../"))
import rips

RIPS_DIR = Path(rips.__file__).resolve().parent
EXAMPLES_DIR = RIPS_DIR / "PythonExamples"
EXAMPLE_RUNNER = Path(__file__).resolve().with_name("example_runner.py")
TEST_MODELS_DIR = Path(
    os.environ.get("RESINSIGHT_TESTMODELS") or RIPS_DIR.parents[2] / "TestModels"
).resolve()
EXAMPLE_TIMEOUT_SECONDS = 300

# Examples that are not run, with the reason
SKIPPED_EXAMPLES: dict[str, str] = {
    "basic_operations/selected_cases.py": "Needs cases selected in the GUI",
    "case_and_grid_operations/add_formation_filter.py": "Needs a case with formation names",
    "case_and_grid_operations/case_grid_group_generated_results.py": (
        "Reading PORV from the first case of a new grid case group fails with 'No such result'"
    ),
    "case_and_grid_operations/create_corner_point_grid.py": "Needs xtgeo and Drogon test data that is not in TestModels",
    "case_and_grid_operations/set_flow_diagnostics_result.py": "Uses well names specific to another model",
    "experimental/well_path_ensemble.py": "Needs a reservoir grid ensemble",
    "experimental/well_target_mapping_ensemble.py": "Needs a reservoir grid ensemble",
    "export_and_plotting/ensemble_summary_data.py": "Needs a summary ensemble",
    "export_and_plotting/ensemble_summary_plot.py": "Needs a summary ensemble",
    "export_and_plotting/multiple_ensemble_summary_plot.py": "Needs two summary ensembles",
    "export_and_plotting/export_snapshots.py": "Snapshots need the GUI, tests run in console mode",
    "export_and_plotting/headless_plot_export.py": "Needs two summary ensembles",
    "export_and_plotting/summary_cases.py": "Needs a summary case",
    "export_and_plotting/summary_multi_plot_subplots.py": "Needs a summary case",
    "geomech/create_wbs_plot.py": "Needs a geomech case and a well path",
    "geomech/read_geomech_results.py": "Needs a geomech case file as argument",
    "geomech/select_geomech_cell_result.py": "Needs a geomech case",
    "instance_and_project_management/command_example.py": "Needs data from webviz-subsurface-testdata",
    "surfaces_and_visualization/generate_ensemble_surface.py": "Needs data from webviz-subsurface-testdata",
    "surfaces_and_visualization/generate_ensemble_surface_optimized.py": "Needs data from webviz-subsurface-testdata",
    "surfaces_and_visualization/surface_import.py": "Needs surface files that are not in TestModels",
    "surfaces_and_visualization/view_camera.py": "Needs a 3D viewer, tests run in console mode",
    "surfaces_and_visualization/view_example.py": "Needs the GUI and data from webviz-subsurface-testdata",
    "wells_and_fractures/create_and_export_stim_plan_model.py": "Needs StimPlan data that is not in TestModels",
    "wells_and_fractures/create_surface_from_thermal_fracture.py": "Needs numpy and thermal fracture data",
    "wells_and_fractures/generate_ensemble_of_well_logs.py": "Needs an ensemble and external data",
    "wells_and_fractures/import_fractures_on_well.py": "Needs StimPlan contour data that is not in TestModels",
    "wells_and_fractures/import_thermal_fracture_on_well.py": "Needs thermal fracture data that is not in TestModels",
    "wells_and_fractures/import_well_paths_and_logs.py": "Needs Norne well paths that are not in TestModels",
    "wells_and_fractures/import_wells_no_grouping.py": "Needs well path files that are not in TestModels",
}

# Examples that start their own ResInsight instance. They hang on headless CI
# runners, so they only run when RIPS_RUN_LAUNCHING_EXAMPLES is set.
LAUNCHING_EXAMPLES = {
    "export_and_plotting/headless_snapshot_export.py",
    "export_and_plotting/notes_report.py",
    "instance_and_project_management/launch_load_case_snapshot_exit.py",
    "instance_and_project_management/launch_with_commandline_options.py",
    "surfaces_and_visualization/view_rotate_animation.py",
}

# Examples that need another start state than a loaded TEST10K_FLT_LGR_NNC case:
# "empty": empty project
# "brugge": the BRUGGE_0000 case
# "well_path": loaded case with a well path
# "saved_project": loaded case in a project saved to a file
SETUP_OVERRIDES: dict[str, str] = {
    "basic_operations/case_info_streaming_example.py": "brugge",
    "basic_operations/replace_case.py": "saved_project",
    "wells_and_fractures/well_event_schedule.py": "well_path",
}

# Command line arguments for examples that require them. {test_models} is replaced
# with the TestModels folder.
EXAMPLE_ARGUMENTS: dict[str, list[str]] = {
    "experimental/simulator_events_lateral_connection.py": [
        "{test_models}/TEST10K_FLT_LGR_NNC"
    ],
}


def _example_files() -> list[str]:
    files = []
    for path in sorted(EXAMPLES_DIR.rglob("*.py")):
        relative = path.relative_to(EXAMPLES_DIR)
        if relative.parts[0] in ("sumo_bridge_api", "__pycache__"):
            continue
        files.append(relative.as_posix())
    return files


def _load_test_case(rips_instance):
    case_path = TEST_MODELS_DIR / "TEST10K_FLT_LGR_NNC" / "TEST10K_FLT_LGR_NNC.EGRID"
    case = rips_instance.project.load_case(path=str(case_path))
    if not case.views():
        case.create_view()


def _setup_project(rips_instance, setup, tmp_path):
    project = rips_instance.project
    if setup == "empty":
        return
    if setup == "brugge":
        case_path = TEST_MODELS_DIR / "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID"
        project.load_case(path=str(case_path))
        return

    _load_test_case(rips_instance)
    if setup == "well_path":
        well_path = TEST_MODELS_DIR / "TEST10K_FLT_LGR_NNC" / "wellpath_a.dev"
        project.import_well_paths(well_path_files=[str(well_path)])
    elif setup == "saved_project":
        project.save(str(tmp_path / "example_project.rsp"))
    else:
        assert setup == "case", f"Unknown setup {setup}"


def test_skipped_examples_exist():
    examples = set(_example_files())
    unknown = (
        set(SKIPPED_EXAMPLES)
        | set(LAUNCHING_EXAMPLES)
        | set(SETUP_OVERRIDES)
        | set(EXAMPLE_ARGUMENTS)
    ) - examples
    assert not unknown, f"Entries for examples that do not exist: {sorted(unknown)}"


def _kill_process_tree(process):
    """Kill a still running example runner and everything it started"""
    if sys.platform == "win32":
        subprocess.run(
            ["taskkill", "/F", "/T", "/PID", str(process.pid)],
            capture_output=True,
            check=False,
        )
    else:
        # The runner is the leader of its own process group
        os.killpg(process.pid, signal.SIGKILL)


def _run_example(command, **kwargs):
    """Like subprocess.run, but stops the whole process tree on timeout"""
    if sys.platform != "win32":
        kwargs["start_new_session"] = True
    with subprocess.Popen(command, **kwargs) as process:
        try:
            stdout, stderr = process.communicate(timeout=EXAMPLE_TIMEOUT_SECONDS)
        except subprocess.TimeoutExpired:
            _kill_process_tree(process)
            process.communicate()
            raise
    return subprocess.CompletedProcess(command, process.returncode, stdout, stderr)


@pytest.mark.parametrize("example", _example_files())
def test_example_runs(rips_instance, initialize_test, tmp_path, example):
    if example in SKIPPED_EXAMPLES:
        pytest.skip(SKIPPED_EXAMPLES[example])

    if example in LAUNCHING_EXAMPLES and not os.environ.get(
        "RIPS_RUN_LAUNCHING_EXAMPLES"
    ):
        pytest.skip(
            "Starts its own ResInsight instance, set RIPS_RUN_LAUNCHING_EXAMPLES to run"
        )

    _setup_project(rips_instance, SETUP_OVERRIDES.get(example, "case"), tmp_path)

    env = dict(os.environ)
    env["RESINSIGHT_GRPC_PORT"] = str(rips_instance.port)
    env["RESINSIGHT_TESTMODELS"] = str(TEST_MODELS_DIR)
    env["PYTHONPATH"] = os.pathsep.join(
        [str(RIPS_DIR.parent)] + env.get("PYTHONPATH", "").split(os.pathsep)
    )
    env["PYTHONIOENCODING"] = "utf-8"
    # Examples that write to the home folder must not touch the real one
    env["HOME"] = env["USERPROFILE"] = str(tmp_path)
    # Temporary export folders and files must end up in the managed folder too
    env["TMPDIR"] = env["TEMP"] = env["TMP"] = str(tmp_path)

    result = _run_example(
        [
            sys.executable,
            "-W",
            "error::DeprecationWarning",
            str(EXAMPLE_RUNNER),
            str(EXAMPLES_DIR / example),
            *[
                argument.format(test_models=TEST_MODELS_DIR)
                for argument in EXAMPLE_ARGUMENTS.get(example, [])
            ],
        ],
        cwd=tmp_path,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        errors="replace",
    )

    assert result.returncode == 0, (
        f"{example} exited with {result.returncode}\n"
        f"--- stdout ---\n{result.stdout[-3000:]}\n"
        f"--- stderr ---\n{result.stderr[-3000:]}"
    )
