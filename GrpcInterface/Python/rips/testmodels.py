import os


def test_models_path() -> str:
    """Get the path to the ResInsight TestModels folder

    The folder is taken from the environment variable RESINSIGHT_TESTMODELS. If it
    is not set, the TestModels folder next to the ResInsight executable given by
    RESINSIGHT_EXECUTABLE is used. The TestModels are installed there when
    ResInsight is built with RESINSIGHT_BUNDLE_TESTMODELS.

    Returns:
        Path to the TestModels folder
    """
    path = os.environ.get("RESINSIGHT_TESTMODELS")
    if path:
        return path

    executable = os.environ.get("RESINSIGHT_EXECUTABLE")
    if not executable:
        raise RuntimeError(
            "Set RESINSIGHT_TESTMODELS to the TestModels folder, or "
            "RESINSIGHT_EXECUTABLE to a ResInsight installation with bundled TestModels"
        )
    return os.path.join(os.path.dirname(executable), "TestModels")
