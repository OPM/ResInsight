#!/usr/bin/env python3
"""Compare a performance test result with a baseline, and report the metrics that have degraded.

The baseline is either another result file (--baseline), or the history of earlier results from the
same machine (--history-root). With a history, the baseline of a metric is the median of the last
results where the metric was not reported as a regression. A regression is therefore reported until
it is fixed, or until the new level is accepted with --accept.

See docs/performance-testing.md
"""

from __future__ import annotations

import argparse
import datetime
import json
import os
import platform
import statistics
import sys
from pathlib import Path

ACCEPTED_FILE_NAME = "accepted.json"


def load_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8-sig"))


def write_json(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def machine_folder(history_root: Path, machine: str) -> Path:
    return history_root / machine


def load_history(folder: Path) -> list[dict]:
    """The earlier results of a machine, oldest first."""
    if not folder.is_dir():
        return []
    results = [
        load_json(path)
        for path in folder.glob("*.json")
        if path.name != ACCEPTED_FILE_NAME
    ]
    return sorted(results, key=lambda result: result["timestamp"])


def load_accepted(folder: Path) -> dict:
    path = folder / ACCEPTED_FILE_NAME
    return load_json(path) if path.exists() else {}


def flagged_metrics(result: dict) -> list[str]:
    return result.get("comparison", {}).get("regressions", [])


def excluded_metrics(result: dict) -> list[str]:
    """Metrics that must not be used in a baseline: regressions, and increases that were not confirmed."""
    comparison = result.get("comparison", {})
    return comparison.get("regressions", []) + comparison.get("unconfirmed", [])


def drop_failed_metrics(result: dict) -> dict:
    """Metrics of tests that failed are not reliable, and are removed."""
    failed = set(result.get("failed_tests", []))
    if not failed:
        return result
    cleaned = dict(result)
    cleaned["metrics"] = {
        metric_id: metric
        for metric_id, metric in result.get("metrics", {}).items()
        if metric_id.rsplit(":", 1)[0] not in failed
    }
    return cleaned


def baseline_from_history(
    history: list[dict], accepted: dict, window: int
) -> dict[str, dict]:
    """Baseline per metric: the median of the last `window` values not reported as a regression.

    When a level is accepted, the results before `baseline_start` are not used, and the results up to
    `accepted_at` are used even if they were reported as regressions. Values are not combined across
    a change of unit.
    """
    baseline_start = accepted.get("baseline_start", "")
    accepted_at = accepted.get("accepted_at", "")

    values: dict[str, list[float]] = {}
    units: dict[str, str] = {}
    for result in history:
        if result["timestamp"] < baseline_start:
            continue
        excluded = (
            [] if result["timestamp"] <= accepted_at else excluded_metrics(result)
        )
        for metric_id, metric in result.get("metrics", {}).items():
            if metric_id in excluded:
                continue
            if units.get(metric_id, metric["unit"]) != metric["unit"]:
                values[metric_id] = []
            values.setdefault(metric_id, []).append(metric["value"])
            units[metric_id] = metric["unit"]

    return {
        metric_id: {
            "value": statistics.median(samples[-window:]),
            "count": len(samples[-window:]),
            "unit": units[metric_id],
        }
        for metric_id, samples in values.items()
    }


def baseline_from_result(result: dict) -> dict[str, dict]:
    return {
        metric_id: {"value": metric["value"], "count": 1, "unit": metric["unit"]}
        for metric_id, metric in result.get("metrics", {}).items()
    }


def is_above(current: float, baseline: float, threshold: float, floor: float) -> bool:
    """All metrics are lower-is-better. Small absolute differences are ignored, as they are mostly noise."""
    return current > baseline * (1.0 + threshold) and (current - baseline) > floor


def compare(
    current: dict,
    baseline: dict[str, dict],
    threshold: float,
    floors: dict[str, float],
    min_history: int,
) -> dict:
    rows = []
    for metric_id, metric in sorted(current.get("metrics", {}).items()):
        unit = metric["unit"]
        value = metric["value"]
        row = {
            "id": metric_id,
            "unit": unit,
            "current": value,
            "baseline": None,
            "change": None,
            "status": "new",
        }

        reference = baseline.get(metric_id)
        if (
            reference
            and reference["unit"] == unit
            and reference["count"] >= min_history
        ):
            base = reference["value"]
            floor = floors.get(unit, 0.0)
            row["baseline"] = base
            row["change"] = (value - base) / base if base > 0 else None
            if is_above(value, base, threshold, floor):
                row["status"] = "regression"
            elif is_above(base, value, threshold, floor):
                row["status"] = "improvement"
            else:
                row["status"] = "ok"
        rows.append(row)

    missing = sorted(set(baseline) - set(current.get("metrics", {})))

    return {
        "commit": current.get("commit", ""),
        "timestamp": current.get("timestamp", ""),
        "machine": current.get("machine", {}).get("name", ""),
        "threshold": threshold,
        "rows": rows,
        "regressions": [row for row in rows if row["status"] == "regression"],
        "unconfirmed": [],
        "unverified": [],
        "improvements": [row for row in rows if row["status"] == "improvement"],
        "new": [row["id"] for row in rows if row["status"] == "new"],
        "missing": missing,
        "failed_tests": current.get("failed_tests", []),
    }


def apply_confirmation(
    verdict: dict, confirmation: dict, threshold: float, floors: dict[str, float]
) -> None:
    """A regression is kept only if it is seen again when the test is run a second time.

    A regression that is not measured in the second run can neither be confirmed nor rejected. It is
    reported as unverified, and is not a regression.
    """
    confirmed = []
    for row in verdict["regressions"]:
        metric = confirmation.get("metrics", {}).get(row["id"])
        if metric is None or metric["unit"] != row["unit"]:
            row["status"] = "unverified"
            verdict["unverified"].append(row)
        elif is_above(
            metric["value"], row["baseline"], threshold, floors.get(row["unit"], 0.0)
        ):
            confirmed.append(row)
        else:
            row["status"] = "unconfirmed"
            row["second_run"] = metric["value"]
            verdict["unconfirmed"].append(row)
    verdict["regressions"] = confirmed


def format_value(value: float | None, unit: str) -> str:
    if value is None:
        return "-"
    return f"{value:.4g} {unit}"


def format_change(change: float | None) -> str:
    return "-" if change is None else f"{change * 100:+.1f} %"


def format_table(rows: list[dict]) -> list[str]:
    lines = ["| Metric | Baseline | Current | Change |", "|---|---:|---:|---:|"]
    for row in rows:
        lines.append(
            f"| `{row['id']}` | {format_value(row['baseline'], row['unit'])} "
            f"| {format_value(row['current'], row['unit'])} | {format_change(row['change'])} |"
        )
    return lines


def format_report(verdict: dict) -> str:
    lines = ["## Performance test result", ""]
    lines.append(f"- Commit: {verdict['commit'] or 'unknown'}")
    lines.append(f"- Machine: {verdict['machine'] or 'unknown'}")
    if verdict.get("last_unflagged_commit"):
        lines.append(
            f"- Last result without regressions: {verdict['last_unflagged_commit']}"
        )
    lines.append(f"- Threshold: {verdict['threshold'] * 100:.0f} %")
    lines.append("")

    if verdict["regressions"]:
        lines += [f"### Regressions ({len(verdict['regressions'])})", ""]
        lines += format_table(verdict["regressions"])
    else:
        lines.append("No regressions.")
    lines.append("")

    if verdict["failed_tests"]:
        lines += (
            ["### Failed tests", ""]
            + [f"- `{test}`" for test in verdict["failed_tests"]]
            + [""]
        )

    if verdict["unconfirmed"]:
        lines += (
            ["### Not confirmed by a second run", ""]
            + format_table(verdict["unconfirmed"])
            + [""]
        )

    if verdict["unverified"]:
        lines += (
            ["### Not measured in the second run, so not confirmed", ""]
            + format_table(verdict["unverified"])
            + [""]
        )

    if verdict["improvements"]:
        lines += (
            [f"### Improvements ({len(verdict['improvements'])})", ""]
            + format_table(verdict["improvements"])
            + [""]
        )

    if verdict["missing"]:
        lines += (
            ["### Metrics no longer reported", ""]
            + [f"- `{metric_id}`" for metric_id in verdict["missing"]]
            + [""]
        )

    if verdict["new"]:
        lines += (
            ["### Metrics without a baseline", ""]
            + [f"- `{metric_id}`" for metric_id in verdict["new"]]
            + [""]
        )

    lines += (
        ["<details><summary>All metrics</summary>", ""]
        + format_table(verdict["rows"])
        + ["", "</details>", ""]
    )
    return "\n".join(lines)


def history_file_name(result: dict) -> str:
    stamp = result["timestamp"].replace("-", "").replace(":", "")
    return f"{stamp}-{result.get('commit', '')[:8] or 'unknown'}.json"


def is_inconclusive(verdict: dict, previous: dict | None) -> bool:
    """The result cannot show that the metrics are within the threshold.

    That is when tests failed, regressions could not be verified, or a metric that was reported or
    not confirmed in the previous result is no longer reported.
    """
    previously_excluded = set(excluded_metrics(previous)) if previous else set()
    return bool(
        verdict["failed_tests"]
        or verdict["unverified"]
        or previously_excluded.intersection(verdict["missing"])
    )


def add_to_history(folder: Path, current: dict, verdict: dict) -> Path:
    annotated = dict(current)
    annotated["comparison"] = {
        "threshold": verdict["threshold"],
        "regressions": [row["id"] for row in verdict["regressions"]],
        "unconfirmed": [
            row["id"] for row in verdict["unconfirmed"] + verdict["unverified"]
        ],
        "inconclusive": verdict.get("inconclusive", False),
    }
    path = folder / history_file_name(current)
    write_json(path, annotated)
    return path


def accept_current_level(folder: Path, now: str) -> dict:
    """Accept the level of the latest results as the new baseline.

    The baseline starts at the first result of the latest unbroken series of results with regressions.
    """
    history = load_history(folder)
    if not history:
        raise ValueError(f"No results found in {folder}")

    start = history[-1]
    for result in reversed(history):
        if not flagged_metrics(result):
            break
        start = result

    accepted = {
        "baseline_start": start["timestamp"],
        "accepted_at": now,
        "commit": start.get("commit", ""),
    }
    write_json(folder / ACCEPTED_FILE_NAME, accepted)
    return accepted


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--current", help="Result file from run_perf_tests.py")
    parser.add_argument("--baseline", help="Result file to compare with")
    parser.add_argument(
        "--history-root", help="Folder with one folder of earlier results per machine"
    )
    parser.add_argument(
        "--threshold",
        type=float,
        default=0.15,
        help="Relative increase reported (default 0.15)",
    )
    parser.add_argument(
        "--window",
        type=int,
        default=10,
        help="Number of earlier results in the baseline (default 10)",
    )
    parser.add_argument(
        "--min-history",
        type=int,
        default=3,
        help="Earlier results required to report (default 3)",
    )
    parser.add_argument(
        "--min-seconds",
        type=float,
        default=0.01,
        help="Smallest time increase reported (default 0.01)",
    )
    parser.add_argument(
        "--min-mebibytes",
        type=float,
        default=10,
        help="Smallest memory increase reported (default 10)",
    )
    parser.add_argument(
        "--confirm", help="Result of a second run of the tests with regressions"
    )
    parser.add_argument("--report", help="Markdown file to write the report to")
    parser.add_argument("--verdict", help="JSON file to write the verdict to")
    parser.add_argument(
        "--add-to-history",
        action="store_true",
        help="Store the current result in the history",
    )
    parser.add_argument(
        "--fail-on-regression",
        action="store_true",
        help="Exit with code 2 if there are regressions",
    )
    parser.add_argument(
        "--accept",
        action="store_true",
        help="Accept the level of the latest results as the baseline",
    )
    parser.add_argument(
        "--machine", help="Machine name used with --accept (default the host name)"
    )
    args = parser.parse_args(argv)

    if args.accept:
        if not args.history_root:
            parser.error("--accept requires --history-root")
        folder = machine_folder(
            Path(args.history_root), args.machine or platform.node()
        )
        accepted = accept_current_level(folder, utc_now())
        print(
            f"Baseline of {folder.name} starts at {accepted['baseline_start']} ({accepted['commit'][:8]})"
        )
        return 0

    if not args.current or bool(args.baseline) == bool(args.history_root):
        parser.error("--current and one of --baseline and --history-root are required")

    current = drop_failed_metrics(load_json(Path(args.current)))
    floors = {"s": args.min_seconds, "MiB": args.min_mebibytes}

    history: list[dict] = []
    folder = None
    if args.baseline:
        baseline = baseline_from_result(load_json(Path(args.baseline)))
        min_history = 1
    else:
        folder = machine_folder(Path(args.history_root), current["machine"]["name"])
        history = load_history(folder)
        baseline = baseline_from_history(history, load_accepted(folder), args.window)
        min_history = args.min_history

    verdict = compare(current, baseline, args.threshold, floors, min_history)

    if args.confirm:
        # The second run only writes a result file when there are regressions to run again
        confirmation = (
            drop_failed_metrics(load_json(Path(args.confirm)))
            if Path(args.confirm).exists()
            else {}
        )
        apply_confirmation(verdict, confirmation, args.threshold, floors)

    unflagged = [result for result in history if not flagged_metrics(result)]
    verdict["last_unflagged_commit"] = (
        unflagged[-1].get("commit", "") if unflagged else ""
    )
    verdict["previous_run_flagged"] = bool(
        history
        and (
            flagged_metrics(history[-1])
            or history[-1].get("comparison", {}).get("inconclusive", False)
        )
    )
    verdict["inconclusive"] = is_inconclusive(verdict, history[-1] if history else None)

    report = format_report(verdict)
    print(report)

    if args.report:
        Path(args.report).write_text(report, encoding="utf-8")

        # In a GitHub workflow, the report is also shown as the job summary
        summary_file = os.environ.get("GITHUB_STEP_SUMMARY")
        if summary_file:
            with open(summary_file, "a", encoding="utf-8") as summary:
                summary.write(report + "\n")
    if args.verdict:
        write_json(Path(args.verdict), verdict)

    if args.add_to_history:
        if folder is None:
            parser.error("--add-to-history requires --history-root")
        print(f"Result stored in {add_to_history(folder, current, verdict)}")

    return 2 if args.fail_on_regression and verdict["regressions"] else 0


if __name__ == "__main__":
    sys.exit(main())
