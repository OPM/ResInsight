import uuid
import grpc

import SimulatorTables_pb2
import SimulatorTables_pb2_grpc

import PdmObject_pb2

from .pdmobject import add_method
from .project import Project
from .resinsight_classes import Reservoir, WellPath

from typing import Dict, List, Optional


@add_method(WellPath)
def __custom_init__(
    self: WellPath, pb2_object: PdmObject_pb2.PdmObject, channel: grpc.Channel
) -> None:
    self.__well_path_stub = SimulatorTables_pb2_grpc.WellPathStub(channel)


@add_method(WellPath)
def trajectory_properties(
    self: WellPath,
    resampling_interval: float,
    case: Optional[Reservoir] = None,
) -> Dict[str, List[float]]:
    """Extracts properties from a well path trajectory.

    Arguments:
        resampling_interval (float): Interval in measured depth.
        case (Optional[Reservoir]): For a well path ensemble, extract the geometry used
            for this realization. The default well geometry is used if not given.

    Returns:
        Dict of properties.

    Raises:
        RipsError: If the case of a well path ensemble realization cannot be opened.
    """

    if resampling_interval <= 0.0:
        raise ValueError("Resampling interval must be positive.")

    # Property names that will be used as both dict keys and temp key suffixes
    properties = [
        "coordinate_x",
        "coordinate_y",
        "coordinate_z",
        "measured_depth",
        "azimuth",
        "inclination",
        "dogleg",
    ]

    # Generate temporary keys with shared UUID
    shared_uuid = uuid.uuid4()
    temp_keys = {prop: f"{shared_uuid}_{prop}" for prop in properties}

    self.extract_well_path_properties_internal(
        resampling_interval=resampling_interval,
        case=case,
        coordinate_x=temp_keys["coordinate_x"],
        coordinate_y=temp_keys["coordinate_y"],
        coordinate_z=temp_keys["coordinate_z"],
        measured_depth=temp_keys["measured_depth"],
        azimuth=temp_keys["azimuth"],
        inclination=temp_keys["inclination"],
        dogleg=temp_keys["dogleg"],
    )

    # Get the results from the key-value store.
    project = self.ancestor(Project)
    if project:
        result = {
            prop: project.key_values(temp_key, dtype="float64")
            for prop, temp_key in temp_keys.items()
        }

        # Delete results form key-value store.
        for temp_key in temp_keys.values():
            project.remove_key_values(temp_key)

        return result
    else:
        return {}


