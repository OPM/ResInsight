# Access to environment variables
import os
import tempfile

# Load ResInsight Processing Server Client Library
import rips

# Connect to ResInsight instance
resinsight = rips.Instance.launch()

try:
    test_models_path = rips.test_models_path()
    path_name = os.path.join(
        test_models_path, "TEST10K_FLT_LGR_NNC/TEST10K_FLT_LGR_NNC.EGRID"
    )

    # Load an example case
    case = resinsight.project.load_case(path_name)

    # Get a view, a case loaded from a script has no view until one is created
    views = case.views()
    view1 = views[0] if views else case.create_view()

    # Set the time step for view1 only
    view1.set_time_step(time_step=2)

    # Set cell result to SOIL
    view1.apply_cell_result(
        result_type=rips.PropertyType.DYNAMIC_NATIVE, result_variable="SOIL"
    )

    # Set export folder for snapshots
    export_folder = tempfile.mkdtemp()
    resinsight.set_export_folder(export_type="SNAPSHOTS", path=export_folder)

    # Export all snapshots
    resinsight.project.export_snapshots(width=800, height=600)

    # Export the cell result currently shown in the view
    view1.export_current_property(
        export_file=os.path.join(export_folder, "SOIL.grdecl")
    )
finally:
    # Always close the launched ResInsight instance
    resinsight.exit()
