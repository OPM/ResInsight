# ResInsight Processing Server - rips

A Python interface for the ResInsight visualization and post-processing suite for Reservoir Simulations

[Learn More](https://www.resinsight.org)

## Running the examples

The scripts in `rips/PythonExamples` are run by `rips/tests/test_examples.py` against a ResInsight instance started by pytest. Run it from the `rips` folder:

```
RESINSIGHT_EXECUTABLE=<build>/ResInsight python -m pytest tests/test_examples.py --console
```

Examples locate test data with `rips.test_models_path()`. It uses the `RESINSIGHT_TESTMODELS` environment variable, falling back to a `TestModels` folder next to the ResInsight executable. Examples that cannot run in CI are listed with a reason in `SKIPPED_EXAMPLES` in the test. Examples that start their own ResInsight instance are listed in `LAUNCHING_EXAMPLES` and are skipped unless `RIPS_RUN_LAUNCHING_EXAMPLES` is set, because they hang on headless CI runners.

Each example runs in a separate Python process through `rips/tests/example_runner.py`, with the pytest temporary folder as working directory, home folder and temporary folder (`HOME`, `USERPROFILE`, `TMPDIR`, `TEMP`, `TMP`). The script folder is `sys.path[0]`, as when the script is run directly. ResInsight instances or other processes an example leaves running are stopped when it finishes, and the whole process tree is stopped if it exceeds the timeout.

A new example runs by default and must exit with code 0. If it needs another start state, command line arguments, or data that is not in TestModels, register it in `SETUP_OVERRIDES`, `EXAMPLE_ARGUMENTS` or `SKIPPED_EXAMPLES` in `test_examples.py`. Examples that start ResInsight themselves should shut it down in a `try/finally`.
