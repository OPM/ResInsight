#######################################################
#
# This file shows how to import properties for a
# grid case created with .ROFFASC files
#
# Same procedure can also be used for .GRDECL files
#
#######################################################


# Access to environment variables and path tools
import os

# Load ResInsight Processing Server Client Library
import rips

# Connect to ResInsight instance
resinsight = rips.Instance.find()

test_models_path = rips.test_models_path()

# Get the .roff case
roff_case_path = os.path.join(
    test_models_path, "reek/reek_box_grid_w_out_props.roffasc"
)

roff_case = resinsight.project.load_case(roff_case_path)

# PORO and EQLNUM should not be among available properties yet
print("Available properties:")
for prop in roff_case.available_properties(rips.PropertyType.INPUT_PROPERTY):
    print(prop)

# Import properties with file paths
poro_property_path = os.path.join(
    test_models_path, "reek/reek_box_PORO_property.roffasc"
)
eqlnum_property_path = os.path.join(
    test_models_path, "reek/reek_box_EQLNUM_property.roffasc"
)

imported_names = roff_case.import_properties(
    file_names=[poro_property_path, eqlnum_property_path]
)

print("Imported properties:")
for name in imported_names.values:
    print(name)

# PORO and EQLNUM should now be among available properties
print("Available properties:")
for prop in roff_case.available_properties(rips.PropertyType.INPUT_PROPERTY):
    print(prop)