@add_method(WellPath)
def add_well_log(
    self: WellPath,
    name: str,
    measured_depth: List[float],
    channel_data: Dict[str, List[float]],
    tvd_msl: Optional[List[float]] = None,
    tvd_rkb: Optional[List[float]] = None,
) -> object:
    """Add imported well log data to well path.

    Arguments:
        name (str): Name of the well log.
        measured_depth (List[float]): Array of measured depth values.
        channel_data (Dict[str, List[float]]): Dictionary mapping channel names to their values.
        tvd_msl (List[float], optional): Array of TVD MSL values. Must match measured_depth length if provided.
        tvd_rkb (List[float], optional): Array of TVD RKB values. Must match measured_depth length if provided.

    Returns:
        The created well log object.
    """

    if not name:
        raise ValueError("Name cannot be empty")

    if not measured_depth:
        raise ValueError("Measured depth list cannot be empty")

    if not isinstance(measured_depth, list):
        raise TypeError("Measured depth must be a list")

    if not channel_data:
        raise ValueError("Channel data dictionary cannot be empty")

    if not isinstance(channel_data, dict):
        raise TypeError("Channel data must be a dictionary")

    # Validate measured depth values are numeric
    try:
        float_measured_depth = [float(v) for v in measured_depth]
    except (ValueError, TypeError) as e:
        raise TypeError("All measured depth values must be numeric") from e

    # Validate optional TVD parameters
    validated_tvd_msl = None
    validated_tvd_rkb = None

    if tvd_msl is not None:
        if not isinstance(tvd_msl, list):
            raise TypeError("tvd_msl must be a list")

        if len(tvd_msl) != len(measured_depth):
            raise ValueError(
                f"tvd_msl has {len(tvd_msl)} values but measured depth has {len(measured_depth)} values"
            )

        try:
            validated_tvd_msl = [float(v) for v in tvd_msl]
        except (ValueError, TypeError) as e:
            raise TypeError("All tvd_msl values must be numeric") from e

    if tvd_rkb is not None:
        if not isinstance(tvd_rkb, list):
            raise TypeError("tvd_rkb must be a list")

        if len(tvd_rkb) != len(measured_depth):
            raise ValueError(
                f"tvd_rkb has {len(tvd_rkb)} values but measured depth has {len(measured_depth)} values"
            )

        try:
            validated_tvd_rkb = [float(v) for v in tvd_rkb]
        except (ValueError, TypeError) as e:
            raise TypeError("All tvd_rkb values must be numeric") from e

    # Validate channel data
    validated_channels = {}
    for channel_name, values in channel_data.items():
        if not channel_name:
            raise ValueError("Channel name cannot be empty")

        if not isinstance(values, list):
            raise TypeError(f"Values for channel '{channel_name}' must be a list")

        if not values:
            raise ValueError(
                f"Values list for channel '{channel_name}' cannot be empty"
            )

        if len(values) != len(measured_depth):
            raise ValueError(
                f"Channel '{channel_name}' has {len(values)} values but measured depth has {len(measured_depth)} values"
            )

        # Validate that all values are numeric
        try:
            validated_channels[channel_name] = [float(v) for v in values]
        except (ValueError, TypeError) as e:
            raise TypeError(
                f"All values in channel '{channel_name}' must be numeric"
            ) from e

    # Store data in key-value store and prepare for GRPC call
    project = self.ancestor(Project)
    if not project:
        raise RuntimeError("Could not find project")

    # Generate unique keys for data transfer
    shared_uuid = uuid.uuid4()
    measured_depth_key = f"{shared_uuid}_measured_depth"
    tvd_msl_key = f"{shared_uuid}_tvd_msl" if validated_tvd_msl is not None else ""
    tvd_rkb_key = f"{shared_uuid}_tvd_rkb" if validated_tvd_rkb is not None else ""

    # Store measured depth
    project.set_key_values(measured_depth_key, float_measured_depth, dtype="float64")

    # Store optional TVD data
    if validated_tvd_msl is not None:
        project.set_key_values(tvd_msl_key, validated_tvd_msl, dtype="float64")
    if validated_tvd_rkb is not None:
        project.set_key_values(tvd_rkb_key, validated_tvd_rkb, dtype="float64")

    # Store all channels and build channel mappings
    temp_keys = [measured_depth_key]
    if validated_tvd_msl is not None:
        temp_keys.append(tvd_msl_key)
    if validated_tvd_rkb is not None:
        temp_keys.append(tvd_rkb_key)
    channel_mappings = []

    try:
        for channel_name, values in validated_channels.items():
            channel_key = f"{shared_uuid}_channel_{channel_name}"
            project.set_key_values(channel_key, values, dtype="float64")
            temp_keys.append(channel_key)
            channel_mappings.append(f"{channel_name}:{channel_key}")

        # Create comma-separated string for channel mappings
        channel_keys_csv = ",".join(channel_mappings)

        # Call the internal GRPC method
        well_log = self.add_well_log_internal(
            name=name,
            measured_depth_key=measured_depth_key,
            channel_keys_csv=channel_keys_csv,
            tvd_msl_key=tvd_msl_key,
            tvd_rkb_key=tvd_rkb_key,
        )
        return well_log
    except Exception:
        # Clean up all temporary keys on failure, then re-raise the
        # original exception so callers see the typed RipsError (with
        # gRPC code/details) instead of a generic RuntimeError.
        for temp_key in temp_keys:
            try:
                project.remove_key_values(temp_key)
            except Exception:
                pass  # Ignore cleanup errors
        raise


@add_method(WellPath)
def completion_data(
    self: WellPath, case_id: int
) -> SimulatorTables_pb2.SimulatorTableData:
    """Get well completion data

    Returns a :ref:`simulatortabledata` object containing completion information
    for this well path.

    **SimulatorTableRequest description**::

       Parameter   | Description                                                   | Type
       ----------- | ------------------------------------------------------------- | -----
       well_name   | Well name as string                                           | string
       case_id     | ID of the case to use when extracting completion data         | int

    """
    sim_tab_req = SimulatorTables_pb2.SimulatorTableRequest(
        wellpath_name=self.name, case_id=case_id
    )
    return self.__well_path_stub.GetCompletionData(sim_tab_req)
