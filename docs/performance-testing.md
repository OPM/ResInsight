# Performance testing

ResInsight has a set of performance tests that measure time and memory use of selected operations. They are run every
night on a dedicated machine, and a GitHub issue is created when a metric degrades.

## Overview

| Part | Location |
|---|---|
| Performance tests | gtest tests named `DISABLED_Perf_<Name>` in `ApplicationLibCode/UnitTests` |
| Test helper | `ApplicationLibCode/UnitTests/RiaPerformanceTestTools.h` |
| Run the tests | `scripts/performance/run_perf_tests.py` |
| Compare with a baseline | `scripts/performance/compare_perf_results.py` |
| Create or update the issue | `scripts/performance/report_perf_regression.py` |
| Nightly workflow | `.github/workflows/performance-tests.yml` |
| History of results | Branch `perf-history`, folder `results/<machine>/` |

The tests are disabled in gtest, so they are not part of a normal run of `ResInsight-tests`. The scripts only use the
Python standard library.

## Run the tests locally

```powershell
python scripts/performance/run_perf_tests.py --exe build/ApplicationLibCode/UnitTests/ResInsight-tests --out result.json
```

Every test is run in its own process, 5 times by default (`--repeat`). The value of a time metric is the shortest of
the runs, and the value of a memory metric is the median. Use `--filter` to run a subset, for example
`--filter=*RigMainGridImportPerformance*`.

A single test can also be run directly, for example in a debugger or profiler:

```powershell
ResInsight-tests --gtest_also_run_disabled_tests --gtest_filter=*Perf_SyntheticGridImportTimeAndMemory*
```

Use an optimized build. The numbers from a Debug build are not relevant.

## Compare two builds

Run the tests with each build on the same machine, and compare the two result files:

```powershell
python scripts/performance/run_perf_tests.py --exe build-base/ApplicationLibCode/UnitTests/ResInsight-tests --out base.json
python scripts/performance/run_perf_tests.py --exe build/ApplicationLibCode/UnitTests/ResInsight-tests --out head.json
python scripts/performance/compare_perf_results.py --baseline base.json --current head.json
```

The report lists the metrics that are more than 15 % above the baseline (`--threshold`). Differences below 0.01 s and
10 MiB are ignored (`--min-seconds`, `--min-mebibytes`), as they are mostly noise. Add `--fail-on-regression` to get
exit code 2 when there are regressions.

## Write a performance test

- Name the test `DISABLED_Perf_<Name>`. The runner script finds the tests by this name.
- Use synthetic data, or data tracked in `TestModels` or `ApplicationLibCode/UnitTests/TestData`. The test must run
  unattended on any machine.
- Report the results with `RiaPerformanceTestTools::recordSeconds()` and `recordMebibytes()`. The metric name can
  contain letters, digits and underscore.
- Check the result of the operation, so a test that no longer measures what it is intended to measure fails.
- A measurement of at least 0.1 s is easier to follow over time. Measurements below 0.01 s are not reported as
  regressions.

```cpp
TEST( RigMyTools, DISABLED_Perf_ComputeSomething )
{
    auto input = createLargeInput();

    size_t       resultCount = 0;
    const double seconds     = RiaPerformanceTestTools::bestOfSeconds( 3, [&]() { resultCount = RigMyTools::compute( input ).size(); } );

    EXPECT_EQ( input.size(), resultCount );

    RiaPerformanceTestTools::recordSeconds( "compute", seconds );
}
```

Memory use is measured with `currentResidentBytes()` and `PeakMemorySampler`, and is reported as the increase from
before the operation. See `RigMainGridImportPerformance-Test.cpp`.

## Nightly run

The workflow *Performance Tests* runs every night on the self-hosted runner with the label `resinsight-perf`:

1. Build `ResInsight-tests` from `dev` in Release.
2. Run the performance tests.
3. Compare the result with the history of the machine on the branch `perf-history`.
4. Run the tests with regressions a second time. A regression is only reported if it is seen in both runs. A
   regression that is not measured in the second run is reported as not confirmed.
5. Store the result on `perf-history`.
6. Report regressions in the open issue with the label `performance-regression`. The issue is created if it does not
   exist. A comment is added when all metrics are back within the threshold. No such comment is added after a run
   with failed tests, or without a metric that was reported earlier. The issue is closed by a person.

The workflow fails if a performance test fails. The results of the other tests are still compared and reported, and the
metrics of the failed tests are not stored. The workflow does not fail on a regression.

### Baseline

The baseline of a metric is the median of the last 10 results from the same machine where the metric was not reported
as a regression, or as an increase that was not confirmed by the second run. A regression is therefore reported every
night until it is fixed. It does not become the new baseline over time. Nothing is reported for a metric before it has
3 earlier results. A metric that changes unit starts a new baseline.

An improvement moves the baseline by itself after a few nights.

### Accept a new level

If a slower or more memory-demanding result is intended, start the workflow *Performance Tests* manually with
*accept-baseline* checked. The baseline then starts at the first result of the regression. The tests are not run.

### Find the cause of a regression

The issue has a link to the changes between the last result without regressions and the reported result. Build the
two commits locally and use [Compare two builds](#compare-two-builds) to reproduce, and to verify a fix.

## Set up the machine

The machine must be reserved for the performance tests when they run. Other activity on the machine gives slower
results, and false regressions.

- Register the machine as a self-hosted runner in OPM/ResInsight with the label `resinsight-perf`. This requires
  admin access to the repository.
- Install the build tools in [agents/build.md](agents/build.md), Python 3.11 or later, Git and the GitHub CLI (`gh`).
- Set the environment variable `CMAKE_PREFIX_PATH` to the Qt installation for the runner.
- Disable sleep, and schedule virus scans, updates and backups outside the time of the nightly run. Use a fixed power
  plan without CPU throttling.
- The number of threads affects the results. To use a fixed number, set `OMP_NUM_THREADS` for the runner. The value is
  stored with the result.
- Create the branch `perf-history` once, before the first run:

  ```bash
  git switch --orphan perf-history
  git commit --allow-empty -m "History of performance test results"
  git push origin perf-history
  ```

The workflow is only started by the schedule, or manually by a person with write access. Do not add `pull_request` or
`push` as triggers. A self-hosted runner in a public repository must not run code from forks.

Results from different machines are never compared. A new or changed machine starts a new history.
