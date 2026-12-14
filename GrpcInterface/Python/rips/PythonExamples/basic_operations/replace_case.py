# Load ResInsight Processing Server Client Library
import os

import rips

# Connect to ResInsight instance
resinsight = rips.Instance.find()
# Example code
print("ResInsight version: " + resinsight.version_string())

test_models_path = rips.test_models_path()

case = resinsight.project.case(case_id=0)
case.replace_grid(
    new_grid_file=os.path.join(
        test_models_path, "Case_with_10_timesteps", "Real0", "BRUGGE_0000.EGRID"
    )
)

# The project is reloaded, so retrieve the case object again
case = resinsight.project.case(case_id=0)
print("New case name: " + case.name)
