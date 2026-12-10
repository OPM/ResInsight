#######################################################
#
# Runs a well target mapping on a reservoir grid
# ensemble where the realizations have varying geometry.
#
# The mapping is computed for every realization. The
# results are resampled onto a regular statistics grid
# covering all realizations, and P10/P50/P90/MEAN/MIN/MAX
# statistics are computed per cell together with the
# probability of a cell being part of a well target.
#
# The mapping only grows targets inside the middle
# formation of the ensemble, more than 200 m from the
# faults. Finally, a well path ensemble
# is created through the three most promising positions.
# For each realization, the well is moved vertically into
# the middle formation, and perforated in that formation.
#
# Assumes a reservoir grid ensemble with SOIL, PRESSURE,
# PERMX and formation names is already loaded in the
# running ResInsight instance.
#
#######################################################

import math
import sys

import rips


def fail(message: str) -> None:
    # Flush stdout first so the error is printed after the previous output
    sys.stdout.flush()
    print(f"Error: {message}", file=sys.stderr)
    sys.exit(1)


resinsight = rips.Instance.find()

ensembles = resinsight.project.descendants(rips.ReservoirGridEnsemble)
assert ensembles, "No reservoir grid ensemble loaded in ResInsight."
ensemble = ensembles[0]
print(f"Using ensemble: {ensemble.name}")

# Select the middle formation of the formation list used by formation filters.
# Each realization resolves the formation name against its own formations.
formation_names = ensemble.formation_names()
if not formation_names:
    fail(f"No formations found for ensemble '{ensemble.name}'.")
