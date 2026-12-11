"""
Tests for the SIMEVENTS parser and applier (rips.simulator_events).

The parser tests (Layer A) are pure Python and need no running ResInsight.
The applier tests (Layer B) drive the mapping logic against a fake timeline and
fake project, so they also run without an instance.

TestSimulatorEventsIntegration drives the real WellEventTimeline API and therefore
needs a running ResInsight (the shared instance from conftest.py); it is skipped
automatically when no instance is available.
"""

import datetime
import os
import re
import runpy
import subprocess
import sys

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

import rips  # noqa: E402
import dataroot  # noqa: E402
from rips.simulator_events import (  # noqa: E402
    Duration,
    ApplyReport,
    SimulatorEventsParseError,
    _cli,
    apply_simulator_events_document,
    apply_simulator_events_files,
    coalesce_simulator_events_document,
    merge_simulator_events_documents,
    parse_simulator_events,
    parse_simulator_events_files,
)

SAMPLE = """\
# A comment line
SIMEVENTS 1.3
UNIT METRIC

DATE     A1_STARTUP = 2018-01-01
DATE     A2_STARTUP = 2018-03-01 + 9d
DURATION RAMP       = 5d

WELL A1 = "55_33-A-1"

WELL A1
  A1_STARTUP         PERFORATION  MDSTART=1644.49  MDEND=1664.28  DIAMETER=0.2413  SKIN=5  COMPLETION_NUMBER=1
  A1_STARTUP + RAMP  WCONHIST     STATUS=OPEN  CMODE=ORAT  VFP=1
  A1_STARTUP + RAMP  WELTARG      CMODE=BHP  VALUE=50

WELL "55_33-A-2"
  A2_STARTUP  PERFORATION  MDSTART=1692.79  MDEND=1706  DIAMETER=0.2413  SKIN=5  COMPLETION_NUMBER=1
"""


# ---------------------------------------------------------------------------
# Fakes for the applier tests
# ---------------------------------------------------------------------------


class FakeCompletionSettings:
    def __init__(self):
        self.group_name_for_export = "FIELD"
        self.allow_well_cross_flow = True
        self.reference_depth_for_export = None
        self.well_type_for_export = "OIL"


class FakeSegmentInterval:
    def __init__(self, start_md=0.0):
        self.start_md = start_md
        self.segment_length_calls = []

    def set_fixed_segment_length(self, length):
        self.segment_length_calls.append(("fixed", length))
        return self

    def set_min_segment_length(self, length):
        self.segment_length_calls.append(("min", length))
        return self

    def set_max_segment_length(self, length):
        self.segment_length_calls.append(("max", length))
        return self


class FakeSegmentCollection:
    def __init__(self):
        self.segment_interval_calls = []
        self._intervals = []
        self.update_calls = 0
        self.reference_md_type = "GridEntryPoint"
        self.user_defined_reference_md = 0.0
        self.pressure_drop = "HF-"
        self.length_and_depth = "ABS"
        self.compsegs_segment_number = "AssignedBySimulator"
        self.single_segment_before_first_perforation = False
        self.single_segment_after_last_perforation = False

    def add_segment_interval(self, **kwargs):
        self.segment_interval_calls.append(kwargs)
        interval = FakeSegmentInterval(kwargs["start_md"])
        self._intervals.append(interval)
        return interval

    def intervals(self):
        return self._intervals

    def update(self):
        self.update_calls += 1


class FakeWellPath:
    def __init__(self, name):
        self.name = name
        self._completion_settings = FakeCompletionSettings()
        self._segment_collection = FakeSegmentCollection()

    def completion_settings(self):
        return self._completion_settings

    def segment_collection(self):
        return self._segment_collection


class FakeProject:
    def __init__(self, names, cases=()):
        self._wells = {name: FakeWellPath(name) for name in names}
        self._cases = list(cases)

    def well_path_by_name(self, name):
        return self._wells.get(name)

    def cases(self):
        return self._cases


class FakePropertyFilter:
    """Bounds default to sentinel 'result range' values, as setToDefaultValues does."""

    def __init__(self, result_variable, result_type):
        self.result_variable = result_variable
        self.result_type = result_type
        self.lower_bound = -1.0e20
        self.upper_bound = 1.0e20
        self.update_calls = 0

    def update(self):
        self.update_calls += 1


class FakeCombinedFilter:
    def __init__(self, name, combine_mode, filter_mode="INCLUDE"):
        self.name = name
        self.combine_mode = combine_mode
        self.filter_mode = filter_mode
        self.property_filters = []
        self.combined_filters = []

    def add_combined_filter(self, combine_mode="AND", filter_mode="INCLUDE"):
        combined = FakeCombinedFilter("", combine_mode, filter_mode)
        self.combined_filters.append(combined)
        return combined

    def add_property_filter(self, result_variable, result_type):
        property_filter = FakePropertyFilter(result_variable, result_type)
        self.property_filters.append(property_filter)
        return property_filter


class FakeDataFilterCollection:
    def __init__(self):
        self.combined_filters = []

    def add_combined_filter(self, name="", combine_mode="AND", filter_mode="INCLUDE"):
        combined = FakeCombinedFilter(name, combine_mode, filter_mode)
        self.combined_filters.append(combined)
        return combined


class FakeCase:
    """A case with canned per-type result names and a data filter collection."""

    _PROPERTIES = {
        "STATIC_NATIVE": ["PORO", "PERMX"],
        "DYNAMIC_NATIVE": ["SOIL", "PRESSURE", "PORO"],
        "GENERATED": [],
    }

    def __init__(self):
        self._data_filter_collection = FakeDataFilterCollection()

    def available_properties(self, property_type):
        return self._PROPERTIES[property_type]

    def data_filter_collection(self):
        return self._data_filter_collection


class FakeTimelineEvent:
    def __init__(self):
        self.comment = ""
        self.update_calls = 0

    def update(self):
        self.update_calls += 1


class FakePerfEvent(FakeTimelineEvent):
    """The object returned by add_perf_event; records attached filters."""

    def __init__(self):
        super().__init__()
        self.filters = []

    def add_filter(self, filter):
        self.filters.append(filter)


class FakeTimeline:
    """Records calls made by the applier instead of contacting ResInsight."""

    def __init__(self):
        self.perf_calls = []
        self.perf_events = []
        self.keyword_calls = []
        self.segment_calls = []
        self.valve_calls = []
        self.state_calls = []
        self.wellspec_calls = []
        self.segment_spec_calls = []
        self.schedule_keyword_calls = []
        self.raw_text_calls = []
        self.insert_date_calls = []
        self.created_events = []

    def add_perf_event(self, **kwargs):
        self.perf_calls.append(kwargs)
        perf_event = FakePerfEvent()
        self.perf_events.append(perf_event)
        return perf_event

    def _new_event(self):
        event = FakeTimelineEvent()
        self.created_events.append(event)
        return event

    def add_well_keyword_event(self, **kwargs):
        self.keyword_calls.append(kwargs)
        return self._new_event()

    def add_segment_event(self, **kwargs):
        self.segment_calls.append(kwargs)
        return self._new_event()

    def add_valve_event(self, **kwargs):
        self.valve_calls.append(kwargs)
        return self._new_event()

    def add_state_event(self, **kwargs):
        self.state_calls.append(kwargs)
        return self._new_event()

    def add_wellspec_event(self, **kwargs):
        self.wellspec_calls.append(kwargs)
        return self._new_event()

    def add_segment_spec_event(self, **kwargs):
        self.segment_spec_calls.append(kwargs)
        return self._new_event()

    def add_keyword_event(self, **kwargs):
        self.schedule_keyword_calls.append(kwargs)
        return self._new_event()

    def add_raw_text_event(self, **kwargs):
        self.raw_text_calls.append(kwargs)
        return self._new_event()

    def add_insert_date_event(self, **kwargs):
        self.insert_date_calls.append(kwargs)
        return self._new_event()


# ---------------------------------------------------------------------------
# Layer A: parsing
# ---------------------------------------------------------------------------


