import glob
import os
import shutil
import sys
import tempfile

import pytest

sys.path.insert(1, os.path.join(sys.path[0], "../../"))

import dataroot
import rips

ENSEMBLE_GLOB = dataroot.PATH + "/Case_with_10_timesteps/Real*/*.EGRID"

# Cell centers (x, y) in the Brugge grid
TARGETS_XY = [
    (-6072.5, 15744.1),
    (-9725.9, 17654.3),
    (-13337.1, 19723.6),
]
TARGET_DEPTH = 6000.0


def _create_ensemble(rips_instance):
    file_names = sorted(glob.glob(ENSEMBLE_GLOB))
    assert len(file_names) > 1
    ensemble = rips_instance.project.create_reservoir_grid_ensemble(
        file_names=file_names, grouping_mode=rips.GroupingMode.None_
    )
    return ensemble


def _add_k_filter(ensemble, name, start_k, cell_count_k):
    combined = ensemble.data_filter_collection().add_combined_filter(name=name)
    combined.add_range_filter(
        name=name + " range", start_k=start_k, cell_count_k=cell_count_k
    )
    return combined


def _create_well_path_ensemble(
    rips_instance, ensemble, cell_filter, depth=TARGET_DEPTH
):
    well_path = rips_instance.project.well_path_collection().add_new_object(
        rips.WellPathEnsemble
    )
    well_path.name = "Ensemble Well"
    well_path.grid_ensemble = ensemble
    well_path.cell_filter = cell_filter
    well_path.update()

    geometry = well_path.well_path_geometry()
    for x, y in TARGETS_XY:
        geometry.append_well_target([x, y, depth], absolute=True)
    geometry.update()
    return well_path


def _depths_at_targets(well_path, case=None):
    trajectory = well_path.trajectory_properties(resampling_interval=1.0, case=case)
    xs = trajectory["coordinate_x"]
    ys = trajectory["coordinate_y"]
    zs = trajectory["coordinate_z"]

    depths = []
    for tx, ty in TARGETS_XY:
        closest = min(
            range(len(xs)), key=lambda i: (xs[i] - tx) ** 2 + (ys[i] - ty) ** 2
        )
        depths.append(abs(zs[closest]))
    return depths


def _target_depths(well_path):
    geometry = well_path.well_path_geometry()
    offset = geometry.reference_point[2]
    return [offset + t.target_point[2] for t in geometry.well_path_targets()]


def test_well_path_ensemble(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)

    well_path.perforation_filter = zone
    well_path.update()
    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed

    # The well path is a single well in the well path collection
    assert len(rips_instance.project.well_paths()) == 1

    # The default well targets are not modified
    assert [abs(d) for d in _target_depths(well_path)] == pytest.approx(
        [TARGET_DEPTH] * len(TARGETS_XY), abs=0.01
    )
    for depth in _depths_at_targets(well_path):
        assert depth == pytest.approx(TARGET_DEPTH, abs=0.5)

    cases = ensemble.descendants(rips.EclipseCase)
    assert len(cases) > 1
    realization_depths = []
    for case in cases:
        depths = _depths_at_targets(well_path, case)
        # Layers K3-4 are located between ~5960 m and ~6110 m in the Brugge model
        for depth in depths:
            assert 5940.0 < depth < 6130.0
        realization_depths.append(depths)

    assert any(
        abs(depth - TARGET_DEPTH) > 1.0
        for depths in realization_depths
        for depth in depths
    )

    perforations = well_path.completions().perforations().perforations()
    assert len(perforations) == 1
    # The Brugge realizations use field units; the diameter is in feet.
    assert perforations[0].diameter == pytest.approx(0.709)
    assert perforations[0].end_measured_depth > perforations[0].start_measured_depth


def test_separate_case_with_same_grid_uses_default_geometry(
    rips_instance, initialize_test
):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well.compute()

    standalone = rips_instance.project.load_case(min(glob.glob(ENSEMBLE_GLOB)))
    assert standalone.id not in {
        case.id for case in ensemble.descendants(rips.EclipseCase)
    }
    outside = well.trajectory_properties(resampling_interval=20.0, case=standalone)
    default = well.trajectory_properties(resampling_interval=20.0)
    assert outside["coordinate_z"] == pytest.approx(default["coordinate_z"])


