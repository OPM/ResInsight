import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import compare_perf_results as cmp
import report_perf_regression as report
import run_perf_tests as run

FLOORS = {"s": 0.01, "MiB": 10.0}
METRIC = "Suite.Test:load"


def result(timestamp, value, flagged=False, unit="s", commit="abc"):
    data = {
        "timestamp": timestamp,
        "commit": commit,
        "machine": {"name": "perf-1"},
        "metrics": {METRIC: {"unit": unit, "value": value}},
    }
    if flagged:
        data["comparison"] = {"regressions": [METRIC]}
    return data


def day(number):
    return f"2026-01-{number:02d}T03:00:00Z"


def status(current_value, baseline, unit="s", threshold=0.15, min_history=3):
    verdict = cmp.compare(
        result(day(20), current_value, unit=unit),
        baseline,
        threshold,
        FLOORS,
        min_history,
    )
    return verdict["rows"][0]["status"]


def test_regression_above_threshold_is_reported():
    baseline = cmp.baseline_from_history(
        [result(day(d), 1.0) for d in range(1, 6)], {}, 10
    )

    assert status(1.10, baseline) == "ok"
    assert status(1.20, baseline) == "regression"
    assert status(0.80, baseline) == "improvement"


def test_small_absolute_difference_is_ignored():
    baseline = cmp.baseline_from_history(
        [result(day(d), 0.004) for d in range(1, 6)], {}, 10
    )
    assert status(0.008, baseline) == "ok"

    memory = cmp.baseline_from_history(
        [result(day(d), 20.0, unit="MiB") for d in range(1, 6)], {}, 10
    )
    assert status(28.0, memory, unit="MiB") == "ok"
    assert status(40.0, memory, unit="MiB") == "regression"


def test_too_short_history_gives_no_verdict():
    baseline = cmp.baseline_from_history(
        [result(day(1), 1.0), result(day(2), 1.0)], {}, 10
    )
    assert status(5.0, baseline) == "new"


def test_regression_does_not_become_the_baseline():
    history = [result(day(d), 1.0) for d in range(1, 6)]
    # A regression lasting longer than the window is still compared with the level before it
    history += [result(day(d), 2.0, flagged=True) for d in range(6, 20)]

    baseline = cmp.baseline_from_history(history, {}, 10)

    assert baseline[METRIC]["value"] == pytest.approx(1.0)
    assert status(2.0, baseline) == "regression"


def test_baseline_uses_the_last_results_in_the_window():
    history = [result(day(d), 5.0) for d in range(1, 4)] + [
        result(day(d), 1.0) for d in range(4, 9)
    ]
    assert cmp.baseline_from_history(history, {}, 5)[METRIC]["value"] == pytest.approx(
        1.0
    )


def test_accept_starts_the_baseline_at_the_first_flagged_result(tmp_path):
    folder = tmp_path / "perf-1"
    history = [result(day(d), 1.0) for d in range(1, 6)] + [
        result(day(d), 2.0, flagged=True) for d in range(6, 10)
    ]
    for item in history:
        cmp.write_json(folder / cmp.history_file_name(item), item)

    accepted = cmp.accept_current_level(folder, day(10))

    assert accepted["baseline_start"] == day(6)
    baseline = cmp.baseline_from_history(
        cmp.load_history(folder), cmp.load_accepted(folder), 10
    )
    assert baseline[METRIC]["value"] == pytest.approx(2.0)
    assert status(2.0, baseline) == "ok"
    assert status(3.0, baseline) == "regression"


def test_results_flagged_after_accept_are_not_used():
    accepted = {"baseline_start": day(6), "accepted_at": day(10)}
    history = [result(day(d), 2.0, flagged=True) for d in range(6, 10)] + [
        result(day(11), 4.0, flagged=True)
    ]

    assert cmp.baseline_from_history(history, accepted, 10)[METRIC][
        "value"
    ] == pytest.approx(2.0)


def test_confirmation_removes_a_regression_not_seen_again():
    baseline = cmp.baseline_from_result(result(day(1), 1.0))
    verdict = cmp.compare(result(day(2), 2.0), baseline, 0.15, FLOORS, 1)
    assert len(verdict["regressions"]) == 1

    cmp.apply_confirmation(verdict, result(day(2), 1.02), 0.15, FLOORS)
    assert verdict["regressions"] == []
    assert len(verdict["unconfirmed"]) == 1

    verdict = cmp.compare(result(day(2), 2.0), baseline, 0.15, FLOORS, 1)
    cmp.apply_confirmation(verdict, result(day(2), 1.9), 0.15, FLOORS)
    assert len(verdict["regressions"]) == 1


def test_regression_not_measured_in_second_run_is_not_confirmed():
    baseline = cmp.baseline_from_result(result(day(1), 1.0))
    verdict = cmp.compare(result(day(2), 2.0), baseline, 0.15, FLOORS, 1)

    cmp.apply_confirmation(verdict, {}, 0.15, FLOORS)

    assert verdict["regressions"] == []
    assert len(verdict["unverified"]) == 1
    assert cmp.is_inconclusive(verdict, None)