class TestParsing:
    def test_header_and_unit(self):
        doc = parse_simulator_events(SAMPLE)
        assert doc.version == "1.3"
        assert doc.unit_system == "METRIC"

    @pytest.mark.parametrize("with_filter", [False, True])
    def test_schedule_example_parses(self, with_filter):
        example = runpy.run_path(
            os.path.join(
                os.path.dirname(rips.__file__),
                "PythonExamples",
                "experimental",
                "well_event_schedule_simulator_events.py",
            )
        )
        text = example["build_simulator_events_text"]("W", with_filter)
        doc = parse_simulator_events(text)
        assert doc.wells[0].well_name == "W"
        assert doc.insert_dates[-1] == datetime.datetime(2024, 10, 1)

    def test_date_declarations_with_day_offset(self):
        doc = parse_simulator_events(SAMPLE)
        assert doc.variables["A1_STARTUP"].kind == "DATE"
        assert doc.variables["A1_STARTUP"].value == datetime.datetime(2018, 1, 1)
        # 2018-03-01 + 9 days
        assert doc.variables["A2_STARTUP"].value == datetime.datetime(2018, 3, 10)

    def test_duration_and_well_declarations(self):
        doc = parse_simulator_events(SAMPLE)
        assert doc.variables["RAMP"].kind == "DURATION"
        assert doc.variables["RAMP"].value == Duration(delta=datetime.timedelta(days=5))

    def test_well_blocks_and_event_dates(self):
        doc = parse_simulator_events(SAMPLE)
        assert [w.well_name for w in doc.wells] == ["55_33-A-1", "55_33-A-2"]
        well1 = doc.wells[0]
        assert [e.event_type for e in well1.events] == [
            "PERFORATION",
            "WCONHIST",
            "WELTARG",
        ]
        # A1_STARTUP + RAMP -> 2018-01-06
        assert well1.events[1].event_date == datetime.datetime(2018, 1, 6)

    def test_value_type_inference(self):
        doc = parse_simulator_events(SAMPLE)
        perf = doc.wells[0].events[0]
        assert perf.attributes["MDSTART"].value == 1644.49  # float
        assert perf.attributes["COMPLETION_NUMBER"].value == 1  # int
        assert perf.attributes["MDEND"].value == 1664.28
        wconhist = doc.wells[0].events[1]
        assert wconhist.attributes["STATUS"].value == "OPEN"  # string

    def test_quoted_filter_value_is_single_attribute(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            '  2018-01-01 PERFORATION MDSTART=1 MDEND=2 FILTER="SOIL > 0.8 AND PERMX > 200"\n'
        )
        doc = parse_simulator_events(text)
        filter_attr = doc.wells[0].events[0].attributes["FILTER"]
        assert filter_attr.value == "SOIL > 0.8 AND PERMX > 200"
        assert filter_attr.quoted is True
        assert doc.wells[0].events[0].attributes["MDEND"].value == 2

    def test_comment_attribute_is_preserved(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            '  2018-01-01 WCONHIST STATUS=OPEN COMMENT="Startup target"\n'
        )
        event = parse_simulator_events(text).wells[0].events[0]
        assert event.attributes["COMMENT"].value == "Startup target"
        assert event.attributes["COMMENT"].quoted is True

    def test_trailing_comment_ignored_but_not_inside_quotes(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            '  2018-01-01 WCONHIST NOTE="a # b" CMODE=ORAT  # trailing comment\n'
        )
        doc = parse_simulator_events(text)
        attrs = doc.wells[0].events[0].attributes
        assert attrs["NOTE"].value == "a # b"
        assert "CMODE" in attrs

    def test_iso_date_literal_event(self):
        text = 'SIMEVENTS 1.3\nWELL "W"\n  2020-12-31 PERFORATION MDSTART=1 MDEND=2\n'
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(2020, 12, 31)

    def test_negative_offset(self):
        text = (
            "SIMEVENTS 1.3\nDATE START = 2018-01-10\n"
            'WELL "W"\n  START - 5d PERFORATION MDSTART=1 MDEND=2\n'
        )
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(2018, 1, 5)

    def test_minus_after_iso_date(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n  2018-01-01 - 5d PERFORATION MDSTART=1 MDEND=2\n'
        )
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(2017, 12, 27)

    def test_signed_operand_in_date_declaration(self):
        """An operand may carry its own sign: '+ -2d' subtracts (issue #14639)."""
        text = "SIMEVENTS 1.3\nDATE STARTUP = 2026-08-28 + -2d\n"
        doc = parse_simulator_events(text)
        assert doc.variables["STARTUP"].value == datetime.datetime(2026, 8, 26)

    def test_signed_operand_sign_combinations(self):
        for expr, expected in (
            ("+ -2d", datetime.datetime(2026, 8, 26)),
            ("- -2d", datetime.datetime(2026, 8, 30)),
            ("+ +2d", datetime.datetime(2026, 8, 30)),
            ("+-2d", datetime.datetime(2026, 8, 26)),
            # Unsigned operands keep their previous meaning.
            ("+ 2d", datetime.datetime(2026, 8, 30)),
            ("- 2d", datetime.datetime(2026, 8, 26)),
            ("-2d", datetime.datetime(2026, 8, 26)),
        ):
            doc = parse_simulator_events(f"SIMEVENTS 1.3\nDATE S = 2026-08-28 {expr}\n")
            assert doc.variables["S"].value == expected, expr

    def test_signed_operand_on_event_line_and_duration(self):
        text = (
            "SIMEVENTS 1.3\nDATE START = 2018-01-01\nDURATION RAMP = 5d + -2d\n"
            'WELL "W"\n  START + RAMP + -1d PERFORATION MDSTART=1 MDEND=2\n'
        )
        doc = parse_simulator_events(text)
        assert doc.variables["RAMP"].value == Duration(delta=datetime.timedelta(days=3))
        assert doc.wells[0].events[0].event_date == datetime.datetime(2018, 1, 3)

    def test_signed_operand_in_insert_date_until(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            '2024-01-01 + -1d INSERT_DATE EVERY=1d UNTIL="2024-01-05 + -2d"\n'
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2023, 12, 31),
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 1, 2),
            datetime.datetime(2024, 1, 3),
        ]

    def test_unitless_offset_is_rejected(self):
        """Every duration needs a unit; bare day counts are no longer accepted."""
        with pytest.raises(SimulatorEventsParseError, match="a unit is required"):
            parse_simulator_events("SIMEVENTS 1.3\nDATE S = 2026-08-28 + -2\n")
        with pytest.raises(SimulatorEventsParseError, match="a unit is required"):
            parse_simulator_events("SIMEVENTS 1.3\nDATE S = 2026-08-28 + 2.5\n")

    def test_offset_chain_with_duration_variable(self):
        text = (
            "SIMEVENTS 1.3\nDATE START = 2018-01-01\nDURATION RAMP = 5d\n"
            'WELL "W"\n  START + RAMP - 2d PERFORATION MDSTART=1 MDEND=2\n'
        )
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(2018, 1, 4)

    def test_duration_declaration_days_suffix_rejected(self):
        for suffix in ("", " DAYS", " days"):
            with pytest.raises(SimulatorEventsParseError):
                parse_simulator_events(f"SIMEVENTS 1.3\nDURATION X = 5{suffix}\n")
        with pytest.raises(SimulatorEventsParseError, match="DAYS suffix is not"):
            parse_simulator_events("SIMEVENTS 1.3\nDURATION X = 5 DAYS\n")

    def test_duration_arithmetic_in_declaration(self):
        text = "SIMEVENTS 1.3\nDURATION RAMP = 5d\nDURATION X = RAMP + 2d - 12h\n"
        doc = parse_simulator_events(text)
        assert doc.variables["X"].value == Duration(
            delta=datetime.timedelta(days=6, hours=12)
        )

    def test_well_alias_resolution(self):
        doc = parse_simulator_events(SAMPLE)
        # 'WELL A1' block resolves to the declared alias target.
        assert doc.wells[0].well_name == "55_33-A-1"

    def test_quoted_well_block_ignores_alias(self):
        text = 'SIMEVENTS 1.3\nWELL A1 = "55_33-A-1"\nWELL "A1"\n'
        doc = parse_simulator_events(text)
        assert doc.wells[0].well_name == "A1"

    def test_unknown_well_alias_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="Unknown variable 'NOPE'"):
            parse_simulator_events("SIMEVENTS 1.3\nWELL NOPE\n")

    def test_empty_well_block_ok(self):
        doc = parse_simulator_events('SIMEVENTS 1.3\nWELL "W"\n')
        assert doc.wells[0].well_name == "W"
        assert doc.wells[0].events == []

    def test_v1_0_file_rejected_with_migration_hint(self):
        with pytest.raises(SimulatorEventsParseError, match="expected 1.3.*'5d'"):
            parse_simulator_events("SIMEVENTS 1.0\nUNIT METRIC\n")

    def test_v2_file_rejected_with_clear_message(self):
        with pytest.raises(SimulatorEventsParseError, match="expected 1.3"):
            parse_simulator_events("SIMEVENTS 2.0\nUNIT METRIC\n")

    def test_unsupported_version_rejected(self):
        with pytest.raises(
            SimulatorEventsParseError, match="Unsupported SIMEVENTS version"
        ):
            parse_simulator_events("SIMEVENTS 3.0\n")

    def test_missing_header_raises(self):
        with pytest.raises(SimulatorEventsParseError):
            parse_simulator_events('UNIT METRIC\nWELL "W"\n')

    def test_event_before_well_block_raises(self):
        with pytest.raises(
            SimulatorEventsParseError, match="before any WELL or SCHEDULE block"
        ):
            parse_simulator_events(
                "SIMEVENTS 1.3\n  2018-01-01 PERFORATION MDSTART=1 MDEND=2\n"
            )

    def test_unknown_variable_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="Unknown variable 'NOPE'"):
            parse_simulator_events(
                'SIMEVENTS 1.3\nWELL "W"\n  NOPE PERFORATION MDSTART=1 MDEND=2\n'
            )

    def test_duration_where_date_expected_raises(self):
        text = (
            'SIMEVENTS 1.3\nDURATION RAMP = 5d\nWELL "W"\n  RAMP WCONHIST STATUS=OPEN\n'
        )
        with pytest.raises(
            SimulatorEventsParseError,
            match=r"is a DURATION \(declared line 2\) but a DATE",
        ):
            parse_simulator_events(text)

    def test_date_where_duration_expected_raises(self):
        text = (
            "SIMEVENTS 1.3\nDATE START = 2018-01-01\nDATE OTHER = 2018-02-01\n"
            'WELL "W"\n  START + OTHER WCONHIST STATUS=OPEN\n'
        )
        with pytest.raises(
            SimulatorEventsParseError, match="is a DATE .* but a DURATION"
        ):
            parse_simulator_events(text)

    def test_well_variable_in_date_context_raises(self):
        text = 'SIMEVENTS 1.3\nWELL A1 = "X"\nWELL A1\n  A1 WCONHIST STATUS=OPEN\n'
        with pytest.raises(SimulatorEventsParseError, match="is a WELL .* but a DATE"):
            parse_simulator_events(text)

    def test_cross_type_redefinition_raises(self):
        text = "SIMEVENTS 1.3\nDATE X = 2018-01-01\nDURATION X = 5d\n"
        with pytest.raises(
            SimulatorEventsParseError,
            match="already declared as DATE .* redeclare as DURATION",
        ):
            parse_simulator_events(text)

    def test_forward_reference_raises(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n  START PERFORATION MDSTART=1 MDEND=2\n'
            "DATE START = 2018-01-01\n"
        )
        with pytest.raises(SimulatorEventsParseError, match="Unknown variable 'START'"):
            parse_simulator_events(text)

    def test_single_quoted_well_name_rejected(self):
        text = "SIMEVENTS 1.3\n'W'\n"
        with pytest.raises(SimulatorEventsParseError, match="not supported"):
            parse_simulator_events(text)

    def test_set_line_rejected_with_hint(self):
        text = "SIMEVENTS 1.3\nSET X = 2018-01-01\n"
        with pytest.raises(SimulatorEventsParseError, match="SET is not supported"):
            parse_simulator_events(text)

    def test_malformed_attribute_raises(self):
        text = 'SIMEVENTS 1.3\nWELL "W"\n  2018-01-01 PERFORATION MDSTART=1 bogus MDEND=2\n'
        with pytest.raises(SimulatorEventsParseError, match="Malformed attribute"):
            parse_simulator_events(text)

    def test_duplicate_date_declaration_warns(self):
        text = 'SIMEVENTS 1.3\nDATE X = 2018-01-01\nDATE X = 2019-01-01\nWELL "W"\n'
        doc = parse_simulator_events(text)
        assert any("Duplicate" in w.message for w in doc.warnings)
        assert doc.variables["X"].value == datetime.datetime(2019, 1, 1)

    def test_schedule_block_parses(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN\n"
            "SCHEDULE\n"
            "  2024-01-01 RPTRST BASIC=2 FREQ=1\n"
            "  2024-01-01 GRUPTREE CHILD_GROUP=OP PARENT_GROUP=FIELD\n"
            'WELL "W"\n'
            "  2024-02-01 WELTARG CMODE=ORAT VALUE=5000\n"
        )
        doc = parse_simulator_events(text)
        assert [e.event_type for e in doc.schedule_events] == ["RPTRST", "GRUPTREE"]
        assert doc.schedule_events[0].attributes["BASIC"].value == 2
        # WELL after SCHEDULE switches the sink back to the well block.
        assert [len(w.events) for w in doc.wells] == [1, 1]

    def test_group_blocks_parse_and_switch_event_sink(self):
        text = (
            'SIMEVENTS 1.3\nGROUP "OP"\n'
            "  2020-07-01 GEFAC FACTOR=1.0 TRANSFER=YES\n"
            "  2020-07-01 GCONPROD CMODE=LRAT LRAT=20000\n"
            'GROUP "WI"\n'
            "  2020-07-01 GCONINJE TYPE=WATER CMODE=RATE RATE=16000\n"
            "SCHEDULE\n"
            "  2020-07-01 RPTRST BASIC=2\n"
        )
        doc = parse_simulator_events(text)
        assert [group.group_name for group in doc.groups] == ["OP", "WI"]
        assert [event.event_type for event in doc.groups[0].events] == [
            "GEFAC",
            "GCONPROD",
        ]
        assert [event.event_type for event in doc.groups[1].events] == ["GCONINJE"]
        assert [event.event_type for event in doc.schedule_events] == ["RPTRST"]

    def test_empty_group_block_ok(self):
        doc = parse_simulator_events('SIMEVENTS 1.3\nGROUP "OP"\n')
        assert doc.groups[0].group_name == "OP"
        assert doc.groups[0].events == []

    def test_malformed_group_line_rejected(self):
        with pytest.raises(SimulatorEventsParseError, match="Malformed GROUP line"):
            parse_simulator_events("SIMEVENTS 1.3\nGROUP OP\n")

    def test_duplicate_wellspec_for_well_and_date_is_rejected(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-01-01 WELSPECS GROUP=A\n"
            'WELL "W"\n'
            "  2024-01-01 WELSPECS PHASE=GAS\n"
        )
        with pytest.raises(
            SimulatorEventsParseError, match="WELSPECS already defined.*line 3"
        ):
            parse_simulator_events(text)

    def test_wellspec_same_date_for_different_wells_is_allowed(self):
        document = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "A"\n'
            "  2024-01-01 WELSPECS GROUP=GA\n"
            'WELL "B"\n'
            "  2024-01-01 WELSPECS GROUP=GB\n"
        )
        assert [len(well.events) for well in document.wells] == [1, 1]

    def test_boolean_attributes_are_typed_unless_quoted(self):
        text = (
            "SIMEVENTS 1.3\n"
            "SCHEDULE\n"
            '  2024-01-01 RPTRST DEN=True ROCKC=FALSE LABEL="True"\n'
        )
        attributes = parse_simulator_events(text).schedule_events[0].attributes

        assert attributes["DEN"].value is True
        assert attributes["ROCKC"].value is False
        assert attributes["LABEL"].value == "True"
        assert isinstance(attributes["LABEL"].value, str)

    def test_single_restart_event_parses(self):
        document = parse_simulator_events(
            "SIMEVENTS 1.3\nSCHEDULE\n  2024-02-01 RESTART\n"
        )
        restart = document.schedule_events[0]
        assert restart.event_type == "RESTART"
        assert restart.attributes == {}

    @pytest.mark.parametrize(
        "text,expected_error",
        [
            (
                'SIMEVENTS 1.3\nWELL "W"\n  2024-01-01 RESTART\n',
                "only valid in a SCHEDULE block",
            ),
            (
                'SIMEVENTS 1.3\nGROUP "G"\n  2024-01-01 RESTART\n',
                "only valid in a SCHEDULE block",
            ),
            (
                "SIMEVENTS 1.3\nSCHEDULE\n  2024-01-01 RESTART VALUE=1\n",
                "takes no attributes",
            ),
            (
                "SIMEVENTS 1.3\nSCHEDULE\n  2024-01-01 RESTART\n  2024-02-01 RESTART\n",
                "Only one RESTART event",
            ),
        ],
    )
    def test_invalid_restart_event_rejected(self, text, expected_error):
        with pytest.raises(SimulatorEventsParseError, match=expected_error):
            parse_simulator_events(text)

    def test_schedule_line_with_arguments_rejected(self):
        with pytest.raises(
            SimulatorEventsParseError, match="SCHEDULE takes no arguments"
        ):
            parse_simulator_events("SIMEVENTS 1.3\nSCHEDULE NOW\n")

    def test_raw_text_block_preserves_body_and_attributes(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=BEFORE_KEYWORD "
            "ANCHOR=COMPDAT PRIORITY=-2\n"
            "# not a parser comment\n"
            "  this is raw too\n"
            "END\n"
            "END_RAW_TEXT\n"
        )
        event = parse_simulator_events(text).schedule_events[0]

        assert event.event_type == "RAW_TEXT"
        assert event.raw_text == "# not a parser comment\n  this is raw too\nEND\n"
        assert event.raw_placement == "BEFORE_KEYWORD"
        assert event.raw_anchor == "COMPDAT"
        assert event.raw_priority == -2

    @pytest.mark.parametrize(
        "header,error",
        [
            ("RAW_TEXT", "requires PLACEMENT"),
            ("RAW_TEXT PLACEMENT=NOPE", "PLACEMENT must be"),
            (
                "RAW_TEXT PLACEMENT=BEFORE_KEYWORD",
                "ANCHOR is required",
            ),
            (
                "RAW_TEXT PLACEMENT=AFTER_DATE ANCHOR=COMPDAT",
                "ANCHOR is only valid",
            ),
            (
                'RAW_TEXT PLACEMENT=END_OF_DATE PRIORITY="1"',
                "PRIORITY must be an integer",
            ),
            (
                "RAW_TEXT PLACEMENT=END_OF_DATE EXTRA=1",
                "Unknown RAW_TEXT attribute",
            ),
        ],
    )
    def test_invalid_raw_text_header_rejected(self, header, error):
        text = f"SIMEVENTS 1.3\nSCHEDULE\n  2024-01-01 {header}\nx\nEND_RAW_TEXT\n"
        with pytest.raises(SimulatorEventsParseError, match=error):
            parse_simulator_events(text)

    def test_raw_text_outside_schedule_rejected(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE\n"
            "x\nEND_RAW_TEXT\n"
        )
        with pytest.raises(SimulatorEventsParseError, match="only valid in a SCHEDULE"):
            parse_simulator_events(text)

    def test_unterminated_raw_text_rejected(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE\ntext\n"
        )
        with pytest.raises(SimulatorEventsParseError, match="Unterminated RAW_TEXT"):
            parse_simulator_events(text)

    def test_report_lines_parse(self):
        text = (
            "SIMEVENTS 1.3\n"
            "DATE START = 2024-01-01\n"
            "SCHEDULE\n"
            "2024-06-01 INSERT_DATE\n"
            "START + 31d INSERT_DATE\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 6, 1),
            datetime.datetime(2024, 2, 1),
        ]

    def test_report_keeps_duplicates_and_file_order(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n2024-06-01 INSERT_DATE\n2024-06-01 INSERT_DATE\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [datetime.datetime(2024, 6, 1)] * 2

    def test_insert_date_is_only_valid_in_schedule_block(self):
        with pytest.raises(SimulatorEventsParseError, match="only valid in a SCHEDULE"):
            parse_simulator_events(
                'SIMEVENTS 1.3\nWELL "W"\n  2024-06-01 INSERT_DATE\n'
            )

    def test_legacy_report_keyword_is_rejected(self):
        with pytest.raises(SimulatorEventsParseError, match="renamed to INSERT_DATE"):
            parse_simulator_events("SIMEVENTS 1.3\nSCHEDULE\nREPORT 2024-06-01\n")

    def test_report_with_undeclared_variable_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="NOPE"):
            parse_simulator_events("SIMEVENTS 1.3\nSCHEDULE\nNOPE + 1d INSERT_DATE\n")

    def test_legacy_insert_date_line_raises(self):
        with pytest.raises(
            SimulatorEventsParseError,
            match="INSERT_DATE is written as a SCHEDULE event since SIMEVENTS 1.2",
        ):
            parse_simulator_events("SIMEVENTS 1.3\nSCHEDULE\nINSERT_DATE\n")

    def test_report_with_datetime_literal(self):
        text = "SIMEVENTS 1.3\nSCHEDULE\n2024-06-01T14:45:30.700 INSERT_DATE\n"
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [datetime.datetime(2024, 6, 1, 14, 45, 31)]

    def test_daily_report_recurrence_with_inclusive_until(self):
        text = (
            "SIMEVENTS 1.3\n"
            "DATE START = 2024-01-01\n"
            "DATE END = 2024-01-05\n"
            "SCHEDULE\n"
            "START + 1d INSERT_DATE EVERY=2d UNTIL=END\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 1, 2),
            datetime.datetime(2024, 1, 4),
        ]

    def test_monthly_report_recurrence_is_anchored_to_initial_day(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "2024-01-31 INSERT_DATE EVERY=1mon UNTIL=2024-04-30\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 1, 31),
            datetime.datetime(2024, 2, 29),
            datetime.datetime(2024, 3, 31),
            datetime.datetime(2024, 4, 30),
        ]

    def test_yearly_report_recurrence_clamps_leap_day(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "2024-02-29 INSERT_DATE EVERY=12mon UNTIL=2028-02-29\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 2, 29),
            datetime.datetime(2025, 2, 28),
            datetime.datetime(2026, 2, 28),
            datetime.datetime(2027, 2, 28),
            datetime.datetime(2028, 2, 29),
        ]

    def test_report_recurrence_without_until_uses_last_event(self):
        text = (
            "SIMEVENTS 1.3\n"
            "SCHEDULE\n"
            "2024-01-01 INSERT_DATE EVERY=1mon\n"
            'WELL "W"\n'
            "  2024-03-15 WCONHIST STATUS=OPEN\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 2, 1),
            datetime.datetime(2024, 3, 1),
        ]

    def test_recurring_report_preserves_datetime(self):
        text = (
            "SIMEVENTS 1.3\n"
            "SCHEDULE\n"
            "2024-06-01T14:45:30.700 INSERT_DATE EVERY=1d "
            "UNTIL=2024-06-02T14:45:30.700\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 6, 1, 14, 45, 31),
            datetime.datetime(2024, 6, 2, 14, 45, 31),
        ]

    @pytest.mark.parametrize(
        ("report_line", "message"),
        [
            (
                "2024-01-01 INSERT_DATE EVERY=0d UNTIL=2024-01-02",
                "must be a positive duration",
            ),
            ("2024-01-02 INSERT_DATE EVERY=1d UNTIL=2024-01-01", "must not precede"),
            ("2024-01-01 INSERT_DATE EVERY=1d", "requires at least one event"),
        ],
    )
    def test_invalid_report_recurrence_rejected(self, report_line, message):
        with pytest.raises(SimulatorEventsParseError, match=message):
            parse_simulator_events(f"SIMEVENTS 1.3\nSCHEDULE\n{report_line}\n")

    def _insert_dates(self, *lines, decls=""):
        text = (
            "SIMEVENTS 1.3\n"
            + decls
            + "SCHEDULE\n"
            + "".join(f"  {line}\n" for line in lines)
        )
        return parse_simulator_events(text).insert_dates

    def test_insert_date_every_accepts_duration_variable(self):
        dates = self._insert_dates(
            "2024-01-01 INSERT_DATE EVERY=STEP UNTIL=2024-03-01",
            decls="DURATION STEP = 1mon\n",
        )
        assert dates == [
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 2, 1),
            datetime.datetime(2024, 3, 1),
        ]

    def test_insert_date_every_accepts_duration_expression(self):
        dates = self._insert_dates(
            '2024-01-01 INSERT_DATE EVERY="STEP + 1d" UNTIL=2024-01-07',
            decls="DURATION STEP = 2d\n",
        )
        assert dates == [
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 1, 4),
            datetime.datetime(2024, 1, 7),
        ]

    def test_insert_date_every_mixed_months_and_days(self):
        dates = self._insert_dates(
            "2024-01-31 INSERT_DATE EVERY=1mon1d UNTIL=2024-04-30"
        )
        # Occurrence n is start + n months (clamped), then + n days.
        assert dates == [
            datetime.datetime(2024, 1, 31),
            datetime.datetime(2024, 3, 1),
            datetime.datetime(2024, 4, 2),
        ]

    def test_insert_date_every_sub_day_duration(self):
        dates = self._insert_dates("2024-01-01 INSERT_DATE EVERY=12h UNTIL=2024-01-02")
        assert dates == [
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 1, 1, 12),
            datetime.datetime(2024, 1, 2),
        ]

    def test_insert_date_until_quoted_and_unquoted_expressions(self):
        quoted = self._insert_dates(
            '2024-01-01 INSERT_DATE EVERY=1d UNTIL="START + 2d"',
            decls="DATE START = 2024-01-01\n",
        )
        unquoted = self._insert_dates(
            "2024-01-01 INSERT_DATE EVERY=1d UNTIL=START+2d",
            decls="DATE START = 2024-01-01\n",
        )
        assert (
            quoted
            == unquoted
            == [
                datetime.datetime(2024, 1, 1),
                datetime.datetime(2024, 1, 2),
                datetime.datetime(2024, 1, 3),
            ]
        )

    def test_insert_date_keyword_and_attributes_are_case_insensitive(self):
        dates = self._insert_dates("2024-01-01 insert_date every=1d until=2024-01-02")
        assert dates == [datetime.datetime(2024, 1, 1), datetime.datetime(2024, 1, 2)]

    def test_insert_date_comment_is_kept_for_every_occurrence(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            '  2024-01-01 INSERT_DATE EVERY=1d UNTIL=2024-01-02 COMMENT="Daily"\n'
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 1, 2),
        ]
        # Each occurrence keeps the comment, and nothing else, of the statement.
        for event in doc.insert_date_events:
            assert set(event.attributes) == {"COMMENT"}
            assert event.attributes["COMMENT"].value == "Daily"
        assert doc.schedule_events == []
        assert doc.warnings == []

    def test_insert_date_creates_insert_date_events_only(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RPTRST BASIC=1\n"
            '  2024-02-01 INSERT_DATE COMMENT="Report"\n'
        )
        doc = parse_simulator_events(text)
        assert [event.event_type for event in doc.schedule_events] == ["RPTRST"]
        timeline = FakeTimeline()
        report = apply_simulator_events_document(doc, timeline, FakeProject(()))
        assert report.events_applied == 2
        assert timeline.insert_date_calls == [
            {"event_date": "2024-02-01", "comment": "Report"}
        ]

    @pytest.mark.parametrize(
        ("attributes", "message"),
        [
            ("EVERY=1d FREQ=2", r"Unknown INSERT_DATE attribute\(s\): FREQ"),
            ("UNTIL=2024-02-01", "UNTIL requires EVERY"),
            ("EVERY=-1d UNTIL=2024-02-01", "must be a positive duration"),
            ("EVERY=1mon-1d UNTIL=2024-02-01", "must be a positive duration"),
            ("EVERY=MONTH", "Unknown variable 'MONTH'"),
            ("EVERY=3", "a unit is required"),
            ("EVERY=1d UNTIL=soon!", "UNTIL must be a date expression"),
            ('EVERY="1d 2d"', "EVERY must be a duration"),
        ],
    )
    def test_invalid_insert_date_attributes_rejected(self, attributes, message):
        with pytest.raises(SimulatorEventsParseError, match=message):
            self._insert_dates(f"2024-01-01 INSERT_DATE {attributes}")

    def test_insert_date_in_group_block_rejected(self):
        with pytest.raises(SimulatorEventsParseError, match="only valid in a SCHEDULE"):
            parse_simulator_events(
                'SIMEVENTS 1.3\nGROUP "OP"\n  2024-06-01 INSERT_DATE\n'
            )

    @pytest.mark.parametrize(
        ("legacy", "suggestion"),
        [
            ("INSERT_DATE 2024-06-01", "'2024-06-01 INSERT_DATE'"),
            ("INSERT_DATE START EVERY MONTH", "'START INSERT_DATE EVERY=1mon'"),
            (
                "INSERT_DATE START EVERY 30 DAYS UNTIL START + 90d",
                "'START INSERT_DATE EVERY=30d UNTIL=\"START + 90d\"'",
            ),
            ("INSERT_DATE START EVERY 2 YEARS", "'START INSERT_DATE EVERY=24mon'"),
        ],
    )
    def test_legacy_insert_date_syntax_suggests_new_form(self, legacy, suggestion):
        with pytest.raises(SimulatorEventsParseError) as exc_info:
            parse_simulator_events(
                f"SIMEVENTS 1.3\nDATE START = 2024-01-01\nSCHEDULE\n{legacy}\n"
            )
        message = str(exc_info.value)
        assert "Line 4: INSERT_DATE is written as a SCHEDULE event" in message
        assert f"write {suggestion}" in message

    def test_v1_1_file_rejected_with_insert_date_migration_hint(self):
        with pytest.raises(
            SimulatorEventsParseError,
            match=r"expected 1\.3.*'2024-01-01 INSERT_DATE EVERY=3mon'",
        ):
            parse_simulator_events("SIMEVENTS 1.1\nUNIT METRIC\n")

    def test_v1_2_file_rejected_with_segmentspec_migration_hint(self):
        with pytest.raises(
            SimulatorEventsParseError,
            match=r"expected 1\.3.*'START SEGMENTSPEC PRESSURE_COMPONENTS=HFA'",
        ):
            parse_simulator_events("SIMEVENTS 1.2\nUNIT METRIC\n")

    def test_event_dates_parse_without_prefix(self):
        text = (
            "SIMEVENTS 1.3\nDATE START = 2024-05-15\n"
            'WELL "W"\n'
            "  START + 1d PERFORATION MDSTART=1 MDEND=2\n"
            "  2024-05-17 WCONHIST STATUS=OPEN\n"
        )
        doc = parse_simulator_events(text)
        assert [event.event_date for event in doc.wells[0].events] == [
            datetime.datetime(2024, 5, 16),
            datetime.datetime(2024, 5, 17),
        ]

    def test_at_prefix_is_rejected(self):
        text = 'SIMEVENTS 1.3\nWELL "W"\n  @2024-05-17 WCONHIST STATUS=OPEN\n'
        with pytest.raises(SimulatorEventsParseError, match="Unrecognized line"):
            parse_simulator_events(text)

    def test_datetime_literal_event(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-05-15T14:45:30.700 PERFORATION MDSTART=1 MDEND=2\n"
        )
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(
            2024, 5, 15, 14, 45, 31
        )

    def test_datetime_with_day_offset(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-05-15T14:45:30 + 2d PERFORATION MDSTART=1 MDEND=2\n"
        )
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(
            2024, 5, 17, 14, 45, 30
        )

    def test_date_variable_with_time_of_day(self):
        text = (
            "SIMEVENTS 1.3\nDATE T0 = 2024-05-15T14:45:30.700\n"
            'WELL "W"\n  T0 + 1d PERFORATION MDSTART=1 MDEND=2\n'
        )
        doc = parse_simulator_events(text)
        assert doc.wells[0].events[0].event_date == datetime.datetime(
            2024, 5, 16, 14, 45, 31
        )

    def test_fractional_seconds_round_to_nearest_second(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-05-15T14:45:30.499 PERFORATION MDSTART=1 MDEND=2\n"
            "  2024-05-15T14:45:59.900 WCONHIST STATUS=OPEN\n"
        )
        doc = parse_simulator_events(text)
        assert [event.event_date for event in doc.wells[0].events] == [
            datetime.datetime(2024, 5, 15, 14, 45, 30),
            datetime.datetime(2024, 5, 15, 14, 46, 0),
        ]

    def test_space_separated_datetime_is_rejected_with_hint(self):
        text = 'SIMEVENTS 1.3\nWELL "W"\n  2018-01-01 11:20:33 WCONHIST STATUS=OPEN\n'
        with pytest.raises(
            SimulatorEventsParseError, match="joined to the date with 'T'"
        ):
            parse_simulator_events(text)
        with pytest.raises(
            SimulatorEventsParseError, match="joined to the date with 'T'"
        ):
            parse_simulator_events("SIMEVENTS 1.3\nDATE S = 2018-01-01 11:20:33\n")

    def test_date_only_literal_is_midnight_datetime(self):
        doc = parse_simulator_events("SIMEVENTS 1.3\nDATE S = 2018-01-01\n")
        value = doc.variables["S"].value
        assert isinstance(value, datetime.datetime)
        assert value == datetime.datetime(2018, 1, 1, 0, 0, 0)


