#######################################################
#
# Geo-guided well path on a reservoir grid ensemble.
#
# A well path ensemble is a modeled well path where the
# well targets are the default targets. For each
# realization, the targets inside the grid are moved
# vertically into the zone defined by a cell filter.
# A perforation interval using the perforation filter
# covers the whole well.
#
# Assumes a reservoir grid ensemble is already loaded
# in the running ResInsight instance.
#
#######################################################

import rips

resinsight = rips.Instance.find()

ensembles = resinsight.project.descendants(rips.ReservoirGridEnsemble)
if not ensembles:
    raise RuntimeError("No reservoir grid ensemble loaded in ResInsight.")
ensemble = ensembles[0]

# The zone is K layers 3 and 4. The filter is defined on the ensemble, and is
# evaluated on each realization.
zone = ensemble.data_filter_collection().add_combined_filter(name="Zone K3-4")
zone.add_range_filter(name="K3-4", start_k=3, cell_count_k=2)

well_path = resinsight.project.well_path_collection().add_new_object(
    rips.WellPathEnsemble
)
well_path.name = "Geo-Guided Well"
well_path.grid_ensemble = ensemble
well_path.cell_filter = zone
well_path.perforation_filter = zone
well_path.fraction = 0.5  # 0 is the bottom of the zone, 1 is the top
well_path.update()

# The default well targets. The depth is adjusted for each realization.
geometry = well_path.well_path_geometry()
for x, y in [(-6072.5, 15744.1), (-9725.9, 17654.3), (-13337.1, 19723.6)]:
    geometry.append_well_target([x, y, 6000.0], absolute=True)
geometry.update()

well_path.compute()

for case in ensemble.descendants(rips.EclipseCase):
    trajectory = well_path.trajectory_properties(resampling_interval=100.0, case=case)
    depths = trajectory["coordinate_z"]
    print(f"{case.name}: depth range {min(depths):.1f} - {max(depths):.1f}")