def test_well_path_ensemble_save_and_reopen(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.compute()

    with tempfile.TemporaryDirectory(prefix="rips") as tmpdirname:
        project_file = os.path.join(tmpdirname, "well_path_ensemble.rsp")
        rips_instance.project.save(project_file)
        project = rips_instance.project.open(project_file)

        well_path = project.well_path_by_name("Ensemble Well")
        assert well_path.is_computed
        for depth in _depths_at_targets(well_path):
            assert depth == pytest.approx(TARGET_DEPTH, abs=0.5)

        ensemble = project.descendants(rips.ReservoirGridEnsemble)[0]
        cases = ensemble.descendants(rips.EclipseCase)
        for case in cases:
            for depth in _depths_at_targets(well_path, case):
                assert 5940.0 < depth < 6130.0

        # Editing the zone recomputes trajectories without an explicit compute().
        previous_depths = _depths_at_targets(well_path, cases[0])
        range_filter = project.descendants(rips.CellRangeFilter)[0]
        range_filter.start_index_k = 5
        range_filter.update()
        well_path = project.well_path_by_name("Ensemble Well")
        assert well_path.is_computed
        assert _depths_at_targets(well_path, cases[0]) != pytest.approx(previous_depths)


def test_fraction_moves_targets(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    case = ensemble.descendants(rips.EclipseCase)[0]

    def depths_for_fraction(fraction):
        well_path.fraction = fraction
        well_path.update()
        return _depths_at_targets(well_path, case)

    bottom = depths_for_fraction(0.0)
    top = depths_for_fraction(1.0)

    # Computing again does not create new well paths
    assert len(rips_instance.project.well_paths()) == 1
    for top_depth, bottom_depth in zip(top, bottom):
        assert top_depth < bottom_depth


def test_perforation_covers_realization_md_ranges(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "Top layer", start_k=1, cell_count_k=1)
    well = _create_well_path_ensemble(rips_instance, ensemble, zone, depth=6100.0)
    geometry = well.well_path_geometry()
    geometry.use_auto_generated_target_at_sea_level = False
    geometry.update()
    geometry.md_at_first_target = 6100.0
    geometry.update()
    well.compute()

    cases = ensemble.descendants(rips.EclipseCase)
    mds = [
        well.trajectory_properties(resampling_interval=20.0, case=case)[
            "measured_depth"
        ]
        for case in [None, *cases]
    ]
    first_md = min(md[0] for md in mds)
    assert first_md < mds[0][0]
    interval = well.completions().perforations().perforations()[0]
    assert interval.start_measured_depth == pytest.approx(first_md)
    assert interval.end_measured_depth == pytest.approx(max(md[-1] for md in mds))


def test_missing_input_fails(rips_instance, initialize_test):
    well_path = rips_instance.project.well_path_collection().add_new_object(
        rips.WellPathEnsemble
    )
    well_path.grid_ensemble = None
    well_path.update()
    with pytest.raises(rips.RipsError):
        well_path.compute()


def test_no_filter_hit_fails(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    empty = ensemble.data_filter_collection().add_combined_filter(name="Empty")
    empty.add_range_filter(name="Outside", start_k=100, cell_count_k=1)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, empty)

    with pytest.raises(rips.RipsError):
        well_path.compute()

    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert not well_path.is_computed
    case = ensemble.descendants(rips.EclipseCase)[0]
    for depth in _depths_at_targets(well_path, case):
        assert depth == pytest.approx(TARGET_DEPTH, abs=0.5)


def test_deleting_cell_filter_uses_default_geometry(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.compute()

    case = ensemble.descendants(rips.EclipseCase)[0]
    assert any(
        abs(depth - TARGET_DEPTH) > 1.0 for depth in _depths_at_targets(well_path, case)
    )

    # Deleting the filter clears the reference without a field change notification
    zone.delete()

    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert not well_path.is_computed
    for depth in _depths_at_targets(well_path, case):
        assert depth == pytest.approx(TARGET_DEPTH, abs=0.5)


def _shorten_perforation(well_path):
    """A recompute resets the perforation interval to cover the whole well, so a shortened interval detects a
    recompute"""
    perforation = well_path.completions().perforations().perforations()[0]
    perforation.end_measured_depth = perforation.start_measured_depth + 1.0
    perforation.update()
    return perforation.end_measured_depth


def _perforation_end_md(rips_instance):
    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    return well_path.completions().perforations().perforations()[0].end_measured_depth


def test_perforation_filter_change_does_not_recompute(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.compute()
    end_md = _shorten_perforation(well_path)

    # The perforation filter does not change the trajectories, so the ensemble is not recomputed
    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    well_path.perforation_filter = zone
    well_path.update()

    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed
    perforation = well_path.completions().perforations().perforations()[0]
    assert perforation.cell_filter().name == "K3-4"
    assert _perforation_end_md(rips_instance) == pytest.approx(end_md)


def test_static_cell_filter_ignores_time_step(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.compute()
    end_md = _shorten_perforation(well_path)

    # The time step is only used by dynamic filters, so a value out of range is ignored, and the ensemble is not
    # recomputed
    for time_step in [1000, -1]:
        well_path = rips_instance.project.well_path_by_name("Ensemble Well")
        well_path.time_step = time_step
        well_path.update()
        assert _perforation_end_md(rips_instance) == pytest.approx(end_md)

        well_path.compute()
        well_path = rips_instance.project.well_path_by_name("Ensemble Well")
        assert well_path.is_computed
        end_md = _shorten_perforation(well_path)


def test_dynamic_cell_filter_rejects_time_step_out_of_range(
    rips_instance, initialize_test
):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    zone.add_property_filter(result_variable="SOIL", result_type="DYNAMIC_NATIVE")
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)

    well_path.time_step = 1000
    well_path.update()
    with pytest.raises(rips.RipsError, match="Time step 1000 is out of range"):
        well_path.compute()


def _compdat_lines(folder):
    lines = []
    for file_name in sorted(glob.glob(os.path.join(folder, "*"))):
        with open(file_name) as f:
            in_compdat = False
            for line in f:
                stripped = line.strip()
                if stripped.startswith("COMPDAT"):
                    in_compdat = True
                elif in_compdat and stripped == "/":
                    in_compdat = False
                elif in_compdat and stripped and not stripped.startswith("--"):
                    lines.append(stripped)
    return lines


def test_completion_export_per_realization(rips_instance, initialize_test, tmp_path):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.perforation_filter = zone
    well_path.update()
    well_path.compute()

    exported = []
    for index, case in enumerate(ensemble.descendants(rips.EclipseCase)):
        folder = tmp_path / f"real_{index}"
        folder.mkdir()
        case.export_completions(
            well_paths=[well_path], export_folder=str(folder), include_msw=False
        )
        lines = _compdat_lines(str(folder))
        assert len(lines) > 0
        # All perforated cells are inside the K3-4 zone (K1 and K2 columns of COMPDAT)
        for line in lines:
            values = line.split()
            assert 3 <= int(values[3]) <= 4
            assert 3 <= int(values[4]) <= 4
        exported.append(lines)

    assert any(lines != exported[0] for lines in exported[1:])


def test_perforation_extended_by_realization_computed_on_demand(
    rips_instance, initialize_test, tmp_path
):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.perforation_filter = zone
    well_path.update()
    well_path.compute()

    case = ensemble.descendants(rips.EclipseCase)[0]
    expected_folder = tmp_path / "expected"
    expected_folder.mkdir()
    case.export_completions(
        well_paths=[well_path], export_folder=str(expected_folder), include_msw=False
    )
    expected_lines = _compdat_lines(str(expected_folder))
    assert len(expected_lines) > 0

    # After reopening the project, the realization geometries are computed on demand. Reduce the perforation
    # interval to the start of the well, as for a realization added or reloaded after compute().
    project_file = str(tmp_path / "well_path_ensemble.rsp")
    rips_instance.project.save(project_file)
    project = rips_instance.project.open(project_file)

    well_path = project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed
    perforation = well_path.completions().perforations().perforations()[0]
    perforation.end_measured_depth = perforation.start_measured_depth + 1.0
    perforation.update()

    case = project.descendants(rips.ReservoirGridEnsemble)[0].descendants(
        rips.EclipseCase
    )[0]
    folder = tmp_path / "on_demand"
    folder.mkdir()
    case.export_completions(
        well_paths=[well_path], export_folder=str(folder), include_msw=False
    )
    assert _compdat_lines(str(folder)) == expected_lines

    md = well_path.trajectory_properties(resampling_interval=20.0, case=case)[
        "measured_depth"
    ]
    perforation = well_path.completions().perforations().perforations()[0]
    assert perforation.end_measured_depth == pytest.approx(md[-1])


def test_trajectory_for_realization_that_cannot_be_opened_fails(
    rips_instance, initialize_test, tmp_path
):
    # Copy the realizations, so the grid file of a realization can be removed
    source_root = os.path.dirname(os.path.dirname(ENSEMBLE_GLOB))
    for real in ["Real0", "Real10"]:
        shutil.copytree(os.path.join(source_root, real), tmp_path / real)

    file_names = sorted(glob.glob(str(tmp_path / "Real*" / "*.EGRID")))
    ensemble = rips_instance.project.create_reservoir_grid_ensemble(
        file_names=file_names, grouping_mode=rips.GroupingMode.None_
    )
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.compute()

    project_file = str(tmp_path / "well_path_ensemble.rsp")
    rips_instance.project.save(project_file)
    os.remove(file_names[0])
    project = rips_instance.project.open(project_file)

    well_path = project.well_path_by_name("Ensemble Well")
    cases = project.descendants(rips.ReservoirGridEnsemble)[0].descendants(
        rips.EclipseCase
    )
    missing = next(
        case
        for case in cases
        if os.path.normpath(case.file_path) == os.path.normpath(file_names[0])
    )
    with pytest.raises(rips.RipsError, match="Could not open the case"):
        well_path.trajectory_properties(resampling_interval=20.0, case=missing)


def test_well_path_ensemble_cannot_have_laterals(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "Zone", 3, 2)
    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)

    with pytest.raises(rips.RipsError, match="cannot have laterals"):
        well_path.append_lateral(tie_in_depth=100.0)


def _add_flat_surface(rips_instance, name, depth):
    surface_collection = rips_instance.project.descendants(rips.SurfaceCollection)[0]
    # Covers the targets with a margin
    return surface_collection.new_regular_surface(
        name=name,
        origin_x=-15000.0,
        origin_y=14000.0,
        depth=depth,
        nx=2,
        ny=2,
        increment_x=12000.0,
        increment_y=8000.0,
        rotation=0.0,
    )


def _assert_realization_depths(well_path, ensemble, expected_depth):
    for case in ensemble.descendants(rips.EclipseCase):
        for depth in _depths_at_targets(well_path, case):
            assert depth == pytest.approx(expected_depth, abs=1.0)


def test_two_surfaces_placement(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    top = _add_flat_surface(rips_instance, "Top", 5960.0)
    bottom = _add_flat_surface(rips_instance, "Bottom", 6080.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.TWO_SURFACES
    well_path.top_surface = top
    well_path.bottom_surface = bottom
    well_path.fraction = 0.25
    well_path.update()
    well_path.compute()

    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed
    _assert_realization_depths(well_path, ensemble, 6050.0)

    # Swapped surfaces define the same zone
    well_path.top_surface = bottom
    well_path.bottom_surface = top
    well_path.update()
    well_path.compute()
    _assert_realization_depths(well_path, ensemble, 6050.0)

    # Both references must remain connected after swapping their roles.
    top.depth = 6000.0
    top.update()
    _assert_realization_depths(well_path, ensemble, 6060.0)
    bottom.depth = 6040.0
    bottom.update()
    _assert_realization_depths(well_path, ensemble, 6030.0)


def test_surface_and_depth_offset_placement(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    surface = _add_flat_surface(rips_instance, "Surface", 5950.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.SURFACE_AND_OFFSET
    well_path.top_surface = surface
    well_path.depth_offset = 100.0
    well_path.fraction = 0.0
    well_path.update()
    well_path.compute()

    # A positive offset is below the surface, and fraction 0 is the bottom of the zone
    _assert_realization_depths(well_path, ensemble, 6050.0)

    # A negative offset is above the surface
    well_path.depth_offset = -100.0
    well_path.fraction = 1.0
    well_path.update()
    well_path.compute()
    _assert_realization_depths(well_path, ensemble, 5850.0)

    # Editing the referenced surface must invalidate cached trajectories without compute().
    surface.depth_offset = -50.0
    surface.update()
    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed
    _assert_realization_depths(well_path, ensemble, 5900.0)


def test_surface_placement_missing_surface_fails(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    top = _add_flat_surface(rips_instance, "Top", 5960.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.TWO_SURFACES
    well_path.top_surface = top
    well_path.update()

    with pytest.raises(rips.RipsError, match="No bottom surface selected"):
        well_path.compute()


def test_surface_placement_rejects_time_dependent_surface(
    rips_instance, initialize_test
):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    surface_collection = rips_instance.project.descendants(rips.SurfaceCollection)[0]
    fracture_file = os.path.abspath(
        dataroot.PATH
        + "/../ApplicationLibCode/UnitTests/TestData/RifVtkSurfaceImporter/dataset.pvd"
    )
    fracture = surface_collection.import_surface(file_name=fracture_file)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.SURFACE_AND_OFFSET
    well_path.top_surface = fracture
    well_path.depth_offset = 100.0
    well_path.update()

    with pytest.raises(rips.RipsError, match="time-dependent surface"):
        well_path.compute()


def test_surface_placement_rejects_nan_input(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    surface = _add_flat_surface(rips_instance, "Surface", 5950.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.SURFACE_AND_OFFSET
    well_path.top_surface = surface
    well_path.depth_offset = float("nan")
    well_path.update()
    with pytest.raises(rips.RipsError, match="The depth offset must be in the range"):
        well_path.compute()

    well_path.depth_offset = 100.0
    well_path.fraction = float("nan")
    well_path.update()
    with pytest.raises(rips.RipsError, match="The fraction must be in the range"):
        well_path.compute()


def test_cell_filter_edit_ignored_in_surface_placement(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    surface = _add_flat_surface(rips_instance, "Surface", 5950.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.SURFACE_AND_OFFSET
    well_path.top_surface = surface
    well_path.depth_offset = 100.0
    well_path.update()
    well_path.compute()
    _assert_realization_depths(well_path, ensemble, 6000.0)

    range_filter = rips_instance.project.descendants(rips.CellRangeFilter)[0]
    range_filter.start_index_k = 5
    range_filter.update()

    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed
    _assert_realization_depths(well_path, ensemble, 6000.0)


def test_deleting_placement_surface_invalidates_ensemble(
    rips_instance, initialize_test
):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    surface = _add_flat_surface(rips_instance, "Surface", 5950.0)
    other = _add_flat_surface(rips_instance, "Other", 5900.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.SURFACE_AND_OFFSET
    well_path.top_surface = surface
    well_path.depth_offset = 100.0
    well_path.update()
    well_path.compute()
    _assert_realization_depths(well_path, ensemble, 6000.0)

    # Deleting a surface that is not used for the placement keeps the trajectories
    other.delete()
    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert well_path.is_computed

    # The trajectories placed relative to a deleted surface are no longer valid
    surface.delete()
    well_path = rips_instance.project.well_path_by_name("Ensemble Well")
    assert not well_path.is_computed
    with pytest.raises(rips.RipsError, match="No surface selected"):
        well_path.compute()


def test_surface_placement_save_and_reopen(rips_instance, initialize_test):
    ensemble = _create_ensemble(rips_instance)
    zone = _add_k_filter(ensemble, "K3-4", start_k=3, cell_count_k=2)
    top = _add_flat_surface(rips_instance, "Top", 5960.0)
    bottom = _add_flat_surface(rips_instance, "Bottom", 6080.0)

    well_path = _create_well_path_ensemble(rips_instance, ensemble, zone)
    well_path.placement_type = rips.PlacementType.TWO_SURFACES
    well_path.top_surface = top
    well_path.bottom_surface = bottom
    well_path.fraction = 0.25
    well_path.update()
    well_path.compute()

    with tempfile.TemporaryDirectory(prefix="rips") as tmpdirname:
        project_file = os.path.join(tmpdirname, "well_path_ensemble.rsp")
        rips_instance.project.save(project_file)
        project = rips_instance.project.open(project_file)

        # The realization geometries are computed on demand, which loads the surfaces
        well_path = project.well_path_by_name("Ensemble Well")
        assert well_path.is_computed
        assert well_path.placement_type == rips.PlacementType.TWO_SURFACES
        ensemble = project.descendants(rips.ReservoirGridEnsemble)[0]
        _assert_realization_depths(well_path, ensemble, 6050.0)
