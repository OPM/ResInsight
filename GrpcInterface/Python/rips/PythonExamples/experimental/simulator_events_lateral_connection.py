#!/usr/bin/env python3

"""
Example: connecting a lateral to its parent well at an explicit depth (issue #15274).

A MAIN well (branch 1) has a SEGMENT interval and a PERFORATION at MD 3600-3610,
and a lateral LAT (branch 2) is tied in at MD 3400, above the first segment of MAIN.
LAT has a SEGMENT from its tie-in (3400) to 3600, and a SEGMENT and PERFORATION at
MD 3600-3610. The WELSEGS export should give:

- TOP_LENGTH moved up to the tie-in MD (3400), with branch 2 connected to the well
  heel (segment 1) at that depth, instead of the nearest existing branch 1 segment.
  No segment is added at 3400 on branch 1, as the heel is located there.
- segments at exactly 3600 and 3610 on both branches, without segments in the
  middle of the 3600-3610 interval (3605) or in the middle of 3400-3600 (3500)

The script loads the TEST10K_FLT_LGR_NNC case from the test models. Run it against
a running ResInsight instance, optionally with the model folder as the argument.
"""

import os
import sys

import rips
import rips.simulator_events

TIE_IN_MD = 3400.0

SIMULATOR_EVENTS = """\
SIMEVENTS 1.3
UNIT METRIC

WELL "{main}"
  2024-01-01  SEGMENT      MDSTART=3600  MDEND=3610
  2024-01-01  PERFORATION  MDSTART=3600  MDEND=3610

WELL "{lateral}"
  2024-01-01  SEGMENT      MDSTART=3400  MDEND=3600
  2024-01-01  SEGMENT      MDSTART=3600  MDEND=3610  INNER_DIAMETER=0.1
  2024-01-01  PERFORATION  MDSTART=3600  MDEND=3610
"""


def create_wells(project):
    """Create MAIN with a vertical section of 3400 m followed by a path through the reservoir."""
    reference = (3736.27, 4630.61, 733.5)
    targets = [
        (3736.27, 4630.61, 733.5),
        (3736.27, 4630.61, 4133.5),
        (3896.64, 4657.71, 4140.22),
        (4038.31, 4631.15, 4151.36),
        (4281.36, 4709.82, 4158.3),
        (4556.6, 4868.06, 4160.31),
    ]
    lateral_targets = [(3900.0, 4640.0, 4140.0), (4100.0, 4700.0, 4150.0)]

    def relative(target):
        return [t - r for t, r in zip(target, reference)]

    main = project.well_path_collection().add_new_object(rips.ModeledWellPath)
    main.name = "MAIN"
    main.update()
    geometry = main.well_path_geometry()
    geometry.reference_point = list(reference)
    geometry.update()
    for target in targets:
        geometry.append_well_target(relative(target))
    geometry.update()

    lateral = main.append_lateral(TIE_IN_MD)
    lateral.name = "LAT"
    lateral.update()
    lateral_geometry = lateral.well_path_geometry()
    for target in lateral_targets:
        lateral_geometry.append_well_target(relative(target))
    lateral_geometry.update()
    return main, lateral


def parse_welsegs(schedule_text):
    """Return the header and the rows (segment, branch, outlet, length) of the first WELSEGS."""
    block = schedule_text.split("WELSEGS\n", 1)[1].split("\n/", 1)[0]
    lines = [
        line.split()
        for line in block.splitlines()
        if line.strip() and not line.strip().startswith("--")
    ]
    header = lines[0]
    rows = [(int(r[0]), int(r[2]), int(r[3]), float(r[4])) for r in lines[1:]]
    return header, rows


def main() -> None:
    resinsight = rips.Instance.find()
    project = resinsight.project

    model_folder = (
        sys.argv[1]
        if len(sys.argv) > 1
        else os.path.join("TestModels", "TEST10K_FLT_LGR_NNC")
    )
    case = project.load_case(
        path=os.path.join(model_folder, "TEST10K_FLT_LGR_NNC.EGRID")
    )

    print(
        "1. Creating wells MAIN (branch 1) and LAT (branch 2, tie-in MD %g)" % TIE_IN_MD
    )
    main_well, lateral_well = create_wells(project)

    print("2. Applying SIMEVENTS")
    # ResInsight may have made the names unique, so read the names of the created wells again
    names = {well.address(): well.name for well in project.well_paths()}
    simulator_events = SIMULATOR_EVENTS.format(
        main=names[main_well.address()], lateral=names[lateral_well.address()]
    )
    print(simulator_events)
    timeline = project.descendants(rips.WellPathCollection)[0].event_timeline()
    document = rips.simulator_events.parse_simulator_events(simulator_events)
    report = rips.simulator_events.apply_simulator_events_document(
        document, timeline, project, case=case
    )
    for error in report.errors:
        print(f"   ERROR: {error}")

    print("3. Exporting WELSEGS")
    timeline.set_timestamp(timestamp="2024-01-15")
    schedule_text = timeline.generate_schedule_text(
        eclipse_case=case, export_msw_for_wells=[main_well]
    )
    header, rows = parse_welsegs(schedule_text)
    print(f"   TOP_LENGTH = {header[2]}")
    print("   segment branch outlet length")
    for segment, branch, outlet, length in rows:
        if length < 3700.0:
            print(f"   {segment:7d} {branch:6d} {outlet:6d} {length:g}")

    nodes = {segment: (branch, length) for segment, branch, outlet, length in rows}
    branch_2_outlet = next(
        (outlet for _, branch, outlet, _ in rows if branch == 2), None
    )
    if branch_2_outlet is None:
        print("\n   ERROR: No segments exported for branch 2")
        return

    if branch_2_outlet == 1:
        print(
            f"\n   Branch 2 is connected to the well heel (segment 1) at MD {float(header[2]):g}"
        )
    else:
        branch, length = nodes[branch_2_outlet]
        print(
            f"\n   Branch 2 is connected to a segment at MD {length:g} on branch {branch}"
        )
    print(
        "   Expected: the well heel at MD %g, and nodes at 3600 and 3610 without 3500 and 3605"
        % TIE_IN_MD
    )


if __name__ == "__main__":
    main()