class TestDocumentQueries:
    """Query event dates, wells and groups from a parsed document (#14688)."""

    TEXT = (
        "SIMEVENTS 1.3\n"
        'WELL "OP_1"\n'
        "  2024-01-01 SEGMENT MDSTART=0 MDEND=2500\n"
        "  2024-01-01 PERFORATION MDSTART=2000 MDEND=2200\n"
        "  2024-06-01 WCONHIST STATUS=OPEN\n"
        'WELL "OP_2"\n'
        "  2024-03-01 PERFORATION MDSTART=2000 MDEND=2200\n"
        'GROUP "FIELD"\n'
        "  2024-02-01 GCONPROD CMODE=LRAT LRAT=1000\n"
        "SCHEDULE\n"
        "  2025-01-01 RPTRST BASIC=2\n"
        "  2030-01-01 INSERT_DATE\n"
    )

    @pytest.fixture
    def doc(self):
        return parse_simulator_events(self.TEXT)

    def test_event_dates_cover_all_blocks(self, doc):
        D = datetime.datetime
        assert doc.event_dates() == [
            D(2024, 1, 1),
            D(2024, 2, 1),
            D(2024, 3, 1),
            D(2024, 6, 1),
            D(2025, 1, 1),
            D(2030, 1, 1),
        ]
        assert doc.latest_event_date() == D(2030, 1, 1)
        assert doc.earliest_event_date() == D(2024, 1, 1)
        assert doc.latest_event_date(event_types=["INSERT_DATE"]) == D(2030, 1, 1)
        assert doc.latest_event_date(event_types=["NOSUCH"]) is None

    def test_date_bounds_are_inclusive(self, doc):
        D = datetime.datetime
        assert doc.event_dates(start_date=D(2024, 2, 1), end_date=D(2024, 6, 1)) == [
            D(2024, 2, 1),
            D(2024, 3, 1),
            D(2024, 6, 1),
        ]

    def test_owner_and_type_filters(self, doc):
        D = datetime.datetime
        assert [e.event_type for e in doc.events(wells=["OP_1"])] == [
            "SEGMENT",
            "PERFORATION",
            "WCONHIST",
        ]
        assert [e.event_type for e in doc.events(groups=["FIELD"])] == ["GCONPROD"]
        # Owner filters exclude SCHEDULE and INSERT_DATE events
        assert doc.event_dates(wells=["OP_2"], groups=["FIELD"]) == [
            D(2024, 2, 1),
            D(2024, 3, 1),
        ]
        assert doc.event_dates(event_types=["perforation", "rptrst"]) == [
            D(2024, 1, 1),
            D(2024, 3, 1),
            D(2025, 1, 1),
        ]

    def test_wells_and_groups_with_events(self, doc):
        assert doc.wells_with_events() == ["OP_1", "OP_2"]
        assert doc.wells_with_events(start_date=datetime.datetime(2024, 2, 1)) == [
            "OP_1",
            "OP_2",
        ]
        assert doc.wells_with_events(event_types=["WCONHIST"]) == ["OP_1"]
        assert doc.wells_with_msw_events() == ["OP_1"]
        assert doc.groups_with_events() == ["FIELD"]
        assert doc.groups_with_events(event_types=["GCONINJE"]) == []

    def test_msw_wells_include_valves_without_segment_events(self):
        doc = parse_simulator_events(
            self.TEXT
            + 'WELL "VALVE_ONLY"\n'
            + "  2024-03-01 VALVE MD=2100 TYPE=ICV STATE=OPEN CV=0.7 AREA=0.0001\n"
        )
        assert doc.wells_with_msw_events() == ["OP_1", "VALVE_ONLY"]


class TestDurations:
    """Go-style duration literals (issue #14651)."""

    @staticmethod
    def _duration(text):
        doc = parse_simulator_events(f"SIMEVENTS 1.3\nDURATION X = {text}\n")
        return doc.variables["X"].value

    @pytest.mark.parametrize(
        "literal, months, delta",
        [
            ("5d", 0, datetime.timedelta(days=5)),
            ("12h", 0, datetime.timedelta(hours=12)),
            ("30m", 0, datetime.timedelta(minutes=30)),
            ("45s", 0, datetime.timedelta(seconds=45)),
            ("2mon", 2, datetime.timedelta(0)),
            ("12h30m", 0, datetime.timedelta(hours=12, minutes=30)),
            (
                "1mon2d3h4m5s",
                1,
                datetime.timedelta(days=2, hours=3, minutes=4, seconds=5),
            ),
            ("1.5h", 0, datetime.timedelta(minutes=90)),
            ("2.5d", 0, datetime.timedelta(days=2, hours=12)),
            ("0.5m", 0, datetime.timedelta(seconds=30)),
            ("1d1.5h", 0, datetime.timedelta(days=1, minutes=90)),
            ("-3d", 0, datetime.timedelta(days=-3)),
            ("+3d", 0, datetime.timedelta(days=3)),
            ("-1mon12h", -1, datetime.timedelta(hours=-12)),
            ("0d", 0, datetime.timedelta(0)),
        ],
    )
    def test_valid_literals(self, literal, months, delta):
        assert self._duration(literal) == Duration(months, delta)

    @pytest.mark.parametrize(
        "literal, message",
        [
            ("5", "a unit is required"),
            ("2.5", "a unit is required"),
            ("5 DAYS", "DAYS suffix is not supported"),
            ("5x", "unknown unit 'x'"),
            ("5D", "unknown unit 'D'"),
            ("5min", "unknown unit 'min'.*did you mean 'mon'"),
            ("30m12h", "descending order"),
            ("1d1d", "given more than once"),
            ("1.5h30m", "fraction is only allowed on the last component"),
            ("1.5s", "fraction is not allowed on 's'"),
            ("1.5mon", "fraction is not allowed on 'mon'"),
            ("d", "Unknown variable 'd'"),
            ("1d 2h", "Malformed DURATION declaration"),
            ("1d2", "missing unit after '2'"),
        ],
    )
    def test_invalid_literals(self, literal, message):
        with pytest.raises(SimulatorEventsParseError, match=message):
            self._duration(literal)

    def test_long_malformed_durations_rejected_promptly(self, tmp_path):
        literal = "0." + "1" * 128 + "h!"
        path = tmp_path / "malformed.events"
        path.write_text(
            "SIMEVENTS 1.3\n"
            f"DURATION X = {literal}\n"
            f"DATE S = 2024-01-01 + {literal}\n"
            "SCHEDULE\n"
            f"2024-01-01 + {literal} INSERT_DATE\n",
            encoding="utf-8",
        )
        # Bound the runtime in a subprocess so a backtracking regression cannot
        # hang the test runner. Use the same source package as this test.
        result = subprocess.run(
            [sys.executable, "-m", "rips.simulator_events", str(path)],
            cwd=os.path.dirname(os.path.dirname(rips.__file__)),
            capture_output=True,
            text=True,
            timeout=10,
        )
        assert result.returncode == 1, result.stderr
        assert "3 error(s) found" in result.stdout

    def test_fractional_component_rounds_to_whole_seconds(self):
        # 0.0001h = 0.36s -> 0s; 0.001h = 3.6s -> 4s
        assert self._duration("0.0001h") == Duration()
        assert self._duration("0.001h") == Duration(delta=datetime.timedelta(seconds=4))

    def test_go_style_str(self):
        for literal, expected in (
            ("5d", "5d"),
            ("12h30m", "12h30m"),
            ("1.5h", "1h30m"),
            ("36h", "1d12h"),
            ("1mon2d3h4m5s", "1mon2d3h4m5s"),
            ("-3d", "-3d"),
            ("-1mon12h", "-1mon12h"),
            ("0d", "0s"),
        ):
            assert str(self._duration(literal)) == expected, literal
        # A mixed-sign result cannot be a single literal.
        assert str(self._duration("1mon - 1d")) == "1mon - 1d"

    def test_arithmetic_combines_months_and_fixed_parts(self):
        text = (
            "SIMEVENTS 1.3\nDURATION A = 1mon2d\nDURATION B = 12h\n"
            "DURATION C = A + B - 1d + -6h\n"
        )
        doc = parse_simulator_events(text)
        assert doc.variables["C"].value == Duration(
            1, datetime.timedelta(days=1, hours=6)
        )

    def test_hour_offsets_on_event_dates(self):
        text = (
            "SIMEVENTS 1.3\nDATE START = 2018-01-01T11:20:33 + 12h30m\n"
            "DURATION RAMP = 5d\n"
            'WELL "W"\n'
            "  START + RAMP -3d PERFORATION MDSTART=1 MDEND=2\n"
            "  START + RAMP + -1d WCONHIST STATUS=OPEN\n"
        )
        doc = parse_simulator_events(text)
        assert doc.variables["START"].value == datetime.datetime(2018, 1, 1, 23, 50, 33)
        assert [event.event_date for event in doc.wells[0].events] == [
            datetime.datetime(2018, 1, 3, 23, 50, 33),
            datetime.datetime(2018, 1, 5, 23, 50, 33),
        ]

    def test_month_offsets_clamp_to_end_of_month(self):
        text = (
            "SIMEVENTS 1.3\n"
            "DATE A = 2024-01-31 + 1mon\n"
            "DATE B = 2024-03-31 - 1mon\n"
            "DATE C = 2023-12-15T06:00:00 + 14mon\n"
            "DATE D = 2024-01-31 + 1mon1d\n"
        )
        doc = parse_simulator_events(text)
        assert doc.variables["A"].value == datetime.datetime(2024, 2, 29)
        assert doc.variables["B"].value == datetime.datetime(2024, 2, 29)
        assert doc.variables["C"].value == datetime.datetime(2025, 2, 15, 6)
        # Months are applied before the fixed part.
        assert doc.variables["D"].value == datetime.datetime(2024, 3, 1)

    def test_duration_variable_in_insert_date(self):
        text = (
            "SIMEVENTS 1.3\nDURATION STEP = 1mon\nSCHEDULE\n"
            "2024-01-31 + STEP INSERT_DATE EVERY=1d UNTIL=2024-01-31+STEP+1d\n"
        )
        doc = parse_simulator_events(text)
        assert doc.insert_dates == [
            datetime.datetime(2024, 2, 29),
            datetime.datetime(2024, 3, 1),
        ]


class TestFilterParsing:
    def _perf_with_filter(self, decls, filter_value):
        text = (
            "SIMEVENTS 1.3\n"
            + decls
            + 'WELL "W"\n'
            + f"  2018-01-01 PERFORATION MDSTART=1 MDEND=2 FILTER={filter_value}\n"
        )
        return parse_simulator_events(text)

    def test_filter_declaration_single_term(self):
        doc = parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "poro > 0.4"\n')
        value = doc.variables["F"]
        assert value.kind == "FILTER"
        expr = value.value
        assert len(expr.terms) == 1
        term = expr.terms[0]
        assert term.result_name == "PORO"  # uppercased
        assert term.result_type is None
        assert term.op == ">"
        assert term.value == 0.4

    def test_filter_declaration_two_terms_and(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "poro>0.4 AND permx > 100.0"\n'
        )
        expr = doc.variables["F"].value
        assert expr.root.op == "AND"
        assert [t.result_name for t in expr.terms] == ["PORO", "PERMX"]

    def test_filter_declaration_or_mode(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "PORO < 0.1 OR PERMX <= 10"\n'
        )
        expr = doc.variables["F"].value
        assert expr.root.op == "OR"
        assert [t.op for t in expr.terms] == ["<", "<="]

    def test_filter_all_operators(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "A > 1 AND B >= 2 AND C < 3 AND D <= 4"\n'
        )
        expr = doc.variables["F"].value
        assert [t.op for t in expr.terms] == [">", ">=", "<", "<="]
        assert [t.value for t in expr.terms] == [1.0, 2.0, 3.0, 4.0]

    def test_filter_scientific_notation_value(self):
        doc = parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "PERMX < 1.5e4"\n')
        assert doc.variables["F"].value.terms[0].value == 15000.0

    def test_filter_qualified_result_type(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "DYNAMIC_NATIVE.MY_PROPERTY > 1"\n'
        )
        term = doc.variables["F"].value.terms[0]
        assert term.result_type == "DYNAMIC_NATIVE"
        assert term.result_name == "MY_PROPERTY"

    def test_filter_qualifier_alias_case_insensitive(self):
        for qualifier, expected in (
            ("dynamic", "DYNAMIC_NATIVE"),
            ("static", "STATIC_NATIVE"),
            ("Generated", "GENERATED"),
            ("static_native", "STATIC_NATIVE"),
        ):
            doc = parse_simulator_events(
                f'SIMEVENTS 1.3\nFILTER F = "{qualifier}.my_property > 1"\n'
            )
            term = doc.variables["F"].value.terms[0]
            assert term.result_type == expected
            assert term.result_name == "MY_PROPERTY"

    def test_perforation_filter_reference_resolves(self):
        doc = self._perf_with_filter('FILTER poroperm = "poro>0.4"\n', "poroperm")
        event = doc.wells[0].events[0]
        assert event.filter is not None
        assert event.filter.name == "poroperm"
        assert event.filter.expr.terms[0].result_name == "PORO"
        # The attribute dict stays lossless.
        assert event.attributes["FILTER"].value == "poroperm"

    def test_perforation_inline_filter_expression(self):
        doc = self._perf_with_filter("", '"permx > 100 OR poro < 0.1"')
        event = doc.wells[0].events[0]
        assert event.filter is not None
        assert event.filter.name is None
        assert event.filter.expr.root.op == "OR"
        assert [t.result_name for t in event.filter.expr.terms] == ["PERMX", "PORO"]

    def test_filter_on_non_perforation_event_is_plain_attribute(self):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            '  2018-01-01 WCONHIST STATUS=OPEN FILTER="PERMX > 200"\n'
        )
        doc = parse_simulator_events(text)
        event = doc.wells[0].events[0]
        assert event.filter is None
        assert event.attributes["FILTER"].value == "PERMX > 200"

    def test_and_binds_tighter_than_or(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "A > 1 AND B > 2 OR C > 3"\n'
        )
        root = doc.variables["F"].value.root
        assert root.op == "OR"
        assert [type(c).__name__ for c in root.children] == ["FilterNode", "FilterTerm"]

    def test_not_and_parentheses(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "A > 1 AND NOT (B > 2 OR C > 3)"\n'
        )
        root = doc.variables["F"].value.root
        assert root.op == "AND"
        assert root.children[1].op == "NOT"
        assert root.children[1].children[0].op == "OR"

    def test_named_filter_reference_and_multiline(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER A = "PORO > 0.1"\n'
            'FILTER B = "PERMX > 5\n  AND NOT A"\n'
        )
        root = doc.variables["B"].value.root
        assert root.op == "AND"
        assert root.children[1].op == "NOT"
        assert root.children[1].children[0].result_name == "PORO"

    @pytest.mark.parametrize(
        "expr", ["A > 1 AND (B > 2", "A > 1 AND", "A > 1 B > 2", "NOT"]
    )
    def test_incomplete_expression_raises(self, expr):
        with pytest.raises(SimulatorEventsParseError):
            parse_simulator_events(f'SIMEVENTS 1.3\nFILTER F = "{expr}"\n')

    def test_multiline_filter_with_trailing_comment(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "PORO > 0.1\n  AND PERMX > 10" # note\n'
        )
        assert doc.variables["F"].value.root.op == "AND"

    def test_quote_in_comment_after_multiline_filter_keeps_later_lines(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nFILTER F = "PORO > 0.1\n  AND PERMX > 10" # 5" tubing\n'
            'WELL "A"\n  2024-01-01 PERFORATION MDSTART=1 MDEND=2 FILTER=F\n'
            '# 7" casing\n'
        )
        assert len(doc.wells) == 1

    def test_result_named_like_keyword_when_qualified(self):
        doc = parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "static.NOT > 0.1"\n')
        assert doc.variables["F"].value.root.result_name == "NOT"

    def test_exponential_filter_references_raise(self):
        lines = ['FILTER F0 = "PORO > 0.1"']
        lines += [f'FILTER F{i} = "F{i - 1} OR F{i - 1}"' for i in range(1, 30)]
        with pytest.raises(SimulatorEventsParseError, match="expands to"):
            parse_simulator_events("SIMEVENTS 1.3\n" + "\n".join(lines) + "\n")

    def test_well_name_containing_filter_is_not_a_continuation(self):
        doc = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "A FILTER="\nFILTER F = "PORO > 0.1\n  AND PERMX > 1"\n'
        )
        assert doc.variables["F"].value.root.op == "AND"

    def test_deeply_nested_filter_raises_parse_error(self):
        expr = "(" * 300 + "PORO > 1" + ")" * 300
        with pytest.raises(SimulatorEventsParseError, match="nests deeper"):
            parse_simulator_events(f'SIMEVENTS 1.3\nFILTER F = "{expr}"\n')

    def test_long_shallow_filter_is_accepted(self):
        expr = " OR ".join(["(PORO > 0.1)"] * 60)
        doc = parse_simulator_events(f'SIMEVENTS 1.3\nFILTER F = "{expr}"\n')
        assert len(doc.variables["F"].value.terms) == 60

    def test_deep_not_chain_through_references_raises(self):
        lines = ['FILTER F0 = "PORO > 1"']
        lines += [f'FILTER F{i} = "NOT F{i - 1}"' for i in range(1, 80)]
        with pytest.raises(SimulatorEventsParseError, match="expands to"):
            parse_simulator_events("SIMEVENTS 1.3\n" + "\n".join(lines) + "\n")

    @pytest.mark.parametrize("name", ["AND", "OR", "NOT"])
    def test_keyword_named_result_before_comparison(self, name):
        doc = parse_simulator_events(
            f'SIMEVENTS 1.3\nFILTER F = "{name} > 0.1 AND NOT {name} < 5"\n'
        )
        assert [t.result_name for t in doc.variables["F"].value.terms] == [name] * 2

    def test_unknown_filter_name_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="Unknown variable"):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "A > 1 AND G"\n')

    def test_lowercase_connector_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="uppercase AND / OR"):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "poro>0.4 and permx>1"\n')

    def test_equality_operator_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="only >, >=, < and <="):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "poro = 0.4"\n')

    def test_function_style_result_name_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="Malformed filter term"):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "SOIL(0) > 0.8"\n')

    def test_unterminated_multiline_filter_does_not_swallow_later_lines(self):
        text = 'SIMEVENTS 1.3\nFILTER F = "poro > 0.1\n\nFILTER G = "perm > 1"\n'
        with pytest.raises(SimulatorEventsParseError) as error:
            parse_simulator_events(text)
        assert [issue.loc.line for issue in error.value.errors] == [2]

    def test_unterminated_filter_error_names_cause(self):
        text = 'SIMEVENTS 1.3\nFILTER F = "poro > 0.1\n\nFILTER G = "perm > 1"\n'
        with pytest.raises(SimulatorEventsParseError, match="Unterminated multi-line"):
            parse_simulator_events(text)

    def test_non_numeric_value_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="Malformed filter term"):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "poro > high"\n')

    def test_empty_filter_expression_raises(self):
        with pytest.raises(SimulatorEventsParseError, match="Empty filter expression"):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = ""\n')

    def test_unknown_qualifier_raises_with_hint(self):
        with pytest.raises(
            SimulatorEventsParseError,
            match="Unknown result type 'DYNAMIK'.*did you mean",
        ):
            parse_simulator_events('SIMEVENTS 1.3\nFILTER F = "DYNAMIK.PORO > 1"\n')

    def test_malformed_filter_declaration_raises(self):
        with pytest.raises(
            SimulatorEventsParseError, match="Malformed FILTER declaration"
        ):
            parse_simulator_events("SIMEVENTS 1.3\nFILTER F = poro>0.4\n")

    def test_undeclared_filter_reference_raises_with_hint(self):
        with pytest.raises(SimulatorEventsParseError, match="did you mean 'poroperm'"):
            self._perf_with_filter('FILTER poroperm = "poro>1"\n', "poropermm")

    def test_wrong_kind_filter_reference_raises(self):
        with pytest.raises(
            SimulatorEventsParseError, match="is a DATE .* but a FILTER"
        ):
            self._perf_with_filter("DATE X = 2018-01-01\n", "X")

    def test_filter_variable_in_date_context_raises(self):
        text = (
            'SIMEVENTS 1.3\nFILTER F = "poro>1"\nWELL "W"\n'
            "  F PERFORATION MDSTART=1 MDEND=2\n"
        )
        with pytest.raises(
            SimulatorEventsParseError, match="is a FILTER .* but a DATE"
        ):
            parse_simulator_events(text)

    def test_non_identifier_filter_value_raises(self):
        with pytest.raises(
            SimulatorEventsParseError, match="must name a declared FILTER"
        ):
            self._perf_with_filter("", "123")

    def test_duplicate_filter_declaration_warns(self):
        text = 'SIMEVENTS 1.3\nFILTER F = "poro>1"\nFILTER F = "permx>2"\n'
        doc = parse_simulator_events(text)
        assert any("Duplicate FILTER" in w.message for w in doc.warnings)
        assert doc.variables["F"].value.terms[0].result_name == "PERMX"


