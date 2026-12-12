#!/usr/bin/env python3
"""Run the ResInsight performance tests and write the measured metrics to a JSON file.

The performance tests are the gtest tests named DISABLED_Perf_<Name>. Every test is run in its own
process, several times, and the metrics the tests record are read from the gtest result files.

See docs/performance-testing.md
"""

from __future__ import annotations

import argparse
import datetime
import json
import os
import platform
import statistics
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

SCHEMA_VERSION = 1
DEFAULT_FILTER = "*DISABLED_Perf_*"
PROPERTY_PREFIX = "perf."

# The thread count and the grid size affect the results, so the variables controlling them are stored with the result
RECORDED_ENVIRONMENT = [
    "OMP_NUM_THREADS",
    "OMP_PROC_BIND",
    "RESINSIGHT_PERF_GRID_NI",
    "RESINSIGHT_PERF_GRID_NJ",
    "RESINSIGHT_PERF_GRID_NK",
]


def resolve_executable(path: str) -> Path:
    exe = Path(path)
    if not exe.exists() and exe.with_suffix(".exe").exists():
        exe = exe.with_suffix(".exe")
    if not exe.exists():
        raise FileNotFoundError(f"Test executable not found: {path}")
    return exe.resolve()


def parse_test_list(text: str) -> list[str]:
    """Parse the output of --gtest_list_tests into full test names."""
    tests = []
    suite = None
    for line in text.splitlines():
        # Remove the comment gtest adds for parameterized tests
        content = line.split("#", 1)[0].rstrip()
        if not content:
            continue
        if not content.startswith(" "):
            suite = content if content.endswith(".") else None
        elif suite:
            tests.append(suite + content.strip())
    return tests


def list_tests(exe: Path, gtest_filter: str) -> list[str]:
    result = subprocess.run(
        [
            str(exe),
            "--gtest_list_tests",
            "--gtest_also_run_disabled_tests",
            f"--gtest_filter={gtest_filter}",
        ],
        capture_output=True,
        text=True,
        check=True,
    )
    return parse_test_list(result.stdout)


def display_name(test: str) -> str:
    return test.replace("DISABLED_Perf_", "").replace("DISABLED_", "")


def parse_gtest_xml(xml_file: Path) -> tuple[dict[str, tuple[str, float]], bool]:
    """Return the metrics of the tests in a gtest result file, and whether all tests passed.

    The metrics are returned as {metric name: (unit, value)}.
    """
    metrics = {}
    passed = True
    test_count = 0

    root = ET.parse(xml_file).getroot()
    for testcase in root.iter("testcase"):
        test_count += 1
        if testcase.find("failure") is not None or testcase.find("error") is not None:
            passed = False

        # Depending on the gtest version, the properties are attributes of the test case or separate elements
        properties = dict(testcase.attrib)
        for prop in testcase.iter("property"):
            properties[prop.get("name", "")] = prop.get("value", "")

        for key, value in properties.items():
            if not key.startswith(PROPERTY_PREFIX):
                continue
            name, _, unit = key[len(PROPERTY_PREFIX) :].rpartition(".")
            if not name:
                continue
            metrics[name] = (unit, float(value))

    return metrics, passed and test_count > 0


def run_test(
    exe: Path, test: str, xml_file: Path, timeout: float
) -> tuple[dict[str, tuple[str, float]], bool]:
    command = [
        str(exe),
        "--gtest_also_run_disabled_tests",
        f"--gtest_filter={test}",
        f"--gtest_output=xml:{xml_file}",
    ]
    try:
        result = subprocess.run(
            command, capture_output=True, text=True, timeout=timeout, check=False
        )
    except subprocess.TimeoutExpired:
        print(f"  TIMEOUT after {timeout:.0f} s")
        return {}, False

    if not xml_file.exists():
        print(result.stdout[-2000:])
        print(result.stderr[-2000:])
        return {}, False

    metrics, passed = parse_gtest_xml(xml_file)
    passed = passed and result.returncode == 0
    if not passed:
        print(result.stdout[-2000:])
        print(result.stderr[-2000:])
    return metrics, passed


def aggregate(unit: str, samples: list[float]) -> float:
    """Time is disturbed upwards by other activity, so the shortest time is the best estimate.
    Memory is sampled and can be off in both directions, so the median is used."""
    if unit == "s":
        return min(samples)
    return statistics.median(samples)