def test_unconfirmed_increase_does_not_become_the_baseline():
    history = [result(day(d), 1.0) for d in range(1, 6)]
    unconfirmed = result(day(6), 2.0)
    unconfirmed["comparison"] = {"regressions": [], "unconfirmed": [METRIC]}

    baseline = cmp.baseline_from_history(history + [unconfirmed], {}, 10)

    assert baseline[METRIC]["value"] == pytest.approx(1.0)
    assert baseline[METRIC]["count"] == 5


def test_metrics_of_failed_tests_are_dropped():
    current = result(day(2), 2.0)
    current["failed_tests"] = ["Suite.Test"]

    assert cmp.drop_failed_metrics(current)["metrics"] == {}


def test_unit_change_is_not_compared():
    baseline = cmp.baseline_from_history(
        [result(day(d), 1.0) for d in range(1, 6)], {}, 10
    )
    assert status(500.0, baseline, unit="MiB") == "new"

    mixed = [result(day(d), 1.0) for d in range(1, 6)] + [
        result(day(d), 500.0, unit="MiB") for d in range(6, 8)
    ]
    reference = cmp.baseline_from_history(mixed, {}, 10)[METRIC]
    assert reference["unit"] == "MiB"
    assert reference["count"] == 2


def test_missing_and_new_metrics_are_listed():
    baseline = {"Suite.Removed:load": {"value": 1.0, "count": 5, "unit": "s"}}
    verdict = cmp.compare(result(day(2), 1.0), baseline, 0.15, FLOORS, 3)

    assert verdict["missing"] == ["Suite.Removed:load"]
    assert verdict["new"] == [METRIC]
    assert "Suite.Removed:load" in cmp.format_report(verdict)


def test_history_is_written_with_the_regressions(tmp_path):
    current = result(day(2), 2.0, commit="0123456789abcdef")
    verdict = cmp.compare(
        current, cmp.baseline_from_result(result(day(1), 1.0)), 0.15, FLOORS, 1
    )

    path = cmp.add_to_history(tmp_path, current, verdict)

    assert path.name == "20260102T030000Z-01234567.json"
    assert cmp.flagged_metrics(cmp.load_history(tmp_path)[0]) == [METRIC]


def test_issue_action():
    regression = {"regressions": [{"id": METRIC}]}
    assert report.decide_action(regression, has_open_issue=False) == "create"
    assert report.decide_action(regression, has_open_issue=True) == "comment"
    assert (
        report.decide_action(
            {"regressions": [], "previous_run_flagged": True}, has_open_issue=True
        )
        == "recovered"
    )
    assert (
        report.decide_action(
            {"regressions": [], "previous_run_flagged": False}, has_open_issue=True
        )
        == "none"
    )
    assert report.decide_action({"regressions": []}, has_open_issue=False) == "none"
    assert (
        report.decide_action(
            {"regressions": [], "previous_run_flagged": True, "inconclusive": True},
            has_open_issue=True,
        )
        == "none"
    )


def test_parse_test_list():
    text = (
        "Some log line from the application\n"
        "RigMainGridImportPerformance.\n"
        "  DISABLED_Perf_SyntheticGridImportTimeAndMemory\n"
        "CaseCounts/RimEnsembleCurveFilterPerformanceTest.\n"
        "  DISABLED_Perf_ApplyFilterBySummaryValue/0  # GetParam() = 10\n"
    )
    tests = run.parse_test_list(text)

    assert tests == [
        "RigMainGridImportPerformance.DISABLED_Perf_SyntheticGridImportTimeAndMemory",
        "CaseCounts/RimEnsembleCurveFilterPerformanceTest.DISABLED_Perf_ApplyFilterBySummaryValue/0",
    ]
    assert (
        run.display_name(tests[1])
        == "CaseCounts/RimEnsembleCurveFilterPerformanceTest.ApplyFilterBySummaryValue/0"
    )


@pytest.mark.parametrize(
    "testcase",
    [
        '<testcase name="T" classname="S" perf.load.s="1.5" perf.peak_memory.MiB="200" />',
        (
            '<testcase name="T" classname="S"><properties><property name="perf.load.s" value="1.5"/>'
            '<property name="perf.peak_memory.MiB" value="200"/></properties></testcase>'
        ),
    ],
)
def test_parse_gtest_xml(tmp_path, testcase):
    xml_file = tmp_path / "result.xml"
    xml_file.write_text(
        f'<testsuites><testsuite name="S">{testcase}</testsuite></testsuites>',
        encoding="utf-8",
    )

    metrics, passed = run.parse_gtest_xml(xml_file)

    assert passed
    assert metrics == {"load": ("s", 1.5), "peak_memory": ("MiB", 200.0)}


def test_failed_test_is_detected(tmp_path):
    xml_file = tmp_path / "result.xml"
    xml_file.write_text(
        '<testsuites><testsuite name="S"><testcase name="T" classname="S"><failure message="x"/></testcase>'
        "</testsuite></testsuites>",
        encoding="utf-8",
    )
    assert run.parse_gtest_xml(xml_file)[1] is False


def test_time_uses_the_shortest_sample_and_memory_the_median():
    assert run.aggregate("s", [1.2, 1.0, 1.5]) == 1.0
    assert run.aggregate("MiB", [100.0, 300.0, 120.0]) == 120.0
