import sys
import os

sys.path.insert(1, os.path.join(sys.path[0], "../../"))
import rips

import dataroot


def _create_summary_plot(rips_instance):
    case_path = dataroot.PATH + "/flow_diagnostics_test/SIMPLE_SUMMARY2.SMSPEC"
    summary_case = rips_instance.project.import_summary_case(case_path)

    collection = rips_instance.project.descendants(rips.SummaryPlotCollection)[0]
    collection.new_summary_plot(summary_cases=[summary_case], address="FOPT")

    return rips_instance.project.descendants(rips.SummaryPlot)[-1]


def test_notes_assignment_updates_resinsight(rips_instance, initialize_test):
    """Assigning to notes is sent to ResInsight without calling update()."""
    plot = _create_summary_plot(rips_instance)
    assert plot.notes == ""

    plot.notes = "Checked against history, see [1, 2]"

    refetched = rips_instance.project.descendants(rips.SummaryPlot)[-1]
    assert refetched.notes == "Checked against history, see [1, 2]"


def test_notes_assignment_does_not_send_other_attributes(
    rips_instance, initialize_test
):
    """Only notes is sent; other local changes, including visibility, still require update()."""
    plot = _create_summary_plot(rips_instance)

    assert plot.visible()

    plot.plot_description = "Local change"
    # The local visibility must not be sent together with the notes
    plot.set_visible(False)
    plot.notes = "My notes"

    refetched = rips_instance.project.descendants(rips.SummaryPlot)[-1]
    assert refetched.notes == "My notes"
    assert refetched.plot_description != "Local change"
    assert refetched.visible()

    plot.set_visible(True)

    plot.update()

    refetched = rips_instance.project.descendants(rips.SummaryPlot)[-1]
    assert refetched.plot_description == "Local change"
    assert refetched.notes == "My notes"


def test_notes_for_object_without_notes_field(rips_instance, initialize_test):
    """Any object can hold notes, stored in the notes of the project."""
    collection = rips_instance.project.descendants(rips.WellLogPlotCollection)[0]
    assert collection.notes == ""

    collection.notes = "Notes on a collection"
    assert collection.notes == "Notes on a collection"

    refetched = rips_instance.project.descendants(rips.WellLogPlotCollection)[0]
    assert refetched.notes == "Notes on a collection"

    collection.notes = ""
    assert refetched.notes == ""


def test_notes_follow_changes_from_other_instances(rips_instance, initialize_test):
    """The notes are read from ResInsight, not cached in the Python object."""
    plot = _create_summary_plot(rips_instance)
    other = rips_instance.project.descendants(rips.SummaryPlot)[-1]

    plot.notes = "First"
    assert other.notes == "First"

    other.notes = "Second"
    assert plot.notes == "Second"

    # update() does not overwrite the notes with an old value
    plot.plot_description = "Changed"
    plot.update()
    assert other.notes == "Second"


def test_notes_in_wrapper_without_connection_stay_text():
    """Markdown that looks like a list or number is not converted to a Python value."""
    import PdmObject_pb2

    pb2_object = PdmObject_pb2.PdmObject(class_keyword="SummaryPlot")
    pb2_object.parameters["Notes"] = '"[1, 2]"'

    plot = rips.SummaryPlot(pb2_object, None)
    assert plot.notes == "[1, 2]"
    assert "Notes" not in plot._pb2_object.parameters

    # The message is not modified, and gives the same notes in a second wrapper
    assert rips.SummaryPlot(pb2_object, None).notes == "[1, 2]"

    plot.notes = "42"
    assert plot.notes == "42"