class TestDiagnostics:
    def test_all_errors_reported_in_one_pass(self):
        text = (
            "SIMEVENTS 1.3\n"
            "DATE A1_STARTUP = 2018-01-01\n"
            "SET X = 2018-01-01\n"  # line 3
            'WELL "W"\n'
            "  A1_STRTUP PERFORATION MDSTART=1 MDEND=2\n"  # line 5
            "  A1_STARTUP + NOPE WCONHIST STATUS=OPEN\n"  # line 6
        )
        with pytest.raises(SimulatorEventsParseError) as excinfo:
            parse_simulator_events(text)
        assert [issue.loc.line for issue in excinfo.value.errors] == [3, 5, 6]

    def test_malformed_well_block_suppresses_cascading_errors(self):
        text = (
            "SIMEVENTS 1.3\n"
            "WELL 55_33-A-2\n"  # malformed: unquoted special characters
            "  2018-01-01 PERFORATION MDSTART=1 MDEND=2\n"
            "  2018-01-01 WCONHIST STATUS=OPEN\n"
        )
        with pytest.raises(SimulatorEventsParseError) as excinfo:
            parse_simulator_events(text)
        assert len(excinfo.value.errors) == 1
        assert "Malformed WELL line" in excinfo.value.errors[0].message

    def test_unknown_variable_hint(self):
        text = (
            "SIMEVENTS 1.3\nDATE A1_STARTUP = 2018-01-01\n"
            'WELL "W"\n  A1_STRTUP PERFORATION MDSTART=1 MDEND=2\n'
        )
        with pytest.raises(
            SimulatorEventsParseError, match="did you mean 'A1_STARTUP'"
        ):
            parse_simulator_events(text)

    def test_misspelled_keyword_hint(self):
        with pytest.raises(SimulatorEventsParseError, match="did you mean 'DURATION'"):
            parse_simulator_events("SIMEVENTS 1.3\nDURATON X = 5\n")

    @pytest.mark.parametrize(
        "lengths, expected",
        [
            (
                "FIXED_SEGMENT_LENGTH=20 MIN_SEGMENT_LENGTH=5",
                "FIXED_SEGMENT_LENGTH cannot be combined",
            ),
            (
                "FIXED_SEGMENT_LENGTH=20 MAX_SEGMENT_LENGTH=50",
                "FIXED_SEGMENT_LENGTH cannot be combined",
            ),
            (
                "MIN_SEGMENT_LENGTH=60 MAX_SEGMENT_LENGTH=50",
                "MIN_SEGMENT_LENGTH \\(60\\) exceeds MAX_SEGMENT_LENGTH \\(50\\)",
            ),
            ("MIN_SEGMENT_LENGTH=0", "MIN_SEGMENT_LENGTH must be greater than zero"),
            ("MAX_SEGMENT_LENGTH=-5", "MAX_SEGMENT_LENGTH must be greater than zero"),
            ("FIXED_SEGMENT_LENGTH=long", "FIXED_SEGMENT_LENGTH must be a number"),
        ],
    )
    def test_invalid_segment_lengths_are_parse_errors(self, lengths, expected):
        text = (
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-01-01 PERFORATION MDSTART=1 MDEND=2\n"
            f"  2024-01-01 SEGMENT MDSTART=0 MDEND=2500 {lengths}\n"  # line 4
        )
        with pytest.raises(SimulatorEventsParseError, match=expected) as excinfo:
            parse_simulator_events(text)
        assert [issue.loc.line for issue in excinfo.value.errors] == [4]

    def test_invalid_segment_lengths_are_rejected_when_merging(self):
        first = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=100 FIXED_SEGMENT_LENGTH=10\n"
        )
        first.wells[0].events[0].attributes.update(
            parse_simulator_events(
                'SIMEVENTS 1.3\nWELL "W"\n'
                "  2024-01-01 SEGMENT MDSTART=0 MDEND=100 MIN_SEGMENT_LENGTH=5\n"
            )
            .wells[0]
            .events[0]
            .attributes
        )
        with pytest.raises(
            SimulatorEventsParseError, match="FIXED_SEGMENT_LENGTH cannot be combined"
        ):
            merge_simulator_events_documents([first])

    def test_valid_segment_lengths_parse(self):
        document = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "W"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=100 MIN_SEGMENT_LENGTH=5 "
            "MAX_SEGMENT_LENGTH=5\n"
            "  2024-01-01 SEGMENT MDSTART=100 MDEND=200 FIXED_SEGMENT_LENGTH=12.5\n"
        )
        assert len(document.wells[0].events) == 2


class TestValidatorCli:
    def _write(self, tmp_path, text):
        path = tmp_path / "events.events"
        path.write_text(text)
        return str(path)

    def test_valid_file_exits_zero_with_summary(self, tmp_path, capsys):
        path = self._write(tmp_path, SAMPLE)
        assert _cli([path]) == 0
        out = capsys.readouterr().out
        assert "OK" in out
        assert "4 variable(s), 2 well block(s), 4 well event(s)" in out

    def test_invalid_file_exits_nonzero_with_errors(self, tmp_path, capsys):
        path = self._write(
            tmp_path,
            'SIMEVENTS 1.3\nSET X = 2018-01-01\nWELL "W"\n  NOPE WCONHIST A=1\n',
        )
        assert _cli([path]) == 1
        out = capsys.readouterr().out
        assert "Line 2" in out
        assert "Line 4" in out
        assert "2 error(s) found" in out

    def test_missing_file_exits_nonzero(self, tmp_path, capsys):
        assert _cli([str(tmp_path / "nope.events")]) == 1
        assert "Error" in capsys.readouterr().out


class FakeWellPathCollection:
    def __init__(self, timeline):
        self._timeline = timeline

    def event_timeline(self):
        return self._timeline


class FakeCliProject(FakeProject):
    """A project whose well path collections are discoverable via descendants."""

    def __init__(self, names, cases=(), collections=()):
        super().__init__(names, cases)
        self._collections = list(collections)

    def descendants(self, cls):
        return self._collections


class FakeInstance:
    def __init__(self, project):
        self.project = project


class TestApplyCli:
    def _write(self, tmp_path, text):
        path = tmp_path / "events.events"
        path.write_text(text)
        return str(path)

    def test_apply_exits_zero_and_reports_applied_events(
        self, tmp_path, capsys, monkeypatch
    ):
        timeline = FakeTimeline()
        project = FakeCliProject(
            ("55_33-A-1", "55_33-A-2"),
            collections=[FakeWellPathCollection(timeline)],
        )
        monkeypatch.setattr(
            rips.Instance, "find", staticmethod(lambda: FakeInstance(project))
        )
        path = self._write(tmp_path, SAMPLE)
        assert _cli([path, "--apply"]) == 0
        out = capsys.readouterr().out
        assert "Events applied: 4" in out
        assert len(timeline.perf_calls) == 2
        assert len(timeline.keyword_calls) == 2

    def test_apply_without_running_instance_exits_nonzero(
        self, tmp_path, capsys, monkeypatch
    ):
        monkeypatch.setattr(rips.Instance, "find", staticmethod(lambda: None))
        path = self._write(tmp_path, SAMPLE)
        assert _cli([path, "--apply"]) == 1
        assert "no running ResInsight instance" in capsys.readouterr().out

    def test_apply_without_well_path_collection_exits_nonzero(
        self, tmp_path, capsys, monkeypatch
    ):
        project = FakeCliProject(("55_33-A-1",), collections=[])
        monkeypatch.setattr(
            rips.Instance, "find", staticmethod(lambda: FakeInstance(project))
        )
        path = self._write(tmp_path, SAMPLE)
        assert _cli([path, "--apply"]) == 1
        assert "no well path collection" in capsys.readouterr().out

    def test_validate_only_does_not_contact_instance(
        self, tmp_path, capsys, monkeypatch
    ):
        def fail():
            raise AssertionError("Instance.find must not be called")

        monkeypatch.setattr(rips.Instance, "find", staticmethod(fail))
        path = self._write(tmp_path, SAMPLE)
        assert _cli([path]) == 0
        assert "OK" in capsys.readouterr().out


# ---------------------------------------------------------------------------
# Layer B: applying
# ---------------------------------------------------------------------------