middle_formation = formation_names[len(formation_names) // 2]
print(f"Using formation: {middle_formation}")

formation_filter = ensemble.data_filter_collection().add_formation_filter(
    formation_names=[middle_formation]
)
formation_filter.name = f"Formation {middle_formation}"
formation_filter.update()

# The targets grow in the formation, away from the faults. Each realization
# computes the distance to its own faults.
MIN_FAULT_DISTANCE = 200.0
grow_filter = ensemble.data_filter_collection().add_combined_filter(
    name=f"Formation {middle_formation}, FAULTDIST > {MIN_FAULT_DISTANCE:g}",
    combine_mode=rips.CombineMode.AND,
)
grow_filter.add_formation_filter(formation_names=[middle_formation])
fault_distance = grow_filter.add_property_filter(
    result_variable="FAULTDIST", result_type="STATIC_NATIVE"
)
fault_distance.lower_bound = MIN_FAULT_DISTANCE
# The default upper bound is the maximum of the main case. Use a larger value, as
# the maximum fault distance varies between the realizations.
fault_distance.upper_bound = 1.0e10
fault_distance.update()

# The realizations have different grids, so the results are resampled onto a
# regular statistics grid. The cell counts set the resolution of this grid, and
# the bounding box of the realizations is expanded by the given percentages.
# The mapping is created with the same defaults as the user interface, using the
# last time step. The targets can only grow inside the grow filter, and the start
# cells are searched for in the grow filter when no start filter is set.
mapping = ensemble.add_well_target_mapping(name="Ensemble Well Targets")
mapping.volume_type = rips.VolumeType.OIL
mapping.max_num_targets = 3
mapping.cell_count_i = 50
mapping.cell_count_j = 50
mapping.cell_count_k = 10
mapping.expand_bounding_box_xy_percent = 5.0
mapping.expand_bounding_box_z_percent = 10.0
mapping.grow_data_filter = grow_filter
mapping.update()
mapping.compute()

# Per cluster statistics are only available for single cases
assert len(mapping.cluster_statistics()) == 0

statistics_case = mapping.ensemble_statistics_case()
assert statistics_case is not None, "No ensemble statistics case was created."

print(f"Statistics case: {statistics_case.name}")
result_names = ["PROBABILITY", "OCCURRENCE"] + [
    f"TOTAL_PORV_SOIL_{suffix}"
    for suffix in ["P10", "P50", "P90", "MEAN", "MIN", "MAX"]
]
for result_name in result_names:
    # The ensemble statistics are static results stored on time step 0
    values = statistics_case.active_cell_property(
        rips.PropertyType.GENERATED, result_name, 0
    )
    defined = [v for v in values if math.isfinite(v) and v > 0.0]
    if defined:
        print(
            f"  {result_name:24s}: {len(defined):6d} cells, "
            f"sum={sum(defined):.4g}, max={max(defined):.4g}"
        )
    else:
        print(f"  {result_name:24s}: no cells")

# Rank the cells by the P10 oil volume of the target, and use the probability
# of being part of a well target to break ties
probability = statistics_case.active_cell_property(
    rips.PropertyType.GENERATED, "PROBABILITY", 0
)
p10_volume = statistics_case.active_cell_property(
    rips.PropertyType.GENERATED, "TOTAL_PORV_SOIL_P10", 0
)
cells = statistics_case.cell_info_for_active_cells()
centers = statistics_case.active_cell_centers()  # x, y and positive depth

candidates = [
    (p, v if math.isfinite(v) else 0.0, cell, center)
    for p, v, cell, center in zip(probability, p10_volume, cells, centers)
    if math.isfinite(p) and p > 0.0
]
candidates.sort(key=lambda c: (c[1], c[0]), reverse=True)
assert candidates, "No well targets found in the ensemble."

# Pick the three most promising positions. Neighbouring cells usually belong to
# the same target, so each position must be at least MIN_WELL_SPACING away
# (horizontally) from the positions already selected.
NUM_POSITIONS = 3
MIN_WELL_SPACING = 500.0
selected = []
for candidate in candidates:
    center = candidate[3]
    if all(
        math.hypot(center.x - other[3].x, center.y - other[3].y) >= MIN_WELL_SPACING
        for other in selected
    ):
        selected.append(candidate)
        if len(selected) == NUM_POSITIONS:
            break

if len(selected) < 2:
    fail(f"Found no two positions at least {MIN_WELL_SPACING} m apart.")
if len(selected) < NUM_POSITIONS:
    print(f"Found only {len(selected)} positions at least {MIN_WELL_SPACING} m apart.")

# Order the positions from heel to toe along the line between the two positions
# furthest apart, so the well does not zig-zag
heel, toe = max(
    ((a, b) for i, a in enumerate(selected) for b in selected[i + 1 :]),
    key=lambda pair: math.hypot(
        pair[0][3].x - pair[1][3].x, pair[0][3].y - pair[1][3].y
    ),
)
direction_x = toe[3].x - heel[3].x
direction_y = toe[3].y - heel[3].y
selected.sort(
    key=lambda c: (
        (c[3].x - heel[3].x) * direction_x + (c[3].y - heel[3].y) * direction_y
    )
)

for p, volume, cell, center in selected:
    ijk = cell.local_ijk
    print(
        f"Position in cell [{ijk.i + 1}, {ijk.j + 1}, {ijk.k + 1}] at "
        f"({center.x:.1f}, {center.y:.1f}, {center.z:.1f}): "
        f"probability={p:.2f}, P10 PORV*SOIL={volume:.4g}"
    )

# Create a well path ensemble placed at the middle of the formation in each
# realization, and perforated in the formation
well_path = resinsight.project.well_path_collection().add_new_object(
    rips.WellPathEnsemble
)
well_path.name = "Ensemble Well Path"
well_path.grid_ensemble = ensemble
well_path.cell_filter = formation_filter
well_path.perforation_filter = formation_filter
well_path.fraction = 0.5  # 0 is the bottom of the formation, 1 is the top
well_path.update()

# The targets use the cell center depths, and are moved vertically into the
# formation for each realization. The well starts at the target generated at sea
# level, which is placed so the well builds from vertical to the direction at the
# heel. This target is outside the grid, so it is the same in all realizations.
heel_center = selected[0][3]

geometry = well_path.well_path_geometry()
geometry.reference_point = [heel_center.x, heel_center.y, heel_center.z]
geometry.update()

# Coordinates are x, y and positive depth
for _, _, _, center in selected:
    geometry.append_well_target([center.x, center.y, center.z], absolute=True)
geometry.update()

well_path.compute()
print(f"Added '{well_path.name}' through {len(selected)} positions")

for case in ensemble.descendants(rips.EclipseCase):
    trajectory = well_path.trajectory_properties(resampling_interval=100.0, case=case)
    depths = trajectory["coordinate_z"]
    print(f"  {case.name}: depth range {min(depths):.1f} - {max(depths):.1f}")
