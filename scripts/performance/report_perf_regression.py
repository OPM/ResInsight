#!/usr/bin/env python3
"""Report the verdict of compare_perf_results.py in a GitHub issue, using the gh command line tool.

One open issue with the label 'performance-regression' is used. It is created when a regression is
found, and gets a comment for every following result with regressions. A comment is added when the
metrics are back within the threshold. The issue is closed by a person.

See docs/performance-testing.md
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

LABEL = "performance-regression"
ISSUE_TITLE = "Performance regression detected by the nightly performance tests"


def decide_action(verdict: dict, has_open_issue: bool) -> str:
    """Return create, comment, recovered or none."""
    if verdict.get("regressions"):
        return "comment" if has_open_issue else "create"
    # A run that failed tests or lacks metrics does not show that the metrics are back within the threshold
    if (
        has_open_issue
        and verdict.get("previous_run_flagged")
        and not verdict.get("inconclusive")
    ):
        return "recovered"
    return "none"


def run_url() -> str:
    server = os.environ.get("GITHUB_SERVER_URL")
    repository = os.environ.get("GITHUB_REPOSITORY")
    run_id = os.environ.get("GITHUB_RUN_ID")
    if server and repository and run_id:
        return f"{server}/{repository}/actions/runs/{run_id}"
    return ""


def compose_body(action: str, verdict: dict, report: str, repository: str) -> str:
    lines = []
    if action == "recovered":
        lines.append(
            "All metrics are back within the threshold. Close this issue if the regression is resolved."
        )
        lines.append("")
    else:
        lines.append(
            "The nightly performance tests report metrics that are slower or use more memory than the baseline."
        )
        lines.append("")
        first = verdict.get("last_unflagged_commit")
        last = verdict.get("commit")
        if first and last and repository:
            lines.append(
                f"Changes since the last result without regressions: https://github.com/{repository}/compare/{first}...{last}"
            )
            lines.append("")
        lines.append(
            "If the change is intended, accept the new level by running the *Performance Tests* workflow with "
            "*accept-baseline* checked. See `docs/performance-testing.md`."
        )
        lines.append("")

    url = run_url()
    if url:
        lines.append(f"Workflow run: {url}")
        lines.append("")

    lines.append(report)
    return "\n".join(lines)


def gh(arguments: list[str]) -> str:
    result = subprocess.run(
        ["gh", *arguments], capture_output=True, text=True, check=True
    )
    return result.stdout.strip()


def find_open_issue(repository: str) -> int | None:
    output = gh(
        [
            "issue",
            "list",
            "--repo",
            repository,
            "--label",
            LABEL,
            "--state",
            "open",
            "--json",
            "number",
            "--limit",
            "1",
        ]
    )
    issues = json.loads(output or "[]")
    return issues[0]["number"] if issues else None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--verdict", required=True, help="Verdict file from compare_perf_results.py"
    )
    parser.add_argument(
        "--report", required=True, help="Markdown report from compare_perf_results.py"
    )
    parser.add_argument(
        "--repo",
        default=os.environ.get("GITHUB_REPOSITORY"),
        help="Repository as owner/name",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Print what would be done, without changing anything",
    )
    args = parser.parse_args(argv)

    if not args.repo:
        parser.error("--repo is required when GITHUB_REPOSITORY is not set")

    verdict = json.loads(Path(args.verdict).read_text(encoding="utf-8"))
    report = Path(args.report).read_text(encoding="utf-8")

    issue = find_open_issue(args.repo)
    action = decide_action(verdict, issue is not None)
    print(f"Action: {action}" + (f" (issue #{issue})" if issue else ""))
    if action == "none":
        return 0

    body = compose_body(action, verdict, report, args.repo)
    if args.dry_run:
        print(body)
        return 0

    with tempfile.TemporaryDirectory() as temp_dir:
        body_file = Path(temp_dir) / "body.md"
        body_file.write_text(body, encoding="utf-8")

        if action == "create":
            gh(
                [
                    "label",
                    "create",
                    LABEL,
                    "--repo",
                    args.repo,
                    "--force",
                    "--color",
                    "D93F0B",
                    "--description",
                    "Reported by the nightly performance tests",
                ]
            )
            print(
                gh(
                    [
                        "issue",
                        "create",
                        "--repo",
                        args.repo,
                        "--title",
                        ISSUE_TITLE,
                        "--label",
                        LABEL,
                        "--body-file",
                        str(body_file),
                    ]
                )
            )
        else:
            print(
                gh(
                    [
                        "issue",
                        "comment",
                        str(issue),
                        "--repo",
                        args.repo,
                        "--body-file",
                        str(body_file),
                    ]
                )
            )

    return 0


if __name__ == "__main__":
    sys.exit(main())