def git_output(arguments: list[str]) -> str:
    try:
        result = subprocess.run(
            ["git", *arguments],
            capture_output=True,
            text=True,
            check=True,
            cwd=Path(__file__).resolve().parent,
        )
        return result.stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


def machine_info(name: str | None) -> dict:
    return {
        "name": name or platform.node(),
        "os": platform.platform(),
        "cpu": platform.processor(),
        "logical_cores": os.cpu_count(),
    }


def tests_from_verdict(verdict_file: Path) -> list[str]:
    verdict = json.loads(verdict_file.read_text(encoding="utf-8"))
    return sorted(
        {item["id"].rsplit(":", 1)[0] for item in verdict.get("regressions", [])}
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--exe", required=True, help="Path to the ResInsight-tests executable"
    )
    parser.add_argument("--out", required=True, help="JSON file to write the result to")
    parser.add_argument(
        "--repeat",
        type=int,
        default=5,
        help="Number of times every test is run (default 5)",
    )
    parser.add_argument(
        "--filter",
        default=DEFAULT_FILTER,
        help=f"gtest filter (default {DEFAULT_FILTER})",
    )
    parser.add_argument(
        "--machine", help="Machine name stored with the result (default the host name)"
    )
    parser.add_argument(
        "--commit",
        help="Commit SHA stored with the result (default HEAD of this repository)",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=1800,
        help="Timeout in seconds for one run of one test",
    )
    parser.add_argument(
        "--tests-from-verdict",
        help="Only run the tests with regressions in this verdict file from compare_perf_results.py. "
        "Nothing is run or written if there are no regressions.",
    )
    args = parser.parse_args(argv)

    exe = resolve_executable(args.exe)
    tests = list_tests(exe, args.filter)

    if args.tests_from_verdict:
        flagged = tests_from_verdict(Path(args.tests_from_verdict))
        if not flagged:
            print("No regressions to run again")
            return 0
        tests = [test for test in tests if display_name(test) in flagged]

    if not tests:
        print(f"No tests match the filter {args.filter}", file=sys.stderr)
        return 1

    print(f"Running {len(tests)} performance tests, {args.repeat} times each")

    samples: dict[str, dict] = {}
    failed_tests: set[str] = set()

    with tempfile.TemporaryDirectory() as temp_dir:
        # All tests are run once before the next repetition, to spread the samples of a test in time
        for repetition in range(args.repeat):
            for index, test in enumerate(tests):
                print(
                    f"[{repetition + 1}/{args.repeat}] {display_name(test)}", flush=True
                )
                xml_file = Path(temp_dir) / f"result_{repetition}_{index}.xml"
                metrics, passed = run_test(exe, test, xml_file, args.timeout)
                if not passed:
                    print("  FAILED")
                    failed_tests.add(display_name(test))
                for name, (unit, value) in metrics.items():
                    metric_id = f"{display_name(test)}:{name}"
                    samples.setdefault(metric_id, {"unit": unit, "samples": []})[
                        "samples"
                    ].append(value)

    metrics_out = {}
    for metric_id in sorted(samples):
        unit = samples[metric_id]["unit"]
        values = samples[metric_id]["samples"]
        metrics_out[metric_id] = {
            "unit": unit,
            "value": aggregate(unit, values),
            "samples": values,
        }

    result = {
        "schema": SCHEMA_VERSION,
        "timestamp": datetime.datetime.now(datetime.timezone.utc).strftime(
            "%Y-%m-%dT%H:%M:%SZ"
        ),
        "commit": args.commit or git_output(["rev-parse", "HEAD"]),
        "commit_date": git_output(
            ["show", "-s", "--format=%cI", args.commit or "HEAD"]
        ),
        "machine": machine_info(args.machine),
        "environment": {
            name: os.environ[name]
            for name in RECORDED_ENVIRONMENT
            if name in os.environ
        },
        "repeat": args.repeat,
        "failed_tests": sorted(failed_tests),
        "metrics": metrics_out,
    }

    out_file = Path(args.out)
    out_file.parent.mkdir(parents=True, exist_ok=True)
    out_file.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")

    print(f"\n{len(metrics_out)} metrics written to {out_file}")
    for metric_id, metric in metrics_out.items():
        print(f"  {metric_id:95s} {metric['value']:12.4f} {metric['unit']}")

    if failed_tests:
        print(
            f"\n{len(failed_tests)} tests failed: {', '.join(sorted(failed_tests))}",
            file=sys.stderr,
        )
        return 1
    if not metrics_out:
        print("No metrics were recorded", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
