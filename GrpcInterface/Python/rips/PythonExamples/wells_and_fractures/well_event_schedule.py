#!/usr/bin/env python3

"""
Example demonstrating how to use well event timeline and schedule data generation.

This example shows:
1. Creating well events (perforations, segment, valves) on a timeline
2. Applying events up to a specific date using set_timestamp()
3. Viewing the created completions after applying events
4. Generating Eclipse schedule text from the event timeline

This workflow is useful for:
- Time-dependent well completion modeling
- Simulating well workover schedules
- Planning and visualizing completion changes over time
- Generating schedule files for Eclipse simulation
"""

import rips


def main():
    # Connect to ResInsight instance
    resinsight = rips.Instance.find()
    project = resinsight.project

    print("Well Event Schedule Example")
    print("=" * 50)

    # Create a modeled well path for demonstration
    print("\n1. Finding well")
    wells = project.well_paths()

    if len(wells) == 0:
        raise RuntimeError("No well path in the project. Import a well path first.")
    well_path = wells[0]

    print("Well name: ", well_path.name)

    # Get the event timeline
    print("\n2. Adding well events to the timeline...")
    well_path_coll = project.descendants(rips.WellPathCollection)[0]
    timeline = well_path_coll.event_timeline()

    # Add segment event (installed early)
    _segment_event = timeline.add_segment_event(
        event_date="2024-01-01",
        well_path=well_path,
        start_md=0.0,
        end_md=2500.0,
        inner_diameter=0.15,
        roughness=1.0e-5,
    )
    print("   Added segment event on 2024-01-01 (MD 0-2500m)")

    # Add first perforation event.
    # completion_number assigns the perforation to a completion group, which makes
    # the schedule emit a COMPLUMP keyword lumping these connections into group 1.
    _perf_event1 = timeline.add_perf_event(
        event_date="2024-02-01",
        well_path=well_path,
        start_md=2000.0,
        end_md=2200.0,
        diameter=0.1,
        skin_factor=0.5,
        state="OPEN",
        completion_number=1,
    )
    print("   Added perforation event on 2024-02-01 (MD 2000-2200m, completion 1)")

    # Add second perforation event (later), assigned to a different completion group.
    _perf_event2 = timeline.add_perf_event(
        event_date="2024-04-01",
        well_path=well_path,
        start_md=2400.0,
        end_md=2600.0,
        diameter=0.1,
        skin_factor=0.3,
        state="OPEN",
        completion_number=2,
    )
    print("   Added perforation event on 2024-04-01 (MD 2400-2600m, completion 2)")

    # Add a perforation event with an explicit time-of-day. event_date accepts an ISO 8601
    # timestamp, so a non-midnight time (here with millisecond precision) is preserved and
    # emitted as the optional TIME field of the DATES keyword (e.g. "DATES\n 15 'MAY' 2024
    # '14:45:30.500' /"). Date-only events keep their plain DAY/MONTH/YEAR output.
    _perf_event3 = timeline.add_perf_event(
        event_date="2024-05-15T14:45:30.500",
        well_path=well_path,
        start_md=2300.0,
        end_md=2350.0,
        diameter=0.1,
        skin_factor=0.4,
        state="OPEN",
        completion_number=3,
    )
    print(
        "   Added perforation event on 2024-05-15T14:45:30.500 (MD 2300-2350m, completion 3, time-of-day preserved)"
    )

    # Add valve event (requires existing perforation)
    _valve_event = timeline.add_valve_event(
        event_date="2024-03-01",
        well_path=well_path,
        measured_depth=2100.0,
        valve_type="ICV",
        state="OPEN",
        flow_coefficient=0.7,
        area=0.0001,
    )
    print("   Added valve event on 2024-03-01 (MD 2100m)")

    # Add state events (for documentation, not applied to completions)
    _state_event = timeline.add_state_event(
        event_date="2024-02-15",
        well_path=well_path,
        well_state="OPEN",
    )
    print("   Added state event on 2024-02-15 (OPEN)")

    # Add well keyword events (arbitrary Eclipse keywords)
    print("\n   Adding well keyword events...")

    # Example 1: WCONHIST - Historical production data
    _wconhist_event = timeline.add_well_keyword_event(
        event_date="2024-01-15",
        well_path=well_path,
        keyword_name="WCONHIST",
        keyword_data={
            "WELL": well_path.name,
            "STATUS": "OPEN",
            "CMODE": "RESV",
            "ORAT": 3999.99,
            "WRAT": 0.01,
            "GRAT": 550678.44,
            "VFP_TABLE": 1,
        },
    )
    print("   Added WCONHIST event on 2024-01-15 (historical production control)")

    # Example 2: WELTARG - Well target change
    _weltarg_event = timeline.add_well_keyword_event(
        event_date="2024-05-01",
        well_path=well_path,
        keyword_name="WELTARG",
        keyword_data={
            "WELL": well_path.name,
            "CMODE": "ORAT",
            "NEW_VALUE": 5000.0,
        },
    )
    print("   Added WELTARG event on 2024-05-01 (well target change)")

    # Example 3: WRFTPLT - RFT/PLT output control
    _wrftplt_event = timeline.add_well_keyword_event(
        event_date="2024-06-01",
        well_path=well_path,
        keyword_name="WRFTPLT",
        keyword_data={
            "WELL": well_path.name,
            "OUTPUT_RFT": "YES",
            "OUTPUT_PLT": "NO",
            "OUTPUT_SEGMENT": "NO",
        },
    )
    print("   Added WRFTPLT event on 2024-06-01 (RFT/PLT output control)")

    # Add schedule-level keyword events (not tied to a well)
    print("\n   Adding schedule-level keyword events...")

    # Example 4: RPTRST - Report restart settings (schedule-level, not well-specific)
    _rptrst_event = timeline.add_keyword_event(
        event_date="2024-01-01",
        keyword_name="RPTRST",
        keyword_data={
            "BASIC": 2,
            "FREQ": 1,
        },
    )
    print("   Added RPTRST event on 2024-01-01 (report restart settings)")

    # Example 5: GRUPTREE - Group tree definition
    _gruptree_event = timeline.add_keyword_event(
        event_date="2024-01-01",
        keyword_name="GRUPTREE",
        keyword_data={
            "CHILD_GROUP": "OP",
            "PARENT_GROUP": "FIELD",
        },
    )
    print("   Added GRUPTREE event on 2024-01-01 (group tree definition)")

    # Example 6: TUNING - Time stepping / convergence control.
    # TUNING is a multi-record keyword: items are distributed into the record that
    # defines them (record 1: TSINIT/TSMAXZ/TMAXWC, record 3: NEWTMX..MXWPIT), so the
    # generated keyword has three records, each terminated by its own '/'.
    _tuning_event = timeline.add_keyword_event(
        event_date="2024-01-01",
        keyword_name="TUNING",
        keyword_data={
            "TSINIT": 1,
            "TSMAXZ": 30,
            "TMAXWC": 1,
            "NEWTMX": 12,
            "NEWTMN": 1,
            "LITMAX": 50,
            "LITMIN": 1,
            "MXWSIT": 50,
            "MXWPIT": 50,
        },
    )
    print("   Added TUNING event on 2024-01-01 (time stepping / convergence control)")

    # Apply events up to March 15, 2024
    # This should create:
    # - Segment interval (Jan 1)
    # - First perforation (Feb 1)
    # - Valve in first perforation (Mar 1)
    # But NOT the second perforation (Apr 1)
    timeline.set_timestamp(timestamp="2024-12-24")

    # Get the Eclipse case (if available)
    # Show what was created
    print("\n3. Verifying created completions...")

    # Check perforations
    perforation_coll = well_path.completions().perforations()
    perforations = perforation_coll.perforations()
    print(f"   Perforations created: {len(perforations)}")
    for perf in perforations:
        print(
            f"      - MD {perf.start_measured_depth:.0f} to {perf.end_measured_depth:.0f}m"
        )
        valves = perf.valves()
        if valves:
            print(f"        Valves: {len(valves)}")

    # Check MSW settings (segment intervals)
    msw_settings = well_path.segment_collection()
    if msw_settings:
        print(
            f"   MSW liner diameter: {msw_settings.liner_diameter}, "
            f"roughness factor: {msw_settings.roughness_factor}"
        )

    # Generate Eclipse schedule text
    print("\n4. Generating Eclipse schedule text from events...")

    # Get the Eclipse case (if available)
    cases = project.cases()
    if cases:
        case = cases[0]
        print(f"   Using Eclipse case: {case.name}")

        # Generate schedule text. Pass the wells that should get multi-segment-well
        # keywords (WELSEGS, COMPSEGS, WSEGVALV, WSEGAICD); an empty list omits them.
        # Insert-date events are emitted as bare DATES keywords even when no other events
        # fall on them - in Eclipse/Flow a DATES entry ensures a summary report.
        timeline.add_insert_date_event(
            event_date="2024-07-01", comment="Summary report only"
        )
        schedule_text = timeline.generate_schedule_text(
            eclipse_case=case,
            export_msw_for_wells=[well_path],
        )

        # Generate the same schedule with align_columns=True, which adds a "--"-prefixed
        # column-header comment per keyword and right-aligns the data into fixed-width
        # columns. Only the formatting differs from the unaligned text above.
        schedule_text_aligned = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well_path], align_columns=True
        )

        if schedule_text:
            print(f"\n   Generated schedule text ({len(schedule_text)} characters)")
            print("   " + "=" * 60)
            # Show the full schedule
            lines = schedule_text.split("\n")
            for line in lines:
                print(f"   {line}")
            print("   " + "=" * 60)

            # Validate expected keywords are present
            print("\n7. Validating generated Eclipse keywords...")
            expected_keywords = [
                "DATES",
                "WELSEGS",
                "COMPSEGS",
                "COMPDAT",
                "COMPLUMP",
                "WCONHIST",
                "WELTARG",
                "WRFTPLT",
                "RPTRST",
                "GRUPTREE",
                "TUNING",
            ]
            found_keywords = [kw for kw in expected_keywords if kw in schedule_text]

            print(f"   Keywords found: {', '.join(found_keywords)}")

            # The 2024-05-15T14:45:30.500 perforation event should surface as a DATES
            # keyword carrying the optional TIME field with millisecond precision.
            if "14:45:30.500" in schedule_text:
                print(
                    "   ✓ DATES keyword preserves event time-of-day (TIME field: 14:45:30.500)"
                )

            if "WELSEGS" in schedule_text:
                print("   ✓ WELSEGS keyword generated (MSW well segments)")
                # Count segment lines (lines with segment data)
                welsegs_lines = [
                    line
                    for line in lines
                    if line.strip() and line.strip()[0].isdigit() and " 1 " in line
                ]
                print(f"     Number of segments: {len(welsegs_lines)}")

            if "COMPSEGS" in schedule_text:
                print("   ✓ COMPSEGS keyword generated (completion segments)")

            if "COMPLUMP" in schedule_text:
                print("   ✓ COMPLUMP keyword generated (perforation completion groups)")

            if "WSEGVALV" in schedule_text:
                print("   ✓ WSEGVALV keyword generated (segment valves)")
                # Extract valve parameters
                wsegvalv_idx = schedule_text.find("WSEGVALV")
                if wsegvalv_idx > 0:
                    wsegvalv_section = schedule_text[wsegvalv_idx : wsegvalv_idx + 500]
                    if "0.7" in wsegvalv_section:
                        print("     Flow coefficient (Cv) = 0.7 detected")

            if "WCONPROD" in schedule_text or "WCONINJE" in schedule_text:
                kw_name = "WCONPROD" if "WCONPROD" in schedule_text else "WCONINJE"
                print(f"   ✓ {kw_name} keyword generated (well control)")

            # Show keyword summary
            print("\n   Eclipse Keyword Summary:")
            print(f"   - DATES entries: {schedule_text.count('DATES')}")
            print(f"   - WELSEGS entries: {schedule_text.count('WELSEGS')}")
            print(f"   - COMPSEGS entries: {schedule_text.count('COMPSEGS')}")
            print(f"   - COMPLUMP entries: {schedule_text.count('COMPLUMP')}")
            print(f"   - WSEGVALV entries: {schedule_text.count('WSEGVALV')}")
            print(f"   - WCONHIST entries: {schedule_text.count('WCONHIST')}")
            print(f"   - WELTARG entries: {schedule_text.count('WELTARG')}")
            print(f"   - WRFTPLT entries: {schedule_text.count('WRFTPLT')}")
            print(f"   - RPTRST entries: {schedule_text.count('RPTRST')}")
            print(f"   - GRUPTREE entries: {schedule_text.count('GRUPTREE')}")
            print(f"   - TUNING entries: {schedule_text.count('TUNING')}")

            # Save both formats to file
            unaligned_file = "generate_schedule_unaligned.sch"
            with open(unaligned_file, "w") as f:
                f.write(schedule_text)
            print(f"\n   Unaligned schedule text saved to: {unaligned_file}")

            aligned_file = "generate_schedule_aligned.sch"
            with open(aligned_file, "w") as f:
                f.write(schedule_text_aligned)
            print(f"   Aligned schedule text saved to:   {aligned_file}")

            # Show example of generated keywords
            print("\n8. Example of generated Eclipse keywords:")
            print(f"   (See {unaligned_file} / {aligned_file} for complete output)")
            if "WELSEGS" in schedule_text:
                print("\n   Sample WELSEGS segment:")
                for line in lines:
                    if "WELSEGS" in line:
                        idx = lines.index(line)
                        # Show keyword and first data line
                        if idx + 2 < len(lines):
                            print(f"   {lines[idx]}")
                            print(f"   {lines[idx + 1]}")
                            print(f"   {lines[idx + 2]}")
                        break
        else:
            print("   Warning: No schedule text was generated")
    else:
        print("   Note: No Eclipse case loaded - skipping schedule generation")
        print("   Load a case first to generate schedule text")

    print("\nExample completed successfully!")
    print("\nAPI Usage Summary:")
    print("- timeline = well_path.event_timeline()")
    print("- timeline.add_perf_event(event_date='2024-01-01', well_name='WellA', ...)")
    print(
        "- timeline.add_segment_event(event_date='2024-01-01', well_name='WellA', ...)"
    )
    print("- timeline.add_valve_event(event_date='2024-01-01', well_name='WellA', ...)")
    print("- timeline.add_well_keyword_event(  # Well-specific Eclipse keywords:")
    print("      event_date='2024-01-01',")
    print("      well_path=well_path,")
    print("      keyword_name='WCONHIST',  # WCONHIST, WELTARG, WRFTPLT, etc.")
    print("      keyword_data={'WELL': 'WellA', 'ORAT': 1000.0, ...}")
    print("  )")
    print(
        "- timeline.add_keyword_event(  # Schedule-level keywords (not tied to wells):"
    )
    print("      event_date='2024-01-01',")
    print("      keyword_name='RPTRST',  # RPTRST, GRUPTREE, RPTSCHED, etc.")
    print("      keyword_data={'BASIC': 2, 'FREQ': 1}")
    print("  )")
    print("- timeline.set_timestamp(timestamp='2024-06-01')  # Apply events up to date")
    print(
        "- schedule_text = timeline.generate_schedule_text(eclipse_case=case, export_msw_for_wells=[well_path])"
    )
    print(
        "  # Generate Eclipse schedule text (export_msw_for_wells enables MSW keywords)"
    )


if __name__ == "__main__":
    main()