class TestApplying:
    def _apply(self, text, names=("55_33-A-1", "55_33-A-2"), **opts):
        doc = parse_simulator_events(text)
        timeline = FakeTimeline()
        project = FakeProject(names)
        report = apply_simulator_events_document(doc, timeline, project, **opts)
        return timeline, report

    def test_same_owner_type_and_date_events_are_merged(self):
        text = (
            "SIMEVENTS 1.3\n"
            'WELL "55_33-A-1"\n'
            "  2018-01-01 WCONHIST STATUS=OPEN ORAT=100\n"
            'WELL "55_33-A-1"\n'
            "  2018-01-01 wconhist STATUS=SHUT CMODE=ORAT\n"
            "  2018-01-02 WCONHIST STATUS=OPEN\n"
            'WELL "55_33-A-2"\n'
            "  2018-01-01 WCONHIST STATUS=OPEN\n"
        )
        document = parse_simulator_events(text)
        merged = coalesce_simulator_events_document(document)

        # Normalization does not mutate the parsed source representation.
        assert len(document.wells) == 3
        assert len(merged.wells) == 2
        assert len(merged.wells[0].events) == 2

        merged_event = merged.wells[0].events[0]
        assert merged_event.event_type == "WCONHIST"
        assert merged_event.attributes["STATUS"].value == "SHUT"
        assert merged_event.attributes["ORAT"].value == 100
        assert merged_event.attributes["CMODE"].value == "ORAT"

        timeline, report = self._apply(text)
        assert report.events_applied == 3
        assert len(timeline.keyword_calls) == 3
        assert timeline.keyword_calls[0]["keyword_data"]["STATUS"] == "SHUT"
        assert timeline.keyword_calls[0]["keyword_data"]["ORAT"] == 100
        assert timeline.keyword_calls[0]["keyword_data"]["CMODE"] == "ORAT"

    def test_well_keyword_history_is_inherited_chronologically(self):
        text = (
            "SIMEVENTS 1.3\n"
            'WELL "55_33-A-1"\n'
            "  2024-01-20 WCONHIST WRAT=0.03\n"
            '  2024-01-15 WCONHIST STATUS=OPEN CMODE=RESV GRAT=4756545.5 COMMENT="Startup"\n'
            "  2024-01-15 WCONHIST ORAT=3999.99 WRAT=0.01 GRAT=550678.44 VFP=1\n"
            "  2024-01-15 WELTARG CMODE=ORAT VALUE=5000\n"
            'WELL "55_33-A-2"\n'
            "  2024-01-20 WCONHIST WRAT=0.04\n"
        )
        document = parse_simulator_events(text)
        merged = coalesce_simulator_events_document(document)

        first_well_events = merged.wells[0].events
        january_15 = next(
            event
            for event in first_well_events
            if event.event_type.upper() == "WCONHIST"
            and event.event_date == datetime.datetime(2024, 1, 15)
        )
        january_20 = next(
            event
            for event in first_well_events
            if event.event_type.upper() == "WCONHIST"
            and event.event_date == datetime.datetime(2024, 1, 20)
        )

        assert january_15.attributes["GRAT"].value == 550678.44
        assert january_15.attributes["COMMENT"].value == "Startup"
        assert january_20.attributes["STATUS"].value == "OPEN"
        assert january_20.attributes["CMODE"].value == "RESV"
        assert january_20.attributes["ORAT"].value == 3999.99
        assert january_20.attributes["WRAT"].value == 0.03
        assert january_20.attributes["GRAT"].value == 550678.44
        assert january_20.attributes["VFP"].value == 1
        assert "COMMENT" not in january_20.attributes

        # Historical state is isolated by owner and keyword type.
        assert set(merged.wells[1].events[0].attributes) == {"WRAT"}
        weltarg = next(
            event
            for event in first_well_events
            if event.event_type.upper() == "WELTARG"
        )
        assert set(weltarg.attributes) == {"CMODE", "VALUE"}

        assert len(merged.warnings) == 1
        warning = merged.warnings[0]
        assert warning.loc.line == 5
        assert "conflicting WCONHIST attribute 'GRAT'" in warning.message
        assert "previous value on line 4" in warning.message
        assert "using '550678.44'" in warning.message

        timeline, report = self._apply(text)
        assert report.events_applied == 4
        assert len(report.warnings) == 1
        assert "conflicting WCONHIST attribute 'GRAT'" in report.warnings[0]
        january_20_call = timeline.keyword_calls[0]
        assert january_20_call["event_date"] == "2024-01-20"
        assert january_20_call["keyword_data"]["STATUS"] == "OPEN"
        assert january_20_call["keyword_data"]["WRAT"] == 0.03

    def test_same_date_perforations_are_not_merged(self):
        text = (
            "SIMEVENTS 1.3\n"
            'WELL "55_33-A-1"\n'
            "  2018-01-01 PERFORATION MDSTART=1000 MDEND=1100 COMPLETION_NUMBER=1\n"
            "  2018-01-01 PERFORATION MDSTART=1200 MDEND=1300 COMPLETION_NUMBER=2\n"
        )

        document = parse_simulator_events(text)
        merged = coalesce_simulator_events_document(document)

        assert len(merged.wells[0].events) == 2

        timeline, report = self._apply(text)
        assert report.events_applied == 2
        assert report.events_skipped == 0
        assert [(call["start_md"], call["end_md"]) for call in timeline.perf_calls] == [
            (1000.0, 1100.0),
            (1200.0, 1300.0),
        ]
        assert [call["completion_number"] for call in timeline.perf_calls] == [1, 2]

    def test_group_and_schedule_events_merge_only_within_owner(self):
        text = (
            "SIMEVENTS 1.3\n"
            'GROUP "OP"\n'
            "  2018-01-01 GCONPROD CONTROL_MODE=ORAT\n"
            'GROUP "OP"\n'
            "  2018-01-01 GCONPROD OIL_TARGET=100\n"
            'GROUP "OTHER"\n'
            "  2018-01-01 GCONPROD OIL_TARGET=200\n"
            "SCHEDULE\n"
            "  2018-01-01 RPTRST BASIC=1\n"
            "SCHEDULE\n"
            "  2018-01-01 RPTRST FREQ=2\n"
        )
        merged = coalesce_simulator_events_document(parse_simulator_events(text))

        assert len(merged.groups) == 2
        assert len(merged.groups[0].events) == 1
        assert set(merged.groups[0].events[0].attributes) == {
            "CONTROL_MODE",
            "OIL_TARGET",
        }
        assert len(merged.groups[1].events) == 1
        assert len(merged.schedule_events) == 1
        assert set(merged.schedule_events[0].attributes) == {"BASIC", "FREQ"}

    def test_perforation_maps_diameter_directly(self):
        timeline, report = self._apply(SAMPLE)
        assert report.events_applied == 4  # 2 perfs + WCONHIST + WELTARG
        first = timeline.perf_calls[0]
        assert first["start_md"] == 1644.49
        assert first["end_md"] == 1664.28
        assert first["diameter"] == pytest.approx(0.2413)
        assert first["skin_factor"] == 5.0
        assert first["completion_number"] == 1
        assert first["state"] == "OPEN"
        assert first["event_date"] == "2018-01-01"

    def test_wconhist_field_translation_and_well_injection(self):
        timeline, _ = self._apply(SAMPLE)
        wconhist = next(
            c for c in timeline.keyword_calls if c["keyword_name"] == "WCONHIST"
        )
        data = wconhist["keyword_data"]
        assert data["WELL"] == "55_33-A-1"
        assert data["STATUS"] == "OPEN"
        assert data["CMODE"] == "ORAT"
        assert data["VFP_TABLE"] == 1  # VFP -> VFP_TABLE
        assert "VFP" not in data

    def test_comment_is_applied_to_timeline_event_not_keyword_data(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            '  2018-01-01 WCONHIST STATUS=OPEN COMMENT="Startup target"\n'
        )
        timeline, report = self._apply(text)

        assert report.errors == []
        assert "COMMENT" not in timeline.keyword_calls[0]["keyword_data"]
        assert timeline.created_events[0].comment == "Startup target"
        assert timeline.created_events[0].update_calls == 1

    def test_perforation_comment_is_applied(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 PERFORATION MDSTART=1 MDEND=2 COMMENT=Interval\n"
        )
        timeline, report = self._apply(text)

        assert report.errors == []
        assert timeline.perf_events[0].comment == "Interval"
        assert timeline.perf_events[0].update_calls == 1

    def test_weltarg_value_translation(self):
        timeline, _ = self._apply(SAMPLE)
        weltarg = next(
            c for c in timeline.keyword_calls if c["keyword_name"] == "WELTARG"
        )
        data = weltarg["keyword_data"]
        assert data["NEW_VALUE"] == 50  # VALUE -> NEW_VALUE
        assert data["CMODE"] == "BHP"

    def test_keyword_attributes_forward_without_special_casing(self):
        # DSHIFT is not part of the format; it forwards unchanged like any
        # other attribute instead of being stripped.
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 WCONHIST STATUS=OPEN CMODE=ORAT DSHIFT=10\n"
        )
        timeline, report = self._apply(text)
        data = timeline.keyword_calls[0]["keyword_data"]
        assert data["DSHIFT"] == 10
        assert timeline.keyword_calls[0]["event_date"] == "2018-01-01"
        assert not report.warnings

    def test_insert_dates_become_timeline_events(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 WCONHIST STATUS=OPEN\n"
            "SCHEDULE\n"
            "2018-07-01 INSERT_DATE\n"
            '2018-03-01 INSERT_DATE COMMENT="Mid-year"\n'
        )
        timeline, report = self._apply(text)
        # One timeline event per inserted date, in document order.
        assert timeline.insert_date_calls == [
            {"event_date": "2018-07-01", "comment": ""},
            {"event_date": "2018-03-01", "comment": "Mid-year"},
        ]
        assert report.events_applied == 3

    def test_radius_on_perforation_is_unknown_attribute_error(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 PERFORATION MDSTART=1 MDEND=2 RADIUS=0.1\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert any("RADIUS" in error for error in report.errors)
        assert not timeline.perf_calls

    def test_perfid_on_perforation_is_unknown_attribute_error(self):
        # PERFID is not part of the format; it is rejected like any other
        # unknown completion attribute.
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 PERFORATION MDSTART=1 MDEND=2 PERFID=Valysar\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert any("PERFID" in e for e in report.errors)
        assert not timeline.perf_calls

    def test_filter_on_keyword_event_warns_and_applies(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            '  2018-01-01 WCONHIST STATUS=OPEN FILTER="PERMX > 200"\n'
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 1
        assert "FILTER" not in timeline.keyword_calls[0]["keyword_data"]
        assert any("FILTER" in w for w in report.warnings)

    def test_unknown_well_warns_and_skips(self):
        timeline, report = self._apply(SAMPLE, names=("55_33-A-1",))
        # Second well is unknown -> its single perforation is skipped.
        assert report.events_skipped == 1
        assert any("55_33-A-2" in w for w in report.warnings)

    def test_unknown_well_error_policy_raises(self):
        from rips.exception import RipsError

        with pytest.raises(RipsError):
            self._apply(SAMPLE, names=("55_33-A-1",), on_unknown_well="error")

    def test_unknown_event_type_warns_with_hint(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 WCONHST STATUS=OPEN\n'
        _, report = self._apply(text)
        assert report.events_skipped == 1
        assert any(
            "WCONHST" in w and "did you mean 'WCONHIST'" in w for w in report.warnings
        )

    def test_perforation_missing_required_attr_is_error(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 PERFORATION MDSTART=1\n'
        _, report = self._apply(text)
        assert report.events_skipped == 1
        assert any("MDEND" in e for e in report.errors)
        assert 'Line 3 [WELL "55_33-A-1", date 2018-01-01]' in report.errors[0]

    def test_perforation_unknown_attr_is_error(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 PERFORATION MDSTART=1 MDEND=2 ZZZ=3\n'
        _, report = self._apply(text)
        assert report.events_skipped == 1
        assert any("ZZZ" in e for e in report.errors)

    def test_wellspec_partial_updates_are_cumulative_by_date(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2019-01-01 WELSPECS CROSSFLOW=False PHASE=gas\n"
            "  2018-01-01 WELSPECS GROUP=my_group REFDEPTH=1002 PHASE=water\n"
        )
        timeline, report = self._apply(text)

        assert report.errors == []
        assert report.events_applied == 2
        # Calls retain source order, but snapshots are resolved chronologically.
        assert timeline.wellspec_calls[0] == {
            "event_date": "2019-01-01",
            "well_path": timeline.wellspec_calls[0]["well_path"],
            "group_name": "my_group",
            "allow_cross_flow": False,
            "reference_depth": 1002.0,
            "well_type": "GAS",
        }
        assert timeline.wellspec_calls[1]["group_name"] == "my_group"
        assert timeline.wellspec_calls[1]["allow_cross_flow"] is True
        assert timeline.wellspec_calls[1]["well_type"] == "WATER"

    def test_wellspec_rejects_pressure_components(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 WELSPECS GROUP=G1 PRESSURE_COMPONENTS=HFA\n"
        )
        with pytest.raises(
            SimulatorEventsParseError,
            match="PRESSURE_COMPONENTS is not a WELSPECS attribute; set it on a "
            "SEGMENTSPEC event",
        ):
            parse_simulator_events(text)

    def test_segmentspec_partial_updates_are_cumulative_by_date(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2019-01-01 SEGMENTSPEC MERGE_AFTER_LAST_PERF=True LENGTH_DEPTH=inc\n"
            "  2018-01-01 SEGMENTSPEC PRESSURE_COMPONENTS=hfa ISEG=EXPORTED\n"
            "  2020-01-01 SEGMENTSPEC PRESSURE_COMPONENTS=H-- ISEG=simulator "
            'MERGE_BEFORE_FIRST_PERF=True COMMENT="Merge heel"\n'
        )
        timeline, report = self._apply(text)

        assert report.errors == []
        assert report.events_applied == 3
        calls = timeline.segment_spec_calls
        # Calls retain source order, but snapshots are resolved chronologically.
        assert calls[1] == {
            "event_date": "2018-01-01",
            "well_path": calls[1]["well_path"],
            "pressure_drop": "HFA",
            "length_and_depth": "ABS",
            "compsegs_segment_number": "Exported",
            "single_segment_before_first_perforation": False,
            "single_segment_after_last_perforation": False,
        }
        assert calls[0]["pressure_drop"] == "HFA"
        assert calls[0]["length_and_depth"] == "INC"
        assert calls[0]["compsegs_segment_number"] == "Exported"
        assert calls[0]["single_segment_after_last_perforation"] is True
        assert calls[2]["pressure_drop"] == "H--"
        assert calls[2]["length_and_depth"] == "INC"
        assert calls[2]["compsegs_segment_number"] == "AssignedBySimulator"
        assert calls[2]["single_segment_before_first_perforation"] is True
        assert calls[2]["single_segment_after_last_perforation"] is True
        assert timeline.created_events[2].comment == "Merge heel"

    def test_segmentspec_starts_from_segment_settings(self):
        document = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 SEGMENTSPEC MERGE_BEFORE_FIRST_PERF=True\n"
        )
        project = FakeProject(["55_33-A-1"])
        segments = project.well_path_by_name("55_33-A-1").segment_collection()
        segments.pressure_drop = "HFA"
        segments.length_and_depth = "INC"
        segments.compsegs_segment_number = "Exported"
        segments.single_segment_after_last_perforation = True
        timeline = FakeTimeline()

        report = apply_simulator_events_document(document, timeline, project)

        assert report.errors == []
        call = timeline.segment_spec_calls[0]
        assert call["pressure_drop"] == "HFA"
        assert call["length_and_depth"] == "INC"
        assert call["compsegs_segment_number"] == "Exported"
        assert call["single_segment_before_first_perforation"] is True
        assert call["single_segment_after_last_perforation"] is True

    def test_segmentspec_without_segments_is_applied(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 SEGMENTSPEC ISEG=EXPORTED\n"
            "  2019-01-01 PERFORATION MDSTART=1 MDEND=2\n"
        )
        timeline, report = self._apply(text)

        assert report.errors == []
        assert len(timeline.segment_spec_calls) == 1
        assert timeline.segment_calls == []

    def test_segmentspec_api_error_is_reported(self):
        class LateralTimeline(FakeTimeline):
            def add_segment_spec_event(self, **kwargs):
                raise rips.simulator_events.RipsError(
                    "SEGMENTSPEC is not supported on the lateral 'L1'"
                )

        document = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 SEGMENTSPEC ISEG=EXPORTED\n'
        )
        report = apply_simulator_events_document(
            document, LateralTimeline(), FakeProject(["55_33-A-1"])
        )

        assert report.events_applied == 0
        assert "not supported on the lateral" in report.errors[0]

    @pytest.mark.parametrize(
        "attributes,expected_error",
        [
            (
                "PRESSURE_COMPONENTS=INVALID",
                "PRESSURE_COMPONENTS must be H--, HF- or HFA, got 'INVALID'",
            ),
            ("LENGTH_DEPTH=REL", "LENGTH_DEPTH must be INC or ABS, got 'REL'"),
            ("ISEG=1", "ISEG must be EXPORTED or SIMULATOR, got '1'"),
            (
                "MERGE_BEFORE_FIRST_PERF=YES",
                "MERGE_BEFORE_FIRST_PERF must be True or False, got 'YES'",
            ),
            (
                "MERGE_AFTER_LAST_PERF=1",
                "MERGE_AFTER_LAST_PERF must be True or False, got '1'",
            ),
            ("UNKNOWN=1", "unknown SEGMENTSPEC attribute(s): UNKNOWN"),
            ("COMMENT=empty", "SEGMENTSPEC needs at least one setting attribute"),
        ],
    )
    def test_invalid_segmentspec_is_parse_error(self, attributes, expected_error):
        text = (
            f'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 SEGMENTSPEC {attributes}\n'
        )
        with pytest.raises(SimulatorEventsParseError) as exc_info:
            parse_simulator_events(text)
        assert expected_error in str(exc_info.value)
        assert "Line 3" in str(exc_info.value)

    def test_duplicate_segmentspec_is_parse_error(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2018-01-01 SEGMENTSPEC ISEG=EXPORTED\n"
            "  2018-01-01 SEGMENTSPEC LENGTH_DEPTH=INC\n"
        )
        with pytest.raises(
            SimulatorEventsParseError,
            match="SEGMENTSPEC already defined \\(first definition on line 3\\)",
        ):
            parse_simulator_events(text)

    def test_duplicate_segmentspec_across_files_is_error(self):
        first = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "W"\n  2018-01-01 SEGMENTSPEC ISEG=EXPORTED\n',
            source="a.events",
        )
        second = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "W"\n  2018-01-01 SEGMENTSPEC LENGTH_DEPTH=INC\n',
            source="b.events",
        )
        with pytest.raises(
            SimulatorEventsParseError, match="SEGMENTSPEC already defined"
        ):
            merge_simulator_events_documents([first, second])

    def test_segmentspec_in_schedule_block_is_error(self):
        text = "SIMEVENTS 1.3\nSCHEDULE\n  2018-01-01 SEGMENTSPEC ISEG=EXPORTED\n"
        timeline, report = self._apply(text)

        assert timeline.segment_spec_calls == []
        assert timeline.schedule_keyword_calls == []
        assert "SEGMENTSPEC is a completion event" in report.errors[0]

    def test_segmentspec_well_is_msw_well(self):
        document = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "A"\n  2018-01-01 SEGMENTSPEC ISEG=EXPORTED\n'
            'WELL "B"\n  2018-01-01 PERFORATION MDSTART=1 MDEND=2\n'
        )
        assert document.wells_with_msw_events() == ["A"]

    @pytest.mark.parametrize(
        "attributes,expected_error",
        [
            ("CROSSFLOW=YES", "CROSSFLOW must be True or False"),
            ("REFDEPTH=deep", "REFDEPTH must be numeric"),
            ("PHASE=steam", "PHASE must be OIL, GAS, WATER, or LIQUID"),
            ("GROUP=1", "GROUP must be a non-empty string"),
            ("UNKNOWN=1", "unknown WELSPECS attribute"),
            ("COMMENT=empty", "needs at least one setting attribute"),
        ],
    )
    def test_invalid_wellspec_is_reported_and_skipped(self, attributes, expected_error):
        text = f'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 WELSPECS {attributes}\n'
        timeline, report = self._apply(text)

        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert expected_error in report.errors[0]
        assert timeline.wellspec_calls == []

    def test_segment_mapping_creates_custom_interval(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=2500 INNER_DIAMETER=0.15 "
            "ROUGHNESS=1.0e-5\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 1
        call = timeline.segment_calls[0]
        assert call["start_md"] == 0.0
        assert call["end_md"] == 2500.0
        assert call["inner_diameter"] == 0.15
        assert call["roughness"] == pytest.approx(1.0e-5)

        well = call["well_path"]
        assert well.segment_collection().segment_interval_calls == [
            {
                "start_md": 0.0,
                "end_md": 2500.0,
                "diameter": 0.15,
                "roughness_factor": pytest.approx(1.0e-5),
            }
        ]

    def test_segment_mapping_sets_reference_md_to_first_segment(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 SEGMENT MDSTART=1500 MDEND=2500\n"
            "  2024-01-01 SEGMENT MDSTART=1200 MDEND=1500\n"
        )
        timeline, report = self._apply(text)
        assert report.errors == []
        segment_collection = timeline.segment_calls[0]["well_path"].segment_collection()
        assert segment_collection.reference_md_type == "UserDefined"
        assert segment_collection.user_defined_reference_md == 1200.0

    def test_segment_min_max_lengths_are_mapped(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=2500 MIN_SEGMENT_LENGTH=5 "
            "MAX_SEGMENT_LENGTH=50\n"
        )
        timeline, report = self._apply(text)
        assert report.errors == []
        assert report.events_applied == 1
        call = timeline.segment_calls[0]
        assert call["min_segment_length"] == 5.0
        assert call["max_segment_length"] == 50.0
        assert "fixed_segment_length" not in call

        interval = call["well_path"].segment_collection().intervals()[0]
        assert interval.segment_length_calls == [("min", 5.0), ("max", 50.0)]

    def test_segment_fixed_length_is_mapped(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=2500 FIXED_SEGMENT_LENGTH=12\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 1
        call = timeline.segment_calls[0]
        assert call["fixed_segment_length"] == 12.0
        assert "min_segment_length" not in call
        assert "max_segment_length" not in call

        interval = call["well_path"].segment_collection().intervals()[0]
        assert interval.segment_length_calls == [("fixed", 12.0)]

    def test_segment_rejects_pressure_components(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=2500 PRESSURE_COMPONENTS=HFA\n"
        )
        timeline, report = self._apply(text)

        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert "unknown SEGMENT attribute(s): PRESSURE_COMPONENTS" in report.errors[0]
        assert timeline.segment_calls == []

    def test_tubing_is_reported_as_renamed_event(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 TUBING MDSTART=0 MDEND=2500\n"
        )
        timeline, report = self._apply(text)

        assert report.events_skipped == 1
        assert timeline.keyword_calls == []
        assert any("did you mean 'SEGMENT'" in warning for warning in report.warnings)

    def test_wellspec_is_reported_as_renamed_event(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2024-01-01 WELLSPEC GROUP=FIELD\n'
        timeline, report = self._apply(text)

        assert report.events_skipped == 1
        assert timeline.wellspec_calls == []
        assert any("did you mean 'WELSPECS'" in warning for warning in report.warnings)

    def test_valve_mapping(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-03-01 VALVE MD=2100 TYPE=ICV STATE=OPEN CV=0.7 AREA=0.0001\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 1
        call = timeline.valve_calls[0]
        assert call["measured_depth"] == 2100.0
        assert call["valve_type"] == "ICV"
        assert call["state"] == "OPEN"
        assert call["flow_coefficient"] == 0.7
        assert call["area"] == pytest.approx(0.0001)

    def test_valve_missing_type_is_error(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2024-03-01 VALVE MD=2100\n'
        _, report = self._apply(text)
        assert report.events_skipped == 1
        assert any("TYPE" in e for e in report.errors)

    def test_state_mapping(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2024-02-15 STATE STATE=SHUT\n'
        timeline, report = self._apply(text)
        assert report.events_applied == 1
        assert timeline.state_calls[0]["well_state"] == "SHUT"

    def test_generic_well_keyword_pass_through(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-06-01 WRFTPLT OUTPUT_RFT=YES OUTPUT_PLT=NO OUTPUT_SEGMENT=NO\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 1
        assert report.warnings == []
        call = timeline.keyword_calls[0]
        assert call["keyword_name"] == "WRFTPLT"
        assert call["keyword_data"]["WELL"] == "55_33-A-1"
        assert call["keyword_data"]["OUTPUT_RFT"] == "YES"

    def test_typo_of_builtin_is_not_passed_through(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-01-01 PERFORATIN MDSTART=1 MDEND=2\n"
        )
        timeline, report = self._apply(text)
        assert report.events_skipped == 1
        assert timeline.keyword_calls == []
        assert any("did you mean 'PERFORATION'" in w for w in report.warnings)

    def test_schedule_events_applied_without_well(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RPTRST BASIC=2 FREQ=1\n"
            "  2024-01-01 TUNING TSINIT=1 TSMAXZ=30\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 2
        rptrst = timeline.schedule_keyword_calls[0]
        assert rptrst["keyword_name"] == "RPTRST"
        assert rptrst["keyword_data"] == {"BASIC": 2, "FREQ": 1}
        assert "WELL" not in rptrst["keyword_data"]

    def test_restart_event_creates_non_emitting_timeline_marker(self):
        text = "SIMEVENTS 1.3\nSCHEDULE\n  2024-02-01 RESTART\n"
        timeline, report = self._apply(text)

        assert report.events_applied == 1
        assert report.errors == []
        assert timeline.schedule_keyword_calls == [
            {
                "event_date": "2024-02-01",
                "keyword_name": "RESTART",
                "keyword_data": {},
            }
        ]

    def test_raw_text_event_is_applied_without_coalescing(self):
        text = (
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE PRIORITY=2\n"
            "first\nEND_RAW_TEXT\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE PRIORITY=1\n"
            "second\nEND_RAW_TEXT\n"
        )
        timeline, report = self._apply(text)

        assert report.events_applied == 2
        assert [call["text"] for call in timeline.raw_text_calls] == [
            "first\n",
            "second\n",
        ]
        assert timeline.raw_text_calls[0] == {
            "event_date": "2024-01-01",
            "text": "first\n",
            "placement": "AFTER_DATE",
            "anchor_keyword": "",
            "priority": 2,
        }

    def test_group_events_inject_group_name(self):
        text = (
            'SIMEVENTS 1.3\nGROUP "OP"\n'
            "  2020-07-01 GEFAC EFFICIENCY_FACTOR=1.0 USE_GEFAC_IN_NETWORK=YES\n"
            "  2020-07-01 GCONPROD CONTROL_MODE=LRAT LIQUID_TARGET=20000 WATER_TARGET=20000 OIL_TARGET=20000\n"
            'GROUP "WI"\n'
            "  2020-07-01 GCONINJE PHASE=WATER CONTROL_MODE=RATE SURFACE_TARGET=16000\n"
        )
        timeline, report = self._apply(text)
        assert report.events_applied == 3
        assert [call["keyword_name"] for call in timeline.schedule_keyword_calls] == [
            "GEFAC",
            "GCONPROD",
            "GCONINJE",
        ]
        assert timeline.schedule_keyword_calls[0]["keyword_data"] == {
            "GROUP": "OP",
            "EFFICIENCY_FACTOR": 1.0,
            "USE_GEFAC_IN_NETWORK": "YES",
        }
        assert timeline.schedule_keyword_calls[1]["keyword_data"]["GROUP"] == "OP"
        assert timeline.schedule_keyword_calls[2]["keyword_data"]["GROUP"] == "WI"

    def test_member_event_expands_to_unique_grouptree_events(self):
        text = (
            'SIMEVENTS 1.3\nGROUP "PRODUCERS"\n'
            '  2024-01-01 MEMBER MEMBERS="WELL_A, WELL_B,WELL_A" '
            'COMMENT="Group membership"\n'
        )
        timeline, report = self._apply(text)

        assert report.events_applied == 2
        assert report.errors == []
        assert [call["keyword_data"] for call in timeline.schedule_keyword_calls] == [
            {"CHILD_GROUP": "WELL_A", "PARENT_GROUP": "PRODUCERS"},
            {"CHILD_GROUP": "WELL_B", "PARENT_GROUP": "PRODUCERS"},
        ]
        assert all(
            event.comment == "Group membership" for event in timeline.created_events
        )

    @pytest.mark.parametrize(
        "block,event,expected_error",
        [
            ("SCHEDULE", 'MEMBER MEMBERS="A"', "needs a GROUP block"),
            ('GROUP "G"', "MEMBER", "missing required attribute"),
            (
                'GROUP "G"',
                'MEMBER MEMBERS="A,,B"',
                "non-empty names",
            ),
            (
                'GROUP "G"',
                'MEMBER MEMBERS="A" EXTRA=1',
                "unknown MEMBER attribute",
            ),
        ],
    )
    def test_invalid_member_event_is_skipped(self, block, event, expected_error):
        text = f"SIMEVENTS 1.3\n{block}\n  2024-01-01 {event}\n"
        timeline, report = self._apply(text)

        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert timeline.schedule_keyword_calls == []
        assert expected_error in report.errors[0]
        expected_scope = 'GROUP "G"' if block.startswith("GROUP") else "SCHEDULE"
        assert f"[{expected_scope}, date 2024-01-01]" in report.errors[0]

    def test_completion_event_in_schedule_block_is_error(self):
        text = "SIMEVENTS 1.3\nSCHEDULE\n  2024-01-01 PERFORATION MDSTART=1 MDEND=2\n"
        timeline, report = self._apply(text)
        assert report.events_skipped == 1
        assert timeline.schedule_keyword_calls == []
        assert any("needs a WELL block" in e for e in report.errors)

    def test_datetime_event_date_rounds_to_seconds(self):
        text = (
            'SIMEVENTS 1.3\nWELL "55_33-A-1"\n'
            "  2024-05-15T14:45:30.700 PERFORATION MDSTART=1 MDEND=2\n"
        )
        timeline, _ = self._apply(text)
        assert timeline.perf_calls[0]["event_date"] == "2024-05-15T14:45:31"

    def test_invalid_policy_value_raises(self):
        doc = parse_simulator_events(SAMPLE)
        with pytest.raises(ValueError):
            apply_simulator_events_document(
                doc, FakeTimeline(), FakeProject(["x"]), on_unknown_well="bogus"
            )

    def test_apply_report_default_is_empty(self):
        report = ApplyReport()
        assert report.events_applied == 0
        assert report.warnings == []


class TestFilterApplying:
    def _apply(self, text, case=None, cases=None, **opts):
        doc = parse_simulator_events(text)
        timeline = FakeTimeline()
        project = FakeProject(
            ["55_33-A-1"], cases=cases if cases is not None else [FakeCase()]
        )
        report = apply_simulator_events_document(
            doc, timeline, project, case=case, **opts
        )
        return timeline, project, report

    def _perf_text(self, decls, *filter_values):
        events = "".join(
            f"  2018-01-{index:02d} PERFORATION MDSTART=1 MDEND=2 FILTER={value}\n"
            for index, value in enumerate(filter_values, start=1)
        )
        return "SIMEVENTS 1.3\n" + decls + 'WELL "55_33-A-1"\n' + events

    def test_declared_filter_creates_combined_filter_and_attaches(self):
        text = self._perf_text(
            'FILTER poroperm = "poro>0.4 AND permx > 100.0"\n', "poroperm"
        )
        timeline, project, report = self._apply(text)
        assert report.events_applied == 1
        assert report.errors == []
        assert report.warnings == []  # FILTER no longer warns on PERFORATION

        combined_filters = project.cases()[0].data_filter_collection().combined_filters
        assert len(combined_filters) == 1
        combined = combined_filters[0]
        assert combined.name == "poroperm"
        assert combined.combine_mode == "AND"

        poro, permx = combined.property_filters
        assert (poro.result_variable, poro.result_type) == ("PORO", "STATIC_NATIVE")
        assert (permx.result_variable, permx.result_type) == ("PERMX", "STATIC_NATIVE")
        # '>' sets only the lower bound; the default upper bound is untouched.
        assert poro.lower_bound == 0.4
        assert poro.upper_bound == 1.0e20
        assert permx.lower_bound == 100.0
        assert poro.update_calls == 1

        assert timeline.perf_events[0].filters == [combined]

    def test_upper_bound_operators_and_or_mode(self):
        text = self._perf_text("", '"PORO < 0.1 OR PERMX <= 10"')
        _, project, report = self._apply(text)
        assert report.errors == []
        combined = project.cases()[0].data_filter_collection().combined_filters[0]
        assert combined.combine_mode == "OR"
        assert combined.name == ""  # anonymous inline filter: auto-derived name
        poro, permx = combined.property_filters
        assert poro.upper_bound == 0.1
        assert poro.lower_bound == -1.0e20
        assert permx.upper_bound == 10.0

    def test_declared_filter_shared_between_perforations(self):
        text = self._perf_text('FILTER poroperm = "poro>0.4"\n', "poroperm", "poroperm")
        timeline, project, _ = self._apply(text)
        combined_filters = project.cases()[0].data_filter_collection().combined_filters
        assert len(combined_filters) == 1
        assert timeline.perf_events[0].filters == timeline.perf_events[1].filters

    def test_not_and_nested_group_build_nested_combined_filters(self):
        text = self._perf_text("", '"PORO > 0.1 AND NOT (SOIL < 0.2 OR PERMX > 5)"')
        _, project, report = self._apply(text)
        assert report.errors == []
        top = project.cases()[0].data_filter_collection().combined_filters[0]
        assert top.combine_mode == "AND"
        assert [p.result_variable for p in top.property_filters] == ["PORO"]
        (negated,) = top.combined_filters
        assert (negated.combine_mode, negated.filter_mode) == ("OR", "EXCLUDE")
        assert len(negated.property_filters) == 2

    def test_top_level_not_makes_the_top_filter_excluding(self):
        text = self._perf_text("", '"NOT PORO > 0.1"')
        _, project, _ = self._apply(text)
        top = project.cases()[0].data_filter_collection().combined_filters[0]
        assert top.filter_mode == "EXCLUDE"
        assert top.combined_filters == []
        assert top.property_filters[0].result_variable == "PORO"

    def test_identical_inline_filters_shared_distinct_not(self):
        text = self._perf_text("", '"poro>0.4"', '"poro>0.4"', '"poro>0.5"')
        timeline, project, _ = self._apply(text)
        combined_filters = project.cases()[0].data_filter_collection().combined_filters
        assert len(combined_filters) == 2
        assert timeline.perf_events[0].filters == timeline.perf_events[1].filters
        assert timeline.perf_events[2].filters != timeline.perf_events[0].filters

    def test_unqualified_name_prefers_static_over_dynamic(self):
        # PORO exists in both STATIC_NATIVE and DYNAMIC_NATIVE in FakeCase.
        text = self._perf_text("", '"PORO > 0.2"')
        _, project, _ = self._apply(text)
        combined = project.cases()[0].data_filter_collection().combined_filters[0]
        assert combined.property_filters[0].result_type == "STATIC_NATIVE"

    def test_qualified_name_searches_only_that_type(self):
        text = self._perf_text("", '"dynamic.PORO > 0.2"')
        _, project, _ = self._apply(text)
        combined = project.cases()[0].data_filter_collection().combined_filters[0]
        assert combined.property_filters[0].result_type == "DYNAMIC_NATIVE"

    def test_explicit_case_overrides_project_first_case(self):
        explicit_case = FakeCase()
        text = self._perf_text("", '"PORO > 0.2"')
        _, project, _ = self._apply(text, case=explicit_case)
        assert explicit_case.data_filter_collection().combined_filters
        first_case = project.cases()[0]
        assert not first_case.data_filter_collection().combined_filters

    def test_filter_without_case_raises(self):
        from rips.exception import RipsError

        text = self._perf_text("", '"PORO > 0.2"')
        with pytest.raises(RipsError, match="no case is available"):
            self._apply(text, cases=[])

    def test_no_filter_without_case_is_fine(self):
        text = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 PERFORATION MDSTART=1 MDEND=2\n'
        _, _, report = self._apply(text, cases=[])
        assert report.events_applied == 1

    def test_missing_result_raises_before_applying(self):
        from rips.exception import RipsError

        text = self._perf_text("", '"NOTHERE > 1"')
        doc = parse_simulator_events(text)
        timeline = FakeTimeline()
        project = FakeProject(["55_33-A-1"], cases=[FakeCase()])
        with pytest.raises(
            RipsError,
            match="'NOTHERE' not found .searched STATIC_NATIVE, DYNAMIC_NATIVE, GENERATED",
        ):
            apply_simulator_events_document(doc, timeline, project)
        assert timeline.perf_calls == []  # nothing applied

    def test_missing_qualified_result_raises(self):
        from rips.exception import RipsError

        text = self._perf_text("", '"generated.PORO > 1"')
        with pytest.raises(RipsError, match="'PORO' not found among GENERATED results"):
            self._apply(text)

    def test_declared_but_unused_filter_creates_nothing(self):
        text = (
            'SIMEVENTS 1.3\nFILTER unused = "poro>0.4"\nWELL "55_33-A-1"\n'
            "  2018-01-01 PERFORATION MDSTART=1 MDEND=2\n"
        )
        _, project, report = self._apply(text)
        assert report.events_applied == 1
        assert not project.cases()[0].data_filter_collection().combined_filters


# ---------------------------------------------------------------------------
# Multiple files: documents are merged before matching events are coalesced
# ---------------------------------------------------------------------------

FILE_A = """\
SIMEVENTS 1.3
WELL "55_33-A-1"
  2018-01-01 WCONHIST STATUS=OPEN ORAT=100
  2018-01-01 PERFORATION MDSTART=1 MDEND=2
GROUP "OP"
  2018-01-01 GCONPROD CONTROL_MODE=ORAT
SCHEDULE
  2018-01-01 RPTRST BASIC=1
  2018-02-01 INSERT_DATE
"""

FILE_B = """\
SIMEVENTS 1.3
WELL "55_33-A-1"
  2018-01-01 WCONHIST CMODE=ORAT
  2018-01-01 PERFORATION MDSTART=3 MDEND=4
GROUP "OP"
  2018-01-01 GCONPROD OIL_TARGET=100
SCHEDULE
  2018-01-01 RPTRST FREQ=2
  2018-02-01 INSERT_DATE
  2018-03-01 INSERT_DATE
"""


class TestMultipleFiles:
    def _write(self, tmp_path, name, text):
        path = tmp_path / name
        path.write_text(text)
        return str(path)

    def _files(self, tmp_path, text_a=FILE_A, text_b=FILE_B):
        return [
            self._write(tmp_path, "a.events", text_a),
            self._write(tmp_path, "b.events", text_b),
        ]

    def test_events_from_different_files_are_merged(self, tmp_path):
        document = parse_simulator_events_files(self._files(tmp_path))
        merged = coalesce_simulator_events_document(document)

        assert len(merged.wells) == 1
        well_events = merged.wells[0].events
        wconhist = [e for e in well_events if e.event_type == "WCONHIST"]
        assert len(wconhist) == 1
        assert set(wconhist[0].attributes) == {"STATUS", "ORAT", "CMODE"}

        # Events that create domain objects are never merged.
        perforations = [e for e in well_events if e.event_type == "PERFORATION"]
        assert len(perforations) == 2

        assert len(merged.groups) == 1
        assert set(merged.groups[0].events[0].attributes) == {
            "CONTROL_MODE",
            "OIL_TARGET",
        }
        assert len(merged.schedule_events) == 1
        assert set(merged.schedule_events[0].attributes) == {"BASIC", "FREQ"}

        # The repeated 2018-02-01 insert date is reduced to one event.
        assert merged.insert_dates == [
            datetime.datetime(2018, 2, 1),
            datetime.datetime(2018, 3, 1),
        ]
        assert merged.warnings == []

    def test_source_locations_carry_file_names(self, tmp_path):
        document = parse_simulator_events_files(self._files(tmp_path))
        assert document.wells[0].loc.source == "a.events"
        assert document.wells[1].loc.source == "b.events"

    def test_merge_does_not_mutate_inputs(self):
        document_a = parse_simulator_events(FILE_A, source="a.events")
        document_b = parse_simulator_events(FILE_B, source="b.events")
        merge_simulator_events_documents([document_a, document_b])
        assert len(document_a.wells) == 1
        assert len(document_a.schedule_events) == 1

    def test_conflicting_attribute_across_files_warns_with_both_sources(self, tmp_path):
        text_b = 'SIMEVENTS 1.3\nWELL "55_33-A-1"\n  2018-01-01 WCONHIST STATUS=SHUT\n'
        files = self._files(tmp_path, text_b=text_b)

        timeline = FakeTimeline()
        report = apply_simulator_events_files(
            files, timeline, FakeProject(("55_33-A-1",))
        )

        wconhist_calls = [
            call
            for call in timeline.keyword_calls
            if call["keyword_name"] == "WCONHIST"
        ]
        assert len(wconhist_calls) == 1
        assert wconhist_calls[0]["keyword_data"]["STATUS"] == "SHUT"
        assert wconhist_calls[0]["keyword_data"]["ORAT"] == 100

        conflicts = [w for w in report.warnings if "conflicting" in w]
        assert len(conflicts) == 1
        assert conflicts[0].startswith('b.events, line 3: [WELL "55_33-A-1"')
        assert "conflicting WCONHIST attribute 'STATUS'" in conflicts[0]
        assert "previous value on line 3 of a.events" in conflicts[0]
        assert "using 'SHUT'" in conflicts[0]

    def test_identical_attribute_across_files_does_not_warn(self, tmp_path):
        files = self._files(tmp_path, text_b=FILE_A)
        document = parse_simulator_events_files(files)
        merged = coalesce_simulator_events_document(document)
        assert merged.warnings == []

    def test_unit_mismatch_is_an_error(self, tmp_path):
        text_b = "SIMEVENTS 1.3\nUNIT FIELD\n"
        with pytest.raises(SimulatorEventsParseError) as exc_info:
            parse_simulator_events_files(self._files(tmp_path, text_b=text_b))
        message = str(exc_info.value)
        assert "Unit system mismatch" in message
        assert "b.events uses FIELD" in message
        assert "a.events uses METRIC" in message

    def test_parse_errors_are_collected_from_all_files(self, tmp_path):
        bad = 'SIMEVENTS 1.3\nWELL "W"\n  NOPE WCONHIST A=1\n'
        files = self._files(tmp_path, text_a=bad, text_b="")
        with pytest.raises(SimulatorEventsParseError) as exc_info:
            parse_simulator_events_files(files)
        lines = str(exc_info.value).splitlines()
        assert len(lines) == 2
        assert lines[0].startswith("a.events, line 3:")
        assert lines[1].startswith("b.events: Empty file")

    def test_second_restart_across_files_is_an_error(self, tmp_path):
        text = "SIMEVENTS 1.3\nSCHEDULE\n  2018-01-01 RESTART\n"
        with pytest.raises(SimulatorEventsParseError) as exc_info:
            parse_simulator_events_files(
                self._files(tmp_path, text_a=text, text_b=text)
            )
        assert "b.events, line 3" in str(exc_info.value)
        assert "Only one RESTART event is allowed" in str(exc_info.value)

    def test_same_date_wellspec_across_files_is_an_error(self, tmp_path):
        text = 'SIMEVENTS 1.3\nWELL "W"\n  2018-01-01 WELSPECS GROUP=OP\n'
        with pytest.raises(SimulatorEventsParseError) as exc_info:
            parse_simulator_events_files(
                self._files(tmp_path, text_a=text, text_b=text)
            )
        message = str(exc_info.value)
        assert "WELSPECS already defined" in message
        assert "(first definition on line 3 of a.events)" in message

    def test_filter_name_collision_warns_and_keeps_each_expression(self, tmp_path):
        def text(expr):
            return (
                "SIMEVENTS 1.3\n"
                f'FILTER HIGH = "{expr}"\n'
                'WELL "55_33-A-1"\n'
                "  2018-01-01 PERFORATION MDSTART=1 MDEND=2 FILTER=HIGH\n"
            )

        files = self._files(
            tmp_path, text_a=text("PORO > 0.2"), text_b=text("PORO > 0.3")
        )
        document = parse_simulator_events_files(files)
        assert len(document.warnings) == 1
        assert "FILTER 'HIGH' is also declared on line 2 of a.events" in (
            document.warnings[0].message
        )

        case = FakeCase()
        timeline = FakeTimeline()
        report = apply_simulator_events_document(
            document, timeline, FakeProject(("55_33-A-1",)), case=case
        )
        assert report.errors == []
        combined = case.data_filter_collection().combined_filters
        assert [f.property_filters[0].lower_bound for f in combined] == [0.2, 0.3]
        assert timeline.perf_events[0].filters[0] is combined[0]
        assert timeline.perf_events[1].filters[0] is combined[1]

    def test_single_document_messages_are_unchanged(self):
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            'WELL "55_33-A-1"\n'
            "  2018-01-01 WCONHIST STATUS=OPEN\n"
            "  2018-01-01 WCONHIST STATUS=SHUT\n"
        )
        report = apply_simulator_events_document(
            document, FakeTimeline(), FakeProject(("55_33-A-1",))
        )
        assert report.warnings[0].startswith('Line 4: [WELL "55_33-A-1"')
        assert "previous value on line 3)" in report.warnings[0]

    def test_cli_validates_and_applies_multiple_files(
        self, tmp_path, capsys, monkeypatch
    ):
        timeline = FakeTimeline()
        project = FakeCliProject(
            ("55_33-A-1",), collections=[FakeWellPathCollection(timeline)]
        )
        monkeypatch.setattr(
            rips.Instance, "find", staticmethod(lambda: FakeInstance(project))
        )
        files = self._files(tmp_path)

        assert _cli([*files, "--apply"]) == 0
        out = capsys.readouterr().out
        assert f"{files[0]}, {files[1]}: OK" in out
        assert "2 well block(s), 4 well event(s)" in out
        # One merged WCONHIST, two perforations, one GCONPROD, one RPTRST and
        # two inserted dates (the repeated 2018-02-01 is applied once).
        assert "Events applied: 7" in out
        assert len(timeline.keyword_calls) == 1
        assert len(timeline.perf_calls) == 2

    def test_cli_reports_errors_with_file_names(self, tmp_path, capsys):
        bad = 'SIMEVENTS 1.3\nWELL "W"\n  NOPE WCONHIST A=1\n'
        files = self._files(tmp_path, text_b=bad)
        assert _cli(files) == 1
        out = capsys.readouterr().out
        assert "b.events, line 3:" in out
        assert "1 error(s) found" in out


# ---------------------------------------------------------------------------
# Integration: drives the real WellEventTimeline API (needs a ResInsight
# instance provided by conftest.py).
# ---------------------------------------------------------------------------


class TestSimulatorEventsIntegration:
    @pytest.fixture
    def project_with_case_and_wells(self, rips_instance, initialize_test):
        """Load the TEST10K case and import two well paths from .dev files."""
        case_root = dataroot.PATH + "/TEST10K_FLT_LGR_NNC"
        project = rips_instance.project
        case = project.load_case(path=case_root + "/TEST10K_FLT_LGR_NNC.EGRID")
        project.import_well_paths(
            well_path_files=[
                case_root + "/wellpath_a.dev",
                case_root + "/wellpath_b.dev",
            ]
        )
        well_path_coll = project.descendants(rips.WellPathCollection)[0]
        return project, case, well_path_coll.event_timeline()

    def test_wconhist_invalid_item_names_report_context_and_valid_names(
        self, project_with_case_and_wells
    ):
        project, _case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN INVALID_FIELD=1.0\n"
        )

        report = apply_simulator_events_document(document, timeline, project)

        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert len(report.errors) == 1
        error_msg = report.errors[0]
        assert f'Line 3 [WELL "{well.name}", date 2024-01-01]' in error_msg
        assert (
            "Keyword 'WCONHIST' contains invalid item names: INVALID_FIELD" in error_msg
        )
        assert "Valid item names are:" in error_msg

    def test_comment_is_listed_as_valid_item_name(self, project_with_case_and_wells):
        """COMMENT is accepted on every keyword, so it must be suggested when the user
        mistypes it, e.g. as COMMENTS (issue #14636)."""
        project, _case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2018-06-08 WTRACER TRACER=T1 CONCENTRATION=1.0 COMMENTS=typo\n"
        )

        report = apply_simulator_events_document(document, timeline, project)

        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert len(report.errors) == 1
        error_msg = report.errors[0]
        assert "Keyword 'WTRACER' contains invalid item names: COMMENTS" in error_msg

        valid_names = error_msg.split("Valid item names are:")[1]
        assert "COMMENT" in valid_names
        # COMMENT must be listed once, in addition to the opm-common item names.
        assert [name.strip(" .") for name in valid_names.split(",")].count(
            "COMMENT"
        ) == 1

    def test_comment_attribute_is_accepted_on_keyword_event(
        self, project_with_case_and_wells
    ):
        """COMMENT must stay event metadata and not be rejected as an invalid item name."""
        project, _case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            '  2018-06-08 WTRACER TRACER=T1 CONCENTRATION=1.0 COMMENT="Tracer start"\n'
        )

        report = apply_simulator_events_document(document, timeline, project)

        assert report.errors == []
        assert report.events_applied == 1

    def test_unknown_keyword_reports_context_and_continues(
        self, project_with_case_and_wells
    ):
        project, _case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 NOT_A_KEYWORD VALUE=1\n"
            "  2024-01-02 WCONHIST STATUS=OPEN\n"
        )

        report = apply_simulator_events_document(document, timeline, project)

        assert report.events_applied == 1
        assert report.events_skipped == 1
        assert len(report.errors) == 1
        error_msg = report.errors[0]
        assert f'Line 3 [WELL "{well.name}", date 2024-01-01]' in error_msg
        assert "Keyword 'NOT_A_KEYWORD' is not recognized by opm-common" in error_msg

    def test_generic_well_keywords_use_export_alias(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]

        export_alias = "SIMULATOR_EVENTS_EXPORT_ALIAS"
        settings = well.completion_settings()
        settings.well_name_for_export = export_alias
        settings.update()

        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN CMODE=ORAT ORAT=100\n"
            "  2024-01-01 WELTARG CMODE=ORAT VALUE=200\n"
            "  2024-01-01 WRFTPLT OUTPUT_RFT=YES OUTPUT_PLT=NO OUTPUT_SEGMENT=NO\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        schedule = timeline.generate_schedule_text(
            eclipse_case=case,
            first_date_as_comment=False,
        )
        for keyword in ("WCONHIST", "WELTARG", "WRFTPLT"):
            block = schedule.split(keyword, 1)[1].split("/", 1)[0]
            assert f"'{export_alias}'" in block
            assert f"'{well.name}'" not in block

    def test_rptrst_boolean_values_emit_bare_mnemonics(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN\n"
            "SCHEDULE\n"
            "  2024-01-01 RPTRST BASIC=2 DEN=True ROCKC=True RPORV=True "
            "RFIP=True FLOWS=True FLORES=True NORST=False\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.events_applied == 2

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[]
        )
        rptrst_block = schedule.split("RPTRST", 1)[1].split("/", 1)[0]
        tokens = rptrst_block.split()

        assert "BASIC=2" in tokens
        for flag in ("DEN", "ROCKC", "RPORV", "RFIP", "FLOWS", "FLORES"):
            assert flag in tokens
            assert f"{flag}=True" not in rptrst_block
        assert "NORST" not in tokens

    def test_raw_text_placement_and_priority(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN\n"
            "SCHEDULE\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE PRIORITY=5\n"
            "-- after-date-late\nEND_RAW_TEXT\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE PRIORITY=-1\n"
            "-- after-date-early\nEND_RAW_TEXT\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=BEFORE_KEYWORD ANCHOR=WCONHIST\n"
            "-- before-wconhist\nEND_RAW_TEXT\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_KEYWORD ANCHOR=WCONHIST\n"
            "-- after-wconhist\nEND_RAW_TEXT\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=END_OF_DATE\n"
            "-- end-of-date\nEND_RAW_TEXT\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, first_date_as_comment=False
        )

        positions = [
            schedule.index(marker)
            for marker in (
                "DATES",
                "-- after-date-early",
                "-- after-date-late",
                "-- before-wconhist",
                "WCONHIST",
                "-- after-wconhist",
                "-- end-of-date",
            )
        ]
        assert positions == sorted(positions)

    def test_raw_text_only_schedule_is_generated(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        document = parse_simulator_events(
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=AFTER_DATE\n"
            "-- raw-only\nEND_RAW_TEXT\n"
        )

        apply_simulator_events_document(document, timeline, project)
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, first_date_as_comment=False
        )
        assert "DATES" in schedule
        assert "-- raw-only\n" in schedule

        schedule_with_date_comment = timeline.generate_schedule_text(eclipse_case=case)
        assert "-- Date: 1 JAN 2024\n-- raw-only\n" in schedule_with_date_comment

    def test_raw_text_missing_anchor_fails_generation(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        document = parse_simulator_events(
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "  2024-01-01 RAW_TEXT PLACEMENT=BEFORE_KEYWORD ANCHOR=COMPDAT\n"
            "text\nEND_RAW_TEXT\n"
        )

        apply_simulator_events_document(document, timeline, project)
        with pytest.raises(rips.RipsError, match="COMPDAT.*not emitted"):
            timeline.generate_schedule_text(eclipse_case=case)

    def test_event_comment_precedes_generated_keyword(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            '  2024-01-01 WCONHIST STATUS=OPEN COMMENT="Startup target"\n'
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        schedule = timeline.generate_schedule_text(eclipse_case=case)
        assert "-- Startup target\nWCONHIST\n" in schedule
        assert "COMMENT" not in schedule

    def test_group_sections_generate_group_keywords(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2020-07-01 WCONHIST STATUS=OPEN CMODE=ORAT\n"
            'GROUP "OP"\n'
            "  2020-07-01 GEFAC EFFICIENCY_FACTOR=1.0 USE_GEFAC_IN_NETWORK=YES\n"
            "  2020-07-01 GCONPROD CONTROL_MODE=LRAT LIQUID_TARGET=20000 "
            "WATER_TARGET=20000 OIL_TARGET=20000\n"
            'GROUP "WI"\n'
            "  2020-07-01 GCONINJE PHASE=WATER CONTROL_MODE=RATE "
            "SURFACE_TARGET=16000\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.events_applied == 4

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[]
        )
        assert "GEFAC" in schedule
        assert "GCONPROD" in schedule
        assert "GCONINJE" in schedule
        assert "'OP'" in schedule
        assert "'WI'" in schedule

    def test_member_event_generates_grouptree(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN\n"
            'GROUP "PRODUCERS"\n'
            '  2024-01-01 MEMBER MEMBERS="WELL_A,WELL_B"\n'
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.events_applied == 3

        schedule = timeline.generate_schedule_text(eclipse_case=case)
        grouptree_block = schedule.split("GRUPTREE", 1)[1].split("\n/\n", 1)[0]
        normalized_block = " ".join(grouptree_block.split())
        assert "'WELL_A' 'PRODUCERS'" in normalized_block
        assert "'WELL_B' 'PRODUCERS'" in normalized_block

    def test_wellspec_updates_settings_and_generates_cumulative_welspecs(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2018-01-01 WELSPECS GROUP=my_group REFDEPTH=1002 PHASE=water\n"
            "  2019-01-01 WELSPECS CROSSFLOW=False REFDEPTH=1000 PHASE=oil\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.events_applied == 2

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, first_date_as_comment=False, align_columns=True
        )
        assert schedule.count("WELSPECS\n") == 2
        blocks = schedule.split("WELSPECS\n")[1:]
        first_record = " ".join(blocks[0].split("\n/\n", 1)[0].split())
        second_record = " ".join(blocks[1].split("\n/\n", 1)[0].split())

        assert "'my_group'" in first_record
        assert "1002" in first_record
        assert "'WATER'" in first_record
        assert "'YES'" in first_record
        assert "1*" not in first_record.split("'my_group'", 1)[1].split("1002", 1)[0]

        assert "'my_group'" in second_record
        assert "1000" in second_record
        assert "'OIL'" in second_record
        assert "'NO'" in second_record

        timeline.set_timestamp(timestamp="2018-06-01")
        settings = well.completion_settings()
        assert settings.group_name_for_export == "my_group"
        assert settings.allow_well_cross_flow is True
        assert settings.reference_depth_for_export == 1002
        assert settings.well_type_for_export == "WATER"

        timeline.set_timestamp(timestamp="2019-06-01")
        settings = well.completion_settings()
        assert settings.group_name_for_export == "my_group"
        assert settings.allow_well_cross_flow is False
        assert settings.reference_depth_for_export == 1000
        assert settings.well_type_for_export == "OIL"

    def test_set_timestamp_with_only_keyword_events(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.2\n"
            f'WELL "{well.name}"\n'
            "  2019-01-01 WCONHIST STATUS=OPEN CMODE=ORAT ORAT=100\n"
        )
        apply_simulator_events_document(document, timeline, project)

        timeline.set_timestamp(timestamp="2019-01-05")

        assert "WCONHIST" in timeline.generate_schedule_text(eclipse_case=case)

    def test_set_timestamp_with_only_schedule_keyword_events(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        document = parse_simulator_events(
            "SIMEVENTS 1.2\nSCHEDULE\n2019-01-01 RPTRST BASIC=2\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        timeline.set_timestamp(timestamp="2019-01-05")

        assert "RPTRST" in timeline.generate_schedule_text(eclipse_case=case)

    def test_set_timestamp_fails_when_events_reference_unknown_well(
        self, project_with_case_and_wells
    ):
        project, _, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        timeline.add_perf_event(
            event_date="2019-01-01", well_path=well, start_md=10.0, end_md=20.0
        )
        well.delete()

        with pytest.raises(rips.exception.RipsError, match="no well path"):
            timeline.set_timestamp(timestamp="2019-01-05")

    def test_set_timestamp_fails_when_only_some_events_fail(
        self, project_with_case_and_wells
    ):
        project, _, timeline = project_with_case_and_wells
        well_ok, well_deleted = project.well_paths()[0], project.well_paths()[1]
        timeline.add_perf_event(
            event_date="2019-01-01", well_path=well_ok, start_md=10.0, end_md=20.0
        )
        timeline.add_perf_event(
            event_date="2019-01-01", well_path=well_deleted, start_md=10.0, end_md=20.0
        )
        well_deleted.delete()

        with pytest.raises(rips.exception.RipsError, match="no well path"):
            timeline.set_timestamp(timestamp="2019-01-05")

        perforations = well_ok.completions().perforations().perforations()
        assert len(perforations) == 1

    def test_set_timestamp_applies_well_event_alongside_keyword_event(
        self, project_with_case_and_wells
    ):
        project, _, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        timeline.add_keyword_event_internal(
            event_date="2019-01-01", keyword_name="RPTRST"
        )
        timeline.add_perf_event(
            event_date="2019-01-01", well_path=well, start_md=10.0, end_md=20.0
        )

        timeline.set_timestamp(timestamp="2019-01-05")

        assert len(well.completions().perforations().perforations()) == 1

    def test_restart_truncates_generated_schedule(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        well = project.well_paths()[0]
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WCONHIST STATUS=OPEN CMODE=ORAT ORAT=100\n"
            "  2024-02-01 WCONHIST STATUS=OPEN CMODE=ORAT ORAT=200\n"
            "  2024-03-01 WCONHIST STATUS=OPEN CMODE=ORAT ORAT=300\n"
            "SCHEDULE\n"
            "2024-01-15 INSERT_DATE\n"
            "2024-04-01 INSERT_DATE\n"
            "  2024-02-01 RESTART\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        schedule = timeline.generate_schedule_text(
            eclipse_case=case,
            first_date_as_comment=False,
        )
        assert "1 'JAN' 2024" not in schedule
        assert "15 'JAN' 2024" not in schedule
        assert "1 'FEB' 2024" in schedule
        assert "1 'MAR' 2024" in schedule
        assert "1 'APR' 2024" in schedule
        assert " 100" not in schedule
        assert " 200" in schedule
        assert " 300" in schedule
        assert "RESTART\n" not in schedule

    def test_insert_date_only_document_generates_schedule(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        document = parse_simulator_events(
            "SIMEVENTS 1.3\nSCHEDULE\n"
            '2024-02-01 INSERT_DATE EVERY=1mon UNTIL=2024-04-01 COMMENT="Quarterly"\n'
            "2024-06-01 INSERT_DATE\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        schedule = timeline.generate_schedule_text(
            eclipse_case=case,
            first_date_as_comment=False,
        )

        # Three occurrences of the recurring statement plus the single date.
        assert report.events_applied == 4
        assert "1 'FEB' 2024" in schedule
        assert "1 'MAR' 2024" in schedule
        assert "1 'APR' 2024" in schedule
        assert "1 'JUN' 2024" in schedule
        # The comment of the statement follows every generated date.
        assert schedule.count("-- Quarterly") == 3

    def test_end_is_first_keyword_after_date(self, project_with_case_and_wells):
        project, case, timeline = project_with_case_and_wells
        document = parse_simulator_events(
            "SIMEVENTS 1.3\nSCHEDULE\n"
            "2024-01-01 RPTRST BASIC=2 FREQ=1\n"
            "2024-01-01 END\n"
        )

        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        schedule = timeline.generate_schedule_text(
            eclipse_case=case,
            first_date_as_comment=False,
        )

        date_position = schedule.index("1 'JAN' 2024")
        end_position = schedule.index("\nEND\n", date_position)
        rptrst_position = schedule.index("\nRPTRST\n", date_position)
        assert date_position < end_position < rptrst_position

    def test_apply_creates_perforations_and_schedule(self, project_with_case_and_wells):
        """End-to-end: parse -> apply -> set_timestamp -> generate schedule."""
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        # Reference the real well name; MD range is valid for well path A.
        text = (
            "SIMEVENTS 1.3\n"
            "UNIT METRIC\n"
            "DATE START = 2024-01-01\n"
            "DURATION RAMP = 5d\n"
            f'WELL "{well.name}"\n'
            "  START         PERFORATION  MDSTART=2000  MDEND=2200  DIAMETER=0.1  SKIN=0.5  COMPLETION_NUMBER=1\n"
            "  START + RAMP  WCONHIST     STATUS=OPEN  CMODE=ORAT  VFP=1\n"
            "  START + RAMP  WELTARG      CMODE=BHP  VALUE=50\n"
            "SCHEDULE\n"
            "2024-07-01 INSERT_DATE\n"
        )
        document = parse_simulator_events(text)
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.events_applied == 4

        # Materialize completions from the perforation event.
        timeline.set_timestamp(timestamp="2024-01-15")
        perforations = well.completions().perforations().perforations()
        assert len(perforations) > 0, "Perforation should be created from event"
        perf = perforations[0]
        # DIAMETER is passed directly to the perforation event.
        assert perf.diameter == pytest.approx(0.1)
        assert abs(perf.start_measured_depth - 2000.0) < 1.0
        assert abs(perf.end_measured_depth - 2200.0) < 1.0

        # The generated schedule should carry the mapped keywords, and the
        # INSERT_DATE date should appear as a bare DATES entry (issue #14514).
        schedule = timeline.generate_schedule_text(
            eclipse_case=case,
            export_msw_for_wells=[],
        )
        assert "COMPDAT" in schedule
        assert "WCONHIST" in schedule
        assert "WELTARG" in schedule
        assert "1 'JUL' 2024" in schedule, (
            "INSERT_DATE date should be emitted as a DATES entry"
        )

    def test_segment_lengths_are_applied_to_interval(self, project_with_case_and_wells):
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENT MDSTART=0 MDEND=1000 MIN_SEGMENT_LENGTH=5 "
            "MAX_SEGMENT_LENGTH=50\n"
            "  2024-01-01 SEGMENT MDSTART=1000 MDEND=2500 FIXED_SEGMENT_LENGTH=25\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.events_applied == 2

        events = timeline.descendants(rips.WellEventSegment)
        min_max_event = next(e for e in events if e.end_md == 1000.0)
        assert min_max_event.min_segment_length == (True, 5.0)
        assert min_max_event.max_segment_length == (True, 50.0)
        assert min_max_event.fixed_segment_length[0] is False

        def check_intervals():
            intervals = {
                (i.start_md, i.end_md): i for i in well.segment_collection().intervals()
            }
            min_max = intervals[(0.0, 1000.0)]
            assert min_max.min_segment_length == (True, 5.0)
            assert min_max.max_segment_length == (True, 50.0)
            assert min_max.fixed_segment_length[0] is False
            fixed = intervals[(1000.0, 2500.0)]
            assert fixed.fixed_segment_length == (True, 25.0)
            assert fixed.min_segment_length[0] is False
            assert fixed.max_segment_length[0] is False

        check_intervals()
        timeline.set_timestamp(timestamp="2024-12-24")
        check_intervals()

    def test_apply_full_event_coverage_and_schedule(self, project_with_case_and_wells):
        """All event kinds from well_event_schedule.py expressed as SIMEVENTS."""
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        text = (
            "SIMEVENTS 1.3\n"
            "UNIT METRIC\n"
            "DATE STARTUP = 2024-01-01\n"
            "DURATION RAMP = 31d\n"
            f'WELL "{well.name}"\n'
            "  STARTUP         SEGMENTSPEC  PRESSURE_COMPONENTS=HFA\n"
            "  STARTUP         SEGMENT      MDSTART=0  MDEND=2500  INNER_DIAMETER=0.15  ROUGHNESS=1.0e-5\n"
            "  STARTUP + RAMP  PERFORATION  MDSTART=2000  MDEND=2200  DIAMETER=0.1  SKIN=0.5  COMPLETION_NUMBER=1\n"
            "  2024-05-15T14:45:30.700  PERFORATION  MDSTART=2300  MDEND=2350  DIAMETER=0.1  SKIN=0.4  COMPLETION_NUMBER=2\n"
            "  2024-03-01      VALVE        MD=2100  TYPE=ICV  STATE=OPEN  CV=0.7  AREA=0.0001\n"
            "  2024-02-15      STATE        STATE=OPEN\n"
            "  2024-01-15      WCONHIST     STATUS=OPEN  CMODE=RESV  ORAT=3999.99  VFP=1\n"
            "  2024-05-01      WELTARG      CMODE=ORAT  VALUE=5000.0\n"
            "  2024-06-01      WRFTPLT      OUTPUT_RFT=YES  OUTPUT_PLT=NO  OUTPUT_SEGMENT=NO\n"
            "SCHEDULE\n"
            "  STARTUP  RPTRST    BASIC=2  FREQ=1\n"
            "  STARTUP  GRUPTREE  CHILD_GROUP=OP  PARENT_GROUP=FIELD\n"
            "  STARTUP  TUNING    TSINIT=1  TSMAXZ=30  NEWTMX=12\n"
        )
        document = parse_simulator_events(text)
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.warnings == []
        assert report.events_applied == 12

        segment_intervals = well.descendants(rips.SegmentInterval)
        assert any(
            segment.start_md == 0.0 and segment.end_md == 2500.0
            for segment in segment_intervals
        )

        timeline.set_timestamp(timestamp="2024-12-24")
        assert well.segment_collection().pressure_drop == "HFA"
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )
        for keyword in (
            "COMPDAT",
            "COMPLUMP",
            "WCONHIST",
            "WELTARG",
            "WRFTPLT",
            "RPTRST",
            "GRUPTREE",
            "TUNING",
        ):
            assert keyword in schedule, f"{keyword} missing from schedule"
        # The datetime perforation must surface as a DATES entry with TIME.
        assert "14:45:31" in schedule
        assert "'HFA'" in schedule.split("WELSEGS", 1)[1].split("/", 1)[0]

    def test_segmentspec_alone_redefines_welsegs_and_compsegs(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENTSPEC  PRESSURE_COMPONENTS=HFA\n"
            "  2024-01-01 SEGMENT      MDSTART=0  MDEND=2500\n"
            "  2024-01-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
            "  2024-06-01 SEGMENTSPEC  PRESSURE_COMPONENTS=H--  LENGTH_DEPTH=INC\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        timeline.set_timestamp(timestamp="2024-12-24")

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )
        headers = [block.split("/", 1)[0] for block in schedule.split("WELSEGS\n")[1:]]
        assert len(headers) == 2
        assert "'HFA'" in headers[0]
        assert "'ABS'" in headers[0]
        assert "'H--'" in headers[1]
        assert "'INC'" in headers[1]
        assert schedule.count("COMPSEGS\n") == 2

    def test_segmentspec_iseg_and_merge_settings_change_export(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=0  MDEND=2500  MAX_SEGMENT_LENGTH=20\n"
            "  2024-01-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
            "  2024-06-01 SEGMENTSPEC  ISEG=EXPORTED  MERGE_BEFORE_FIRST_PERF=True "
            "MERGE_AFTER_LAST_PERF=True\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        timeline.set_timestamp(timestamp="2024-12-24")

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )

        def data_rows(keyword, index):
            block = schedule.split(f"{keyword}\n")[index + 1].split("\n/", 1)[0]
            return [
                line.split()
                for line in block.splitlines()
                if line.strip() and not line.strip().startswith("--")
            ]

        # The first WELSEGS row is the header, and the first COMPSEGS row the well.
        before_segments = data_rows("WELSEGS", 0)[1:]
        after_segments = data_rows("WELSEGS", 1)[1:]
        assert len(after_segments) < len(before_segments)

        # Without ISEG a COMPSEGS row ends with the end MD; with ISEG the segment
        # number follows the defaulted items.
        before_connections = data_rows("COMPSEGS", 0)[1:]
        after_connections = data_rows("COMPSEGS", 1)[1:]
        assert before_connections
        assert len(before_connections) == len(after_connections)
        segment_numbers = {int(row[0]) for row in after_segments}
        for row in before_connections:
            assert len(row) == 7
        for row in after_connections:
            assert row[6] == "4*"
            assert int(row[7]) in segment_numbers

    def test_segmentspec_updates_segment_settings_at_timestamp(
        self, project_with_case_and_wells
    ):
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENTSPEC  PRESSURE_COMPONENTS=HFA  ISEG=EXPORTED\n"
            "  2024-06-01 SEGMENTSPEC  LENGTH_DEPTH=INC  MERGE_AFTER_LAST_PERF=True\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        assert report.events_applied == 2

        timeline.set_timestamp(timestamp="2024-03-01")
        segments = well.segment_collection()
        assert segments.pressure_drop == "HFA"
        assert segments.length_and_depth == "ABS"
        assert segments.compsegs_segment_number == "Exported"
        assert segments.single_segment_after_last_perforation is False

        timeline.set_timestamp(timestamp="2024-12-24")
        segments = well.segment_collection()
        assert segments.pressure_drop == "HFA"
        assert segments.length_and_depth == "INC"
        assert segments.compsegs_segment_number == "Exported"
        assert segments.single_segment_after_last_perforation is True

    def test_segment_comments_are_written_above_the_well_welsegs_only(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well_a = next(wp for wp in project.well_paths() if "A" in wp.name)
        well_b = next(wp for wp in project.well_paths() if "B" in wp.name)
        for well, export_name in ((well_a, "WA"), (well_b, "WB")):
            settings = well.completion_settings()
            settings.well_name_for_export = export_name
            settings.update()

        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well_a.name}"\n'
            '  2024-01-01 SEGMENT      MDSTART=0  MDEND=2500  COMMENT="Segments A"\n'
            "  2024-01-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
            '  2024-03-01 SEGMENTSPEC  PRESSURE_COMPONENTS=HF-  COMMENT="Unchanged"\n'
            '  2024-06-01 SEGMENTSPEC  PRESSURE_COMPONENTS=H--  COMMENT="Hydrostatic"\n'
            f'WELL "{well_b.name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=0  MDEND=2500\n"
            "  2024-01-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
            "  2024-03-01 SEGMENT      MDSTART=2500  MDEND=2600\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well_a, well_b]
        )

        # The comment of a well's event is written once, directly above its own WELSEGS
        assert schedule.count("-- Segments A\n") == 1
        welsegs_a = schedule.split("-- Segments A\nWELSEGS\n", 1)[1].split("/", 1)[0]
        assert "'WA'" in welsegs_a

        # A SEGMENTSPEC that does not change the output writes no WELSEGS, and its
        # comment is not attached to the WELSEGS of another well at the same date
        assert "-- Unchanged" not in schedule

        welsegs_h = schedule.split("-- Hydrostatic\nWELSEGS\n", 1)[1].split("/", 1)[0]
        assert "'WA'" in welsegs_h
        assert "'H--'" in welsegs_h

    def test_add_segment_spec_event_with_optional_merge_flags(
        self, project_with_case_and_wells
    ):
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        segments = well.segment_collection()
        segments.single_segment_before_first_perforation = True
        segments.single_segment_after_last_perforation = True
        segments.update()

        event = timeline.add_segment_spec_event(well_path=well, pressure_drop="HFA")
        assert event.pressure_drop == "HFA"
        assert event.single_segment_before_first_perforation is True
        assert event.single_segment_after_last_perforation is True

        event = timeline.add_segment_spec_event(
            well_path=well,
            event_date="2024-02-01",
            single_segment_before_first_perforation=False,
            single_segment_after_last_perforation=None,
        )
        assert event.single_segment_before_first_perforation is False
        assert event.single_segment_after_last_perforation is True

    def test_partial_api_segment_spec_events_inherit_from_preceding_event(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=0  MDEND=2500\n"
            "  2024-01-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
        )
        assert apply_simulator_events_document(document, timeline, project).errors == []
        segments = well.segment_collection()
        assert segments.pressure_drop == "HF-"
        assert segments.length_and_depth == "ABS"

        # Partial events created without applying the timeline in between
        january = timeline.add_segment_spec_event(
            well_path=well, event_date="2024-01-01", pressure_drop="HFA"
        )
        february = timeline.add_segment_spec_event(
            well_path=well, event_date="2024-02-01", length_and_depth="INC"
        )
        assert january.pressure_drop == "HFA"
        assert january.length_and_depth == "ABS"
        assert february.pressure_drop == "HFA"
        assert february.length_and_depth == "INC"

        # An event before the first one starts from the state before the timeline
        earlier = timeline.add_segment_spec_event(
            well_path=well, event_date="2023-12-01", compsegs_segment_number="Exported"
        )
        assert earlier.pressure_drop == "HF-"
        assert earlier.length_and_depth == "ABS"

        timeline.set_timestamp(timestamp="2024-12-24")
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )
        headers = [block.split("/", 1)[0] for block in schedule.split("WELSEGS\n")[1:]]
        assert len(headers) == 2
        assert "'HFA'" in headers[0]
        assert "'ABS'" in headers[0]
        assert "'HFA'" in headers[1]
        assert "'INC'" in headers[1]

    def test_add_wellspec_event_with_optional_reference_depth(
        self, project_with_case_and_wells
    ):
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        event = timeline.add_wellspec_event(well_path=well, group_name="G1")
        # The returned proxy exposes an unset reference depth as an empty string.
        assert event.reference_depth == ""

    def test_non_optional_method_argument_rejects_none(
        self, project_with_case_and_wells
    ):
        _project, case, _timeline = project_with_case_and_wells
        view = case.create_view()

        with pytest.raises(rips.RipsError, match='Boolean argument "None"'):
            view.set_grid_cells_visible(visible=None)

    def test_legacy_pressure_drop_is_migrated_to_segment_settings(
        self, rips_instance, project_with_case_and_wells, tmp_path
    ):
        """Project files written before SIMEVENTS 1.3 store the pressure drop in
        the completion settings and on WELLSPEC events."""
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WELSPECS GROUP=G1\n"
            "  2024-06-01 WELSPECS GROUP=G2\n"
        )
        assert apply_simulator_events_document(document, timeline, project).errors == []

        project_file = tmp_path / "legacy_pressure_drop.rsp"
        project.save(str(project_file))
        xml = project_file.read_text()
        for tag in ("PressureDrop", "LengthAndDepth"):
            xml = re.sub(rf"\s*<{tag}>[^<]*</{tag}>", "", xml)
        xml = xml.replace(
            "<WellPathCompletionSettings>",
            "<WellPathCompletionSettings><PressureDrop>HFA</PressureDrop>"
            "<LengthAndDepth>INC</LengthAndDepth>",
        )
        legacy_values = iter(["HFA", "H--"])
        xml = re.sub(
            "<WellEventWellSpec>",
            lambda _match: (
                "<WellEventWellSpec>"
                f"<PressureDrop>{next(legacy_values)}</PressureDrop>"
                "<BaselinePressureDrop>HF-</BaselinePressureDrop>"
            ),
            xml,
        )
        project_file.write_text(xml)

        project = rips_instance.project.open(str(project_file))
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        segments = well.segment_collection()
        assert segments.pressure_drop == "HFA"
        assert segments.length_and_depth == "INC"

        segment_specs = project.descendants(rips.WellEventSegmentSpec)
        assert sorted(event.pressure_drop for event in segment_specs) == ["H--", "HFA"]
        timeline = project.descendants(rips.WellPathCollection)[0].event_timeline()
        assert timeline.event_dates(event_types=["SEGMENTSPEC"]) == [
            datetime.datetime(2024, 1, 1),
            datetime.datetime(2024, 6, 1),
        ]
        assert all(event.length_and_depth == "INC" for event in segment_specs)

    def test_pre_wellspec_pressure_drop_project_keeps_segment_pressure_drop(
        self, rips_instance, project_with_case_and_wells, tmp_path
    ):
        """Project files written before #14958 have WELLSPEC events without a
        pressure drop, and the pressure drop in the segment collection."""
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        segments = well.segment_collection()
        segments.pressure_drop = "HFA"
        segments.update()
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WELSPECS GROUP=G1\n"
            "  2024-06-01 WELSPECS GROUP=G2\n"
        )
        assert apply_simulator_events_document(document, timeline, project).errors == []

        project_file = tmp_path / "pre_wellspec_pressure_drop.rsp"
        project.save(str(project_file))
        xml = project_file.read_text()
        wellspec_blocks = re.findall(
            r"<WellEventWellSpec>.*?</WellEventWellSpec>", xml, flags=re.DOTALL
        )
        assert wellspec_blocks
        assert not any("PressureDrop" in block for block in wellspec_blocks)

        project = rips_instance.project.open(str(project_file))
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        assert well.segment_collection().pressure_drop == "HFA"
        assert project.descendants(rips.WellEventSegmentSpec) == []

    def test_legacy_pressure_drop_migration_creates_events_on_change_only(
        self, rips_instance, project_with_case_and_wells, tmp_path
    ):
        project, _case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 WELSPECS GROUP=G1\n"
            "  2024-03-01 WELSPECS GROUP=G2\n"
            "  2024-06-01 WELSPECS GROUP=G3\n"
        )
        assert apply_simulator_events_document(document, timeline, project).errors == []

        project_file = tmp_path / "legacy_pressure_drop_changes.rsp"
        project.save(str(project_file))
        xml = re.sub(
            r"\s*<PressureDrop>[^<]*</PressureDrop>", "", project_file.read_text()
        )
        legacy_values = iter(["HF-", "HF-", "H--"])
        xml = re.sub(
            "<WellEventWellSpec>",
            lambda _match: (
                "<WellEventWellSpec>"
                f"<PressureDrop>{next(legacy_values)}</PressureDrop>"
                "<BaselinePressureDrop>HF-</BaselinePressureDrop>"
            ),
            xml,
        )
        project_file.write_text(xml)

        project = rips_instance.project.open(str(project_file))
        segment_specs = project.descendants(rips.WellEventSegmentSpec)
        assert [event.pressure_drop for event in segment_specs] == ["H--"]
        timeline = project.descendants(rips.WellPathCollection)[0].event_timeline()
        assert timeline.event_dates(event_types=["SEGMENTSPEC"]) == [
            datetime.datetime(2024, 6, 1)
        ]

    def test_segmentspec_without_change_does_not_redefine_segments(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENTSPEC  PRESSURE_COMPONENTS=HFA\n"
            "  2024-01-01 SEGMENT      MDSTART=0  MDEND=2500\n"
            "  2024-01-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
            "  2024-06-01 SEGMENTSPEC  PRESSURE_COMPONENTS=HFA\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        timeline.set_timestamp(timestamp="2024-12-24")

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )
        assert schedule.count("WELSEGS\n") == 1
        assert schedule.count("COMPSEGS\n") == 1

    def test_segmentspec_before_segments_does_not_write_segments(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENTSPEC  PRESSURE_COMPONENTS=H--\n"
            "  2024-03-01 SEGMENT      MDSTART=0  MDEND=2500\n"
            "  2024-03-01 PERFORATION  MDSTART=1000  MDEND=1200\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []
        timeline.set_timestamp(timestamp="2024-12-24")

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )
        headers = [block.split("/", 1)[0] for block in schedule.split("WELSEGS\n")[1:]]
        assert len(headers) == 1
        assert "'H--'" in headers[0]
        assert schedule.index("WELSPECS") < schedule.index("WELSEGS")

    def test_segmentspec_on_lateral_is_error(self, project_with_case_and_wells):
        project, _case, timeline = project_with_case_and_wells
        main = project.well_path_collection().add_new_object(rips.ModeledWellPath)
        main.name = "MAIN"
        main.update()
        geometry = main.well_path_geometry()
        geometry.reference_point = [3736.27, 4630.61, 4133.5]
        geometry.update()
        for target in ([0.0, 0.0, 0.0], [800.0, 200.0, 20.0]):
            geometry.append_well_target(target)
        geometry.update()
        lateral = main.append_lateral(400.0)
        lateral.name = "LAT"
        lateral.update()
        lateral_geometry = lateral.well_path_geometry()
        lateral_geometry.append_well_target([600.0, -100.0, 20.0])
        lateral_geometry.update()

        document = parse_simulator_events(
            'SIMEVENTS 1.3\nWELL "LAT"\n  2024-01-01 SEGMENTSPEC  ISEG=EXPORTED\n'
        )
        report = apply_simulator_events_document(document, timeline, project)

        assert report.events_applied == 0
        assert report.events_skipped == 1
        assert "SEGMENTSPEC is not supported on the lateral 'LAT'" in report.errors[0]

    def test_segment_events_set_user_defined_reference_md(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=1500  MDEND=2500\n"
            "  2024-01-01 SEGMENT      MDSTART=1200  MDEND=1500\n"
            "  2024-01-01 PERFORATION  MDSTART=2000  MDEND=2200\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        segment_collection = well.segment_collection()
        assert segment_collection.reference_md_type == "UserDefined"
        assert segment_collection.user_defined_reference_md == 1200.0

        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[well]
        )
        header = schedule.split("WELSEGS\n", 1)[1].split("/", 1)[0]
        header_values = [
            line.split()
            for line in header.splitlines()
            if line.strip() and not line.strip().startswith("--")
        ][0]
        top_length = float(header_values[2])
        assert top_length == pytest.approx(1200.0)

        segment_collection.reference_md_type = "GridEntryPoint"
        segment_collection.update()
        timeline.set_timestamp(timestamp="2024-12-24")
        segment_collection = well.segment_collection()
        assert segment_collection.reference_md_type == "UserDefined"
        assert segment_collection.user_defined_reference_md == 1200.0

    def test_event_depths_are_exported_unmodified_in_welsegs(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells

        reference = (3736.27, 4630.61, 4133.5)
        main = project.well_path_collection().add_new_object(rips.ModeledWellPath)
        main.name = "MAIN"
        main.update()
        geometry = main.well_path_geometry()
        geometry.reference_point = list(reference)
        geometry.update()
        for x, y, z in [
            (3736.27, 4630.61, 4133.5),
            (4556.6, 4868.06, 4160.31),
            (5105.97, 5198.67, 4148.41),
            (5422.32, 5747.19, 4137.33),
        ]:
            geometry.append_well_target(
                [x - reference[0], y - reference[1], z - reference[2]]
            )
        geometry.update()

        tie_in_md = 5100.37
        lateral = main.append_lateral(tie_in_md)
        lateral.name = "LAT"
        lateral.update()
        lateral_geometry = lateral.well_path_geometry()
        for x, y, z in [(5300.0, 4900.0, 4150.0), (5600.0, 4800.0, 4150.0)]:
            lateral_geometry.append_well_target(
                [x - reference[0], y - reference[1], z - reference[2]]
            )
        lateral_geometry.update()
        main_name = next(
            wp.name for wp in project.well_paths() if wp.name.startswith("MAIN")
        )

        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{main_name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=4450.37  MDEND=6201.73\n"
            "  2024-01-01 PERFORATION  MDSTART=5012.41  MDEND=5187.93\n"
            'WELL "LAT"\n'
            "  2024-01-01 PERFORATION  MDSTART=5300.11  MDEND=5420.77\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        timeline.set_timestamp(timestamp="2024-01-15")
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[main]
        )
        block = schedule.split("WELSEGS\n", 1)[1].split("\n/", 1)[0]
        lines = [
            line.split()
            for line in block.splitlines()
            if line.strip() and not line.strip().startswith("--")
        ]
        assert float(lines[0][2]) == 4450.37
        assert lines[0][4] == "'ABS'"

        # Segment number -> (branch, node MD) and the outlet of the first lateral segment
        nodes = {}
        lateral_outlet = None
        for row in lines[1:]:
            segment, branch, outlet, length = (
                int(row[0]),
                int(row[2]),
                int(row[3]),
                float(row[4]),
            )
            nodes[segment] = (branch, length)
            if branch != 1 and lateral_outlet is None:
                lateral_outlet = outlet

        main_mds = [md for branch, md in nodes.values() if branch == 1]
        lateral_mds = [md for branch, md in nodes.values() if branch != 1]
        for md in (5012.41, 5187.93, 6201.73, tie_in_md):
            assert md in main_mds
        for md in (5300.11, 5420.77):
            assert md in lateral_mds
        assert nodes[lateral_outlet] == (1, tie_in_md)

    def test_lateral_tied_in_above_first_segment_connects_at_explicit_depth(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells

        # A vertical section of 3400 m, so that the main well enters the grid at MD 3400
        reference = (3736.27, 4630.61, 733.5)
        main = project.well_path_collection().add_new_object(rips.ModeledWellPath)
        main.name = "MAIN"
        main.update()
        geometry = main.well_path_geometry()
        geometry.reference_point = list(reference)
        geometry.update()
        for x, y, z in [
            (3736.27, 4630.61, 733.5),
            (3736.27, 4630.61, 4133.5),
            (3896.64, 4657.71, 4140.22),
            (4038.31, 4631.15, 4151.36),
            (4281.36, 4709.82, 4158.3),
            (4556.6, 4868.06, 4160.31),
        ]:
            geometry.append_well_target(
                [x - reference[0], y - reference[1], z - reference[2]]
            )
        geometry.update()

        tie_in_md = 3400.0
        lateral = main.append_lateral(tie_in_md)
        lateral.name = "LAT"
        lateral.update()
        lateral_geometry = lateral.well_path_geometry()
        for x, y, z in [(3900.0, 4640.0, 4140.0), (4100.0, 4700.0, 4150.0)]:
            lateral_geometry.append_well_target(
                [x - reference[0], y - reference[1], z - reference[2]]
            )
        lateral_geometry.update()
        main_name = next(
            wp.name for wp in project.well_paths() if wp.name.startswith("MAIN")
        )

        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{main_name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=3600  MDEND=3610\n"
            "  2024-01-01 PERFORATION  MDSTART=3600  MDEND=3610\n"
            'WELL "LAT"\n'
            "  2024-01-01 SEGMENT      MDSTART=3400  MDEND=3600\n"
            "  2024-01-01 SEGMENT      MDSTART=3600  MDEND=3610  INNER_DIAMETER=0.1\n"
            "  2024-01-01 PERFORATION  MDSTART=3600  MDEND=3610\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        timeline.set_timestamp(timestamp="2024-01-15")
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[main]
        )
        block = schedule.split("WELSEGS\n", 1)[1].split("\n/", 1)[0]
        lines = [
            line.split()
            for line in block.splitlines()
            if line.strip() and not line.strip().startswith("--")
        ]

        # The well heel is moved up to the tie-in, and the lateral is connected to it
        assert float(lines[0][2]) == tie_in_md
        nodes = {}
        lateral_outlet = None
        for row in lines[1:]:
            segment, branch, outlet, length = (
                int(row[0]),
                int(row[2]),
                int(row[3]),
                float(row[4]),
            )
            nodes[segment] = (branch, length)
            if branch != 1 and lateral_outlet is None:
                lateral_outlet = outlet
        assert lateral_outlet == 1

        main_mds = [md for branch, md in nodes.values() if branch == 1 and md <= 3610.0]
        lateral_mds = [
            md for branch, md in nodes.values() if branch != 1 and md <= 3610.0
        ]
        # Nodes are only placed at the depths from the events, not in the middle of the intervals
        assert main_mds == [3600.0, 3610.0]
        assert lateral_mds == [3600.0, 3610.0]

    def test_laterals_above_first_segment_connect_at_their_tie_in(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells

        reference = (3736.27, 4630.61, 733.5)

        def relative(target):
            return [t - r for t, r in zip(target, reference)]

        main = project.well_path_collection().add_new_object(rips.ModeledWellPath)
        main.name = "MAIN"
        main.update()
        geometry = main.well_path_geometry()
        geometry.reference_point = list(reference)
        geometry.update()
        for target in [
            (3736.27, 4630.61, 733.5),
            (3736.27, 4630.61, 4133.5),
            (3896.64, 4657.71, 4140.22),
            (4038.31, 4631.15, 4151.36),
            (4281.36, 4709.82, 4158.3),
            (4556.6, 4868.06, 4160.31),
        ]:
            geometry.append_well_target(relative(target))
        geometry.update()

        def add_lateral(parent, name, tie_in_md, targets):
            lateral = parent.append_lateral(tie_in_md)
            lateral.name = name
            lateral.update()
            lateral_geometry = lateral.well_path_geometry()
            for target in targets:
                lateral_geometry.append_well_target(relative(target))
            lateral_geometry.update()
            return lateral

        # LAT and NESTED share the junction at the heel, VALVED is tied in between the heel and the first segment
        lateral = add_lateral(
            main, "LAT", 3400.0, [(3900.0, 4640.0, 4140.0), (4100.0, 4700.0, 4150.0)]
        )
        add_lateral(
            lateral,
            "NESTED",
            3400.0,
            [(3900.0, 4610.0, 4145.0), (4100.0, 4580.0, 4155.0)],
        )
        valved = add_lateral(
            main,
            "VALVED",
            3500.0,
            [(3950.0, 4700.0, 4142.0), (4100.0, 4780.0, 4150.0)],
        )

        # The outlet valve is located on the lateral, and does not move the connection to the parent
        icv_template = project.valve_templates().add_template(
            completion_type="ICV",
            orifice_diameter=12.5,
            flow_coefficient=0.85,
            user_label="ICV",
        )
        valved.enable_outlet_valve(
            enable=True, icv_template=icv_template, use_custom_valve_md=True
        )
        tie_in = valved.tie_in()
        tie_in.custom_outlet_valve_md = (True, 3550.0)
        tie_in.update()

        main_name = next(
            wp.name for wp in project.well_paths() if wp.name.startswith("MAIN")
        )
        # The perforation starts above the first segment, which gives no node
        document = parse_simulator_events(
            "SIMEVENTS 1.3\n"
            f'WELL "{main_name}"\n'
            "  2024-01-01 SEGMENT      MDSTART=3600  MDEND=3610\n"
            "  2024-01-01 PERFORATION  MDSTART=3550  MDEND=3610\n"
        )
        report = apply_simulator_events_document(document, timeline, project)
        assert report.errors == []

        timeline.set_timestamp(timestamp="2024-01-15")
        schedule = timeline.generate_schedule_text(
            eclipse_case=case, export_msw_for_wells=[main]
        )
        block = schedule.split("WELSEGS\n", 1)[1].split("\n/", 1)[0]
        lines = [
            line.split()
            for line in block.splitlines()
            if line.strip() and not line.strip().startswith("--")
        ]
        assert float(lines[0][2]) == 3400.0

        nodes = {}
        branch_outlets = {}
        for row in lines[1:]:
            segment, branch, outlet, length = (
                int(row[0]),
                int(row[2]),
                int(row[3]),
                float(row[4]),
            )
            nodes[segment] = (branch, length)
            branch_outlets.setdefault(branch, outlet)

        # Branch 2 is LAT, 3 is NESTED and 4 is VALVED
        assert branch_outlets[2] == 1
        assert branch_outlets[3] == 1
        assert nodes[branch_outlets[4]] == (1, 3500.0)

        main_mds = [md for branch, md in nodes.values() if branch == 1 and md <= 3610.0]
        assert main_mds == [3500.0, 3600.0, 3610.0]

    def test_apply_unknown_well_warns_and_applies_nothing(
        self, project_with_case_and_wells
    ):
        project, _case, timeline = project_with_case_and_wells
        text = (
            'SIMEVENTS 1.3\nWELL "NO_SUCH_WELL"\n'
            "  2024-01-01 PERFORATION MDSTART=1 MDEND=2\n"
        )
        document = parse_simulator_events(text)
        report = apply_simulator_events_document(document, timeline, project)
        assert report.events_applied == 0
        assert any("NO_SUCH_WELL" in w for w in report.warnings)

    def test_apply_filter_creates_combined_filter_on_perforation(
        self, project_with_case_and_wells
    ):
        """FILTER declaration -> case-level combined filter attached to the perforation."""
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        text = (
            "SIMEVENTS 1.3\n"
            'FILTER hiperm = "PERMX > 50.0"\n'
            f'WELL "{well.name}"\n'
            "  2024-01-01 PERFORATION MDSTART=2000 MDEND=2200 DIAMETER=0.1 FILTER=hiperm\n"
        )
        document = parse_simulator_events(text)
        report = apply_simulator_events_document(document, timeline, project, case=case)
        assert report.errors == []
        assert report.warnings == []
        assert report.events_applied == 1

        # The declared filter exists at case level under its declaration name.
        combined = next(
            f for f in case.data_filter_collection().filters() if f.name == "hiperm"
        )
        assert combined.combine_mode == "AND"
        property_filter = combined.filters()[0]
        assert property_filter.lower_bound == 50.0
        # Only the lower bound was set; the upper bound keeps the result max
        # (PERMX in TEST10K tops out at exactly 100.0).
        assert property_filter.upper_bound == 100.0

        # The filter survives materialization onto the perforation interval.
        timeline.set_timestamp(timestamp="2024-01-15")
        perforations = well.completions().perforations().perforations()
        assert len(perforations) == 1
        cell_filter = perforations[0].cell_filter()
        assert cell_filter is not None
        assert cell_filter.name == "hiperm"

    def test_apply_not_filter_creates_excluding_nested_filter(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        text = (
            "SIMEVENTS 1.3\n"
            'FILTER lo = "static.PERMX < 10"\n'
            f'WELL "{well.name}"\n'
            '  2024-01-01 PERFORATION MDSTART=2000 MDEND=2200 FILTER="static.PORO > 0.1 AND NOT lo"\n'
        )
        document = parse_simulator_events(text)
        report = apply_simulator_events_document(document, timeline, project, case=case)
        assert report.errors == []

        collection = case.data_filter_collection()
        top = collection.filters()[0]
        low = collection.add_combined_filter(combine_mode="AND")
        low_pf = low.add_property_filter(
            result_variable="PERMX", result_type="STATIC_NATIVE"
        )
        low_pf.upper_bound = 10.0
        low_pf.update()
        low_mask = case.filtered_cells(filter=low)
        top_mask = case.filtered_cells(filter=top)
        assert any(top_mask)
        assert any(low_mask)
        assert not any(t and lo for t, lo in zip(top_mask, low_mask))

    def test_apply_inline_filter_gets_auto_derived_name(
        self, project_with_case_and_wells
    ):
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        text = (
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            '  2024-01-01 PERFORATION MDSTART=2000 MDEND=2200 FILTER="static.PERMX >= 50"\n'
        )
        document = parse_simulator_events(text)
        report = apply_simulator_events_document(document, timeline, project, case=case)
        assert report.errors == []
        assert report.events_applied == 1

        filters = case.data_filter_collection().filters()
        assert len(filters) == 1
        # Anonymous inline filter: ResInsight auto-derives a descriptive name.
        assert "PERMX" in filters[0].name

    def test_apply_filter_missing_result_raises_and_applies_nothing(
        self, project_with_case_and_wells
    ):
        from rips.exception import RipsError

        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        text = (
            "SIMEVENTS 1.3\n"
            f'WELL "{well.name}"\n'
            '  2024-01-01 PERFORATION MDSTART=2000 MDEND=2200 FILTER="NO_SUCH_RESULT > 1"\n'
        )
        document = parse_simulator_events(text)
        with pytest.raises(RipsError, match="NO_SUCH_RESULT"):
            apply_simulator_events_document(document, timeline, project, case=case)
        assert case.data_filter_collection().filters() == []

    def test_perf_event_filter_round_trip(self, project_with_case_and_wells):
        """Direct timeline API: add_filter / cell_filter on the perf event itself."""
        project, case, timeline = project_with_case_and_wells
        well = next(wp for wp in project.well_paths() if "A" in wp.name)

        combined = case.data_filter_collection().add_combined_filter(
            name="Round Trip", combine_mode="AND"
        )
        perf_event = timeline.add_perf_event(
            event_date="2024-01-01",
            well_path=well,
            start_md=2000.0,
            end_md=2200.0,
            state="OPEN",
        )
        assert perf_event.cell_filter() is None
        perf_event.add_filter(filter=combined)
        cell_filter = perf_event.cell_filter()
        assert cell_filter is not None
        assert cell_filter.name == "Round Trip"
