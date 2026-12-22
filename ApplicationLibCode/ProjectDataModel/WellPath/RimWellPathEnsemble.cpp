/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026-     Equinor ASA
//
//  ResInsight is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//
//  ResInsight is distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.
//
//  See the GNU General Public License at <http://www.gnu.org/licenses/gpl.html>
//  for more details.
//
/////////////////////////////////////////////////////////////////////////////////

#include "RimWellPathEnsemble.h"

#include "RiaCompletionTypeCalculationScheduler.h"
#include "RiaLogging.h"

#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "Well/RigGeoGuidedWellPlacementTools.h"
#include "Well/RigWellPath.h"

#include "Rim3dView.h"
#include "RimCellFilter.h"
#include "RimDataFilterCollection.h"
#include "RimEclipseCase.h"
#include "RimMainPlotCollection.h"
#include "RimPerforationCollection.h"
#include "RimPerforationInterval.h"
#include "RimProject.h"
#include "RimReservoirGridEnsemble.h"
#include "RimSurface.h"
#include "RimSurfaceCollection.h"
#include "RimTools.h"
#include "RimWellLogPlotCollection.h"
#include "RimWellPathGeometryDef.h"

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"
#include "cafPdmUiDoubleSliderEditor.h"
#include "cafProgressInfo.h"

#include "cvfBoundingBox.h"

#include <algorithm>
#include <cmath>
#include <limits>

CAF_PDM_SOURCE_INIT( RimWellPathEnsemble, "WellPathEnsemble" );

namespace caf
{
template <>
void caf::AppEnum<RimWellPathEnsemble::PlacementType>::setUp()
{
    addItem( RimWellPathEnsemble::PlacementType::CELL_FILTER, "CELL_FILTER", "Cell Filter" );
    addItem( RimWellPathEnsemble::PlacementType::TWO_SURFACES, "TWO_SURFACES", "Two Surfaces" );
    addItem( RimWellPathEnsemble::PlacementType::SURFACE_AND_OFFSET, "SURFACE_AND_OFFSET", "Surface and Depth Offset" );
    setDefault( RimWellPathEnsemble::PlacementType::CELL_FILTER );
}
} // namespace caf

namespace
{
// Delay before all realizations are recomputed after a partial update, e.g. while a target is dragged in 3D
constexpr int partialUpdateRecomputeDelayMs = 500;

constexpr double maxDepthOffset = 1000.0;

//--------------------------------------------------------------------------------------------------
/// The name of the surface prefixed by its folders below the topmost collection, as the option lists all surfaces in a
/// flat list. E.g. the statistics surfaces of an ensemble are only named by the statistic.
//--------------------------------------------------------------------------------------------------
QString surfaceOptionText( const RimSurface* surface, const RimSurfaceCollection* topmost )
{
    QStringList parts{ surface->fullName() };
    auto        folder = surface->firstAncestorOfType<RimSurfaceCollection>();
    while ( folder && folder != topmost )
    {
        parts.prepend( folder->displayName() );
        folder = folder->firstAncestorOfType<RimSurfaceCollection>();
    }

    return parts.join( " / " );
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellPathEnsemble::RimWellPathEnsemble()
{
    CAF_PDM_InitScriptableObjectWithNameAndComment( "Well Path Ensemble",
                                                    ":/EditableWell.png",
                                                    "",
                                                    "",
                                                    "WellPathEnsemble",
                                                    "A modeled well path where the trajectory is geo-guided for each realization of a "
                                                    "reservoir grid ensemble. The well targets define the default trajectory. Only targets "
                                                    "located inside the bounding box of the grid, including depth, are moved into the "
                                                    "zone defined by the placement type. "
                                                    "Changes to the configuration or targets recompute the ensemble automatically." );

    CAF_PDM_InitScriptableFieldNoDefault( &m_gridEnsemble, "GridEnsemble", "Grid Ensemble" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_placementType,
                                          "PlacementType",
                                          "Placement",
                                          "",
                                          "Defines the zone the well targets are moved into: a cell filter, two surfaces, or one "
                                          "surface and a depth offset",
                                          "" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_cellFilter,
                                          "CellFilter",
                                          "Cell Filter",
                                          "",
                                          "The zone the well targets are moved into. Only targets inside the bounding box of the grid, "
                                          "including depth, are moved",
                                          "" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_topSurface,
                                          "TopSurface",
                                          "Top Surface",
                                          "",
                                          "Top of the zone for two surfaces placement, or the surface for surface and depth "
                                          "offset placement",
                                          "" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_bottomSurface,
                                          "BottomSurface",
                                          "Bottom Surface",
                                          "",
                                          "Bottom of the zone for two surfaces placement",
                                          "" );

    CAF_PDM_InitScriptableField( &m_depthOffset,
                                 "DepthOffset",
                                 100.0,
                                 "Depth Offset",
                                 "",
                                 "Depth offset from the surface to the other limit of the zone. A positive offset is below the "
                                 "surface",
                                 "" );
    m_depthOffset.uiCapability()->setUiEditorTypeName( caf::PdmUiDoubleSliderEditor::uiEditorTypeName() );
    m_depthOffset.uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::MINIMUM, -maxDepthOffset );
    m_depthOffset.uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::MAXIMUM, maxDepthOffset );
    m_depthOffset.uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::DELAY_SLIDER_UPDATE_UNTIL_RELEASE, true );

    CAF_PDM_InitScriptableField( &m_fraction, "Fraction", 0.5, "Fraction", "", "0 is the bottom of the zone, 1 is the top", "" );
    m_fraction.uiCapability()->setUiEditorTypeName( caf::PdmUiDoubleSliderEditor::uiEditorTypeName() );
    m_fraction.uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::MINIMUM, 0.0 );
    m_fraction.uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::MAXIMUM, 1.0 );
    // Every change recomputes all realizations, so only update the field when the slider is released
    m_fraction.uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::DELAY_SLIDER_UPDATE_UNTIL_RELEASE, true );

    CAF_PDM_InitScriptableField( &m_timeStep, "TimeStep", 0, "Time Step", "", "Time step used to evaluate a dynamic cell filter", "" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_perforationFilter,
                                          "PerforationFilter",
                                          "Perforation Filter",
                                          "",
                                          "Cell filter of the perforation interval covering the well",
                                          "" );

    CAF_PDM_InitFieldNoDefault( &m_perforationInterval, "PerforationInterval", "Perforation Interval" );
    m_perforationInterval.uiCapability()->setUiHidden( true );

    CAF_PDM_InitScriptableField( &m_isComputed, "IsComputed", false, "Computed" );
    m_isComputed.uiCapability()->setUiHidden( true );
    m_isComputed.capability<caf::PdmAbstractFieldScriptingCapability>()->setIOWriteable( false );

    m_recomputeTimer.setSingleShot( true );
    QObject::connect( &m_recomputeTimer,
                      &QTimer::timeout,
                      &m_recomputeTimer,
                      [this]()
                      {
                          if ( !validateInput() )
                          {
                              // Incomplete configuration (e.g. while adding targets): show the default geometry.
                              updateWellPathVisualization();
                              scheduleUpdateOfDependentVisualization();
                              updateConnectedEditors();
                              return;
                          }

                          if ( auto result = compute(); !result ) RiaLogging::warning( result.error().toStdString() );
                      } );

    m_perforationIntervalExtendedTimer.setSingleShot( true );
    QObject::connect( &m_perforationIntervalExtendedTimer,
                      &QTimer::timeout,
                      &m_perforationIntervalExtendedTimer,
                      [this]() { onPerforationIntervalExtended(); } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellPathEnsemble::~RimWellPathEnsemble()
{
    clearRealizationGeometries();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::setGridEnsemble( RimReservoirGridEnsemble* gridEnsemble )
{
    m_gridEnsemble = gridEnsemble;
    scheduleRecompute();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimReservoirGridEnsemble* RimWellPathEnsemble::gridEnsemble() const
{
    return m_gridEnsemble();
}

//--------------------------------------------------------------------------------------------------
/// Use the first grid ensemble of the project if none is set, and the first data filter of the ensemble
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::setDefaults()
{
    if ( !m_gridEnsemble() )
    {
        if ( auto project = RimProject::current() )
        {
            auto ensembles = project->descendantsOfType<RimReservoirGridEnsemble>();
            if ( !ensembles.empty() ) m_gridEnsemble = ensembles.front();
        }
    }

    if ( !m_cellFilter() )
    {
        if ( auto collection = dataFilterCollection(); collection && !collection->filters().empty() )
        {
            m_cellFilter = collection->filters().front();
        }
    }

    connectPlacementSignals();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> RimWellPathEnsemble::compute()
{
    if ( auto valid = validateInput(); !valid ) return valid;

    m_recomputeTimer.stop();
    m_perforationIntervalExtendedTimer.stop();
    connectPlacementSignals();

    m_gridEnsemble()->ensureAllCasesAreOpen();
    if ( auto loaded = loadSurfaces(); !loaded )
    {
        // Without the placement surfaces the realizations can not be placed. Drop any previous result and show
        // the default geometry, as for a computation where no realization succeeds.
        clearRealizationGeometries();
        m_isComputed = false;
        updateVisualizationAfterCompute();

        return loaded;
    }

    // Loading a surface without data reports a geometry change, which is included in this computation
    m_recomputeTimer.stop();

    // The realizations of an ensemble are opened lazily, so the unit system may be unknown when the well is created
    for ( auto eclipseCase : m_gridEnsemble()->cases() )
    {
        if ( eclipseCase && eclipseCase->eclipseCaseData() )
        {
            const auto caseUnitSystem = eclipseCase->eclipseCaseData()->unitsType();
            if ( unitSystem() != caseUnitSystem ) setUnitSystem( caseUnitSystem );
            break;
        }
    }

    clearRealizationGeometries();

    QStringList errors;
    const auto  cases        = m_gridEnsemble()->cases();
    size_t      successCount = 0;
    {
        caf::ProgressInfo progress( cases.size(), "Computing well path ensemble" );
        for ( auto eclipseCase : cases )
        {
            progress.incrementProgress();
            if ( !eclipseCase ) continue;

            auto geometry = computeGeometryForRealization( eclipseCase );
            if ( geometry )
            {
                storeRealizationGeometry( eclipseCase, geometry.value() );
                successCount++;
            }
            else
            {
                storeRealizationGeometry( eclipseCase, nullptr, geometry.error() );
                errors.push_back( QString( "%1: %2" ).arg( eclipseCase->caseUserDescription(), geometry.error() ) );
            }
        }
    }

    m_isComputed = successCount > 0;
    if ( !m_isComputed() ) clearRealizationGeometries();

    updateVisualizationAfterCompute();

    if ( successCount == 0 && errors.isEmpty() )
    {
        return std::unexpected( QString( "Well path ensemble %1: The grid ensemble has no realizations" ).arg( name() ) );
    }

    if ( !errors.isEmpty() )
    {
        const QString message = QString( "Well path ensemble %1 failed for %2 of %3 realizations:\n%4" )
                                    .arg( name() )
                                    .arg( errors.size() )
                                    .arg( cases.size() )
                                    .arg( errors.join( "\n" ) );

        // The default trajectory is used for the failed realizations, so the ensemble is still usable
        if ( successCount > 0 )
        {
            RiaLogging::warning( message.toStdString() );
            return {};
        }

        return std::unexpected( message );
    }

    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathEnsemble::isComputed() const
{
    return m_isComputed();
}

//--------------------------------------------------------------------------------------------------
/// Show the result of a computation, or the default geometry when there is no result
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::updateVisualizationAfterCompute()
{
    // Creates the default geometry, which is used by the perforation interval
    updateWellPathVisualization();
    updatePerforationInterval();
    scheduleUpdateOfDependentVisualization();
    updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
/// The geometry of the realization, computed on demand. The default geometry is used for cases that are not
/// realizations of the ensemble, before compute() and when the computation fails for the realization.
//--------------------------------------------------------------------------------------------------
const RigWellPath* RimWellPathEnsemble::realizationGeometry( const RimEclipseCase* eclipseCase ) const
{
    if ( !m_isComputed() || !isRealization( eclipseCase ) ) return wellPathGeometry();

    if ( auto it = m_realizationGeometries.find( eclipseCase ); it != m_realizationGeometries.end() )
    {
        const auto& entry = it->second;
        if ( entry.isValidFor( eclipseCase ) )
        {
            return entry.geometry.notNull() ? entry.geometry.p() : wellPathGeometry();
        }

        // The case was deleted and the address reused, or the grid was reloaded
        if ( entry.geometry.notNull() )
        {
            if ( auto mainPlotCollection = RimMainPlotCollection::current() )
            {
                if ( auto plotCollection = mainPlotCollection->wellLogPlotCollection() )
                {
                    plotCollection->removeExtractors( entry.geometry.p() );
                }
            }
        }
        m_realizationGeometries.erase( it );
    }

    // Do not trigger loading of the realization, the default geometry is used until it is loaded
    if ( !eclipseCase->eclipseCaseData() || !eclipseCase->eclipseCaseData()->mainGrid() ) return wellPathGeometry();

    auto geometry = computeGeometryForRealization( eclipseCase );
    if ( !geometry )
    {
        RiaLogging::warning( QString( "Well path ensemble %1, %2: %3. Using the default trajectory." )
                                 .arg( name(), eclipseCase->caseUserDescription(), geometry.error() )
                                 .toStdString() );
        storeRealizationGeometry( eclipseCase, nullptr, geometry.error() );
        return wellPathGeometry();
    }

    storeRealizationGeometry( eclipseCase, geometry.value() );

    // The geometry of a realization added or reloaded after compute() can extend beyond the perforation interval. The
    // completion export and the visualization get the geometry before reading the interval, so they use the
    // extended interval.
    includeInPerforationInterval( *geometry.value() );

    return geometry.value().p();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<QString> RimWellPathEnsemble::defaultGeometryReason( const RimEclipseCase* eclipseCase ) const
{
    if ( !isRealization( eclipseCase ) ) return std::nullopt;

    if ( !m_isComputed() ) return QString( "The well path ensemble is not computed" );

    // Compute the geometry on demand if needed
    if ( realizationGeometry( eclipseCase ) != wellPathGeometry() ) return std::nullopt;

    if ( auto it = m_realizationGeometries.find( eclipseCase ); it != m_realizationGeometries.end() && it->second.isValidFor( eclipseCase ) )
    {
        if ( it->second.geometry.notNull() ) return std::nullopt;
        return it->second.error.isEmpty() ? QString( "The computation failed" ) : it->second.error;
    }

    return QString( "The grid of the realization is not loaded" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathEnsemble::RealizationGeometry::isValidFor( const RimEclipseCase* eclipseCase ) const
{
    if ( !eclipseCase || this->eclipseCase.p() != eclipseCase ) return false;

    const RigEclipseCaseData* data = eclipseCase->eclipseCaseData();
    if ( !data || data != caseData ) return false;

    const RigMainGrid* grid = data->mainGrid();
    if ( !grid || grid != mainGrid || grid->totalCellCount() != gridCellCount ) return false;

    const cvf::BoundingBox bb = grid->boundingBox();
    if ( !bb.isValid() ) return gridMin.isUndefined() && gridMax.isUndefined();
    return bb.min() == gridMin && bb.max() == gridMax;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::storeRealizationGeometry( const RimEclipseCase* eclipseCase, cvf::ref<RigWellPath> geometry, const QString& error ) const
{
    RealizationGeometry entry;
    entry.eclipseCase = const_cast<RimEclipseCase*>( eclipseCase );
    entry.caseData    = eclipseCase->eclipseCaseData();
    if ( entry.caseData && entry.caseData->mainGrid() )
    {
        const RigMainGrid* grid = entry.caseData->mainGrid();
        entry.mainGrid          = grid;
        entry.gridCellCount     = grid->totalCellCount();
        const auto bb           = grid->boundingBox();
        entry.gridMin           = bb.isValid() ? bb.min() : cvf::Vec3d::UNDEFINED;
        entry.gridMax           = bb.isValid() ? bb.max() : cvf::Vec3d::UNDEFINED;
    }
    entry.geometry                       = geometry;
    entry.error                          = error;
    m_realizationGeometries[eclipseCase] = entry;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::initAfterRead()
{
    RimModeledWellPath::initAfterRead();
    connectPlacementSignals();
}

//--------------------------------------------------------------------------------------------------
/// Editing a placement surface or cell filter requires recomputing the realization geometries. The data filter
/// collection of the grid ensemble reports deleted and combined filters, which change the cell filter reference
/// without a field change notification. The surface collection reports deleted surfaces in the same way.
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::connectPlacementSignals()
{
    // Reassigning a PDM pointer can disconnect its owner even when the value is unchanged.
    // Keep the surface subscriptions on a separate observer.
    for ( auto signal : m_surfaceObserver.observedSignals() )
        signal->disconnect( &m_surfaceObserver );

    if ( !usesCellFilter() )
    {
        // A time-dependent surface is rejected by validateInput(). It changes geometry on every view update, so observing
        // it would recompute the ensemble and redraw the views in a loop.
        auto recompute = [this]( const caf::SignalEmitter* ) { scheduleRecompute(); };
        auto observe   = [&]( RimSurface* surface )
        {
            if ( surface && !surface->isTimeDependent() ) surface->geometryChanged.connect( &m_surfaceObserver, recompute );
        };
        observe( m_topSurface() );
        if ( m_placementType() == PlacementType::TWO_SURFACES && m_bottomSurface() != m_topSurface() ) observe( m_bottomSurface() );

        if ( auto collection = RimTools::surfaceCollection() )
            collection->surfacesDeleted.connect( &m_surfaceObserver, [this]( const caf::SignalEmitter* ) { onSurfacesDeleted(); } );
    }

    if ( m_connectedCellFilter.p() != m_cellFilter() )
    {
        if ( m_connectedCellFilter ) m_connectedCellFilter->filterChanged.disconnect( this );
        m_connectedCellFilter = m_cellFilter();
        if ( m_connectedCellFilter ) m_connectedCellFilter->filterChanged.connect( this, &RimWellPathEnsemble::onCellFilterChanged );
    }

    if ( auto collection = dataFilterCollection(); m_connectedFilterCollection.p() != collection )
    {
        if ( m_connectedFilterCollection ) m_connectedFilterCollection->filtersChanged.disconnect( this );
        m_connectedFilterCollection = collection;
        if ( m_connectedFilterCollection )
            m_connectedFilterCollection->filtersChanged.connect( this, &RimWellPathEnsemble::onDataFiltersChanged );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::onCellFilterChanged( const caf::SignalEmitter* emitter )
{
    if ( !usesCellFilter() ) return;

    scheduleRecompute();
}

//--------------------------------------------------------------------------------------------------
/// Recompute when the cell filter was deleted or replaced by a combined filter. A filter deleted from the UI is
/// already cleared from the reference, while a filter deleted through gRPC is removed from the collection before
/// it is deleted.
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::onDataFiltersChanged( const caf::SignalEmitter* emitter )
{
    if ( !usesCellFilter() ) return;

    const bool replaced = m_cellFilter() != m_connectedCellFilter.p();
    const bool removed  = m_cellFilter() ? !isFilterInEnsemble( m_cellFilter() ) : m_isComputed();
    if ( !replaced && !removed ) return;

    scheduleRecompute();
}

//--------------------------------------------------------------------------------------------------
/// Recompute when a placement surface was deleted. A surface deleted from the UI is already cleared from the
/// reference, while a surface deleted through gRPC is removed from its collection before it is deleted.
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::onSurfacesDeleted()
{
    if ( usesCellFilter() ) return;

    const auto surfaces = placementSurfaces();
    const bool removed =
        std::ranges::any_of( surfaces, [this]( RimSurface* surface ) { return surface ? !isSurfaceInProject( surface ) : m_isComputed(); } );
    if ( !removed ) return;

    scheduleRecompute();
}

//--------------------------------------------------------------------------------------------------
/// The targets are the default trajectory, so the realization geometries must be computed again.
///
/// A partial update is sent for every movement while a target is dragged in 3D. Opening and computing all
/// realizations for each movement is too slow, so the cached geometries are only cleared and computed on demand for
/// the realizations that are shown. The full recompute is deferred until the edits pause, or done when the drag
/// finishes with a full update.
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::updateGeometry( bool fullUpdate )
{
    if ( fullUpdate || !m_isComputed() || !validateInput() )
    {
        scheduleRecompute();
    }
    else
    {
        clearRealizationGeometries();
        m_recomputeTimer.start( partialUpdateRecomputeDelayMs );
    }

    RimModeledWellPath::updateGeometry( fullUpdate );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == &m_perforationFilter )
    {
        // The perforation filter does not change the trajectories, so only the completions are updated
        if ( auto perforation = m_perforationInterval() )
        {
            perforation->setCellFilter( m_perforationFilter() );
            perforation->updateConnectedEditors();
            perforation->updateAllReferringTracks();
        }

        if ( auto project = RimProject::current() ) project->reloadCompletionTypeResultsInAllViews();
        return;
    }

    if ( changedField == &m_timeStep && !( usesCellFilter() && m_cellFilter() && m_cellFilter()->isDynamic() ) )
    {
        // A static cell filter does not depend on the time step, and the time step is hidden in the UI
        return;
    }

    // Fields that are not used by the current placement type do not change the trajectories
    const bool isUnusedField = ( changedField == &m_cellFilter && !usesCellFilter() ) ||
                               ( ( changedField == &m_topSurface ) && usesCellFilter() ) ||
                               ( changedField == &m_bottomSurface && m_placementType() != PlacementType::TWO_SURFACES ) ||
                               ( changedField == &m_depthOffset && m_placementType() != PlacementType::SURFACE_AND_OFFSET );
    if ( isUnusedField ) return;

    if ( changedField == &m_gridEnsemble || changedField == &m_placementType || changedField == &m_cellFilter || changedField == &m_topSurface ||
         changedField == &m_bottomSurface || changedField == &m_depthOffset || changedField == &m_fraction || changedField == &m_timeStep )
    {
        if ( changedField == &m_gridEnsemble )
        {
            if ( !isFilterInEnsemble( m_cellFilter() ) ) m_cellFilter = nullptr;
            if ( !isFilterInEnsemble( m_perforationFilter() ) ) m_perforationFilter = nullptr;
            if ( m_gridEnsemble() ) setDefaults();
        }

        if ( m_perforationInterval() ) m_perforationInterval()->setCellFilter( m_perforationFilter() );
        scheduleRecompute();
        return;
    }

    RimModeledWellPath::fieldChangedByUi( changedField, oldValue, newValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    RimModeledWellPath::defineUiOrdering( uiConfigName, uiOrdering );

    auto ensembleGroup = uiOrdering.addNewGroup( "Well Path Ensemble" );
    ensembleGroup->add( &m_gridEnsemble );
    auto placementGroup = ensembleGroup->addNewGroup( "Vertical Placement" );
    placementGroup->add( &m_placementType );
    switch ( m_placementType() )
    {
        case PlacementType::CELL_FILTER:
            placementGroup->add( &m_cellFilter );
            break;
        case PlacementType::TWO_SURFACES:
            m_topSurface.uiCapability()->setUiName( "Top Surface" );
            placementGroup->add( &m_topSurface );
            placementGroup->add( &m_bottomSurface );
            break;
        case PlacementType::SURFACE_AND_OFFSET:
            m_topSurface.uiCapability()->setUiName( "Surface" );
            placementGroup->add( &m_topSurface );
            placementGroup->add( &m_depthOffset );
            break;
    }
    placementGroup->add( &m_fraction );
    // The perforation filter is evaluated at the export date or the view time step, so only the cell filter uses this time step
    if ( usesCellFilter() && m_cellFilter() && m_cellFilter()->isDynamic() )
    {
        placementGroup->add( &m_timeStep );
    }
    ensembleGroup->add( &m_perforationFilter );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimWellPathEnsemble::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;

    if ( fieldNeedingOptions == &m_gridEnsemble )
    {
        options.push_back( caf::PdmOptionItemInfo( "None", nullptr ) );
        if ( auto project = RimProject::current() )
        {
            for ( auto ensemble : project->descendantsOfType<RimReservoirGridEnsemble>() )
            {
                options.push_back( caf::PdmOptionItemInfo( ensemble->name(), ensemble ) );
            }
        }
    }
    else if ( fieldNeedingOptions == &m_cellFilter || fieldNeedingOptions == &m_perforationFilter )
    {
        if ( fieldNeedingOptions == &m_perforationFilter )
        {
            options.push_back( caf::PdmOptionItemInfo( "None", nullptr ) );
        }
        if ( auto collection = dataFilterCollection() )
        {
            for ( auto filter : collection->filters() )
            {
                options.push_back( caf::PdmOptionItemInfo( filter->name(), filter ) );
            }
        }
    }
    else if ( fieldNeedingOptions == &m_topSurface || fieldNeedingOptions == &m_bottomSurface )
    {
        options.push_back( caf::PdmOptionItemInfo( "None", nullptr ) );
        if ( auto collection = RimTools::surfaceCollection() )
        {
            for ( auto surface : collection->descendantsOfType<RimSurface>() )
            {
                if ( surface->isTimeDependent() ) continue;

                options.push_back( caf::PdmOptionItemInfo( surfaceOptionText( surface, collection ), surface ) );
            }
        }
    }
    else if ( fieldNeedingOptions == &m_timeStep )
    {
        if ( m_gridEnsemble() && m_gridEnsemble()->mainCase() )
        {
            RimTools::timeStepsForCase( m_gridEnsemble()->mainCase(), &options );
        }
    }
    else
    {
        return RimModeledWellPath::calculateValueOptions( fieldNeedingOptions );
    }

    return options;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> RimWellPathEnsemble::validateInput() const
{
    if ( !m_gridEnsemble() ) return std::unexpected( "No grid ensemble selected" );
    switch ( m_placementType() )
    {
        case PlacementType::CELL_FILTER:
            if ( !m_cellFilter() ) return std::unexpected( "No cell filter selected" );
            if ( !isFilterInEnsemble( m_cellFilter() ) )
                return std::unexpected( "The cell filter must be a data filter of the grid ensemble" );
            if ( m_cellFilter()->isDynamic() && m_timeStep() < 0 ) return std::unexpected( "The time step must be zero or positive" );
            break;
        case PlacementType::TWO_SURFACES:
            if ( !m_topSurface() ) return std::unexpected( "No top surface selected" );
            if ( !m_bottomSurface() ) return std::unexpected( "No bottom surface selected" );
            if ( m_topSurface() == m_bottomSurface() ) return std::unexpected( "The top and bottom surfaces must be different" );
            break;
        case PlacementType::SURFACE_AND_OFFSET:
            if ( !m_topSurface() ) return std::unexpected( "No surface selected" );
            if ( m_depthOffset() == 0.0 ) return std::unexpected( "The depth offset must be different from zero" );
            if ( !std::isfinite( m_depthOffset() ) || std::abs( m_depthOffset() ) > maxDepthOffset )
                return std::unexpected(
                    QString( "The depth offset must be in the range [%1, %2]" ).arg( -maxDepthOffset ).arg( maxDepthOffset ) );
            break;
    }
    for ( auto surface : placementSurfaces() )
    {
        if ( surface && surface->isTimeDependent() )
            return std::unexpected( QString( "The time-dependent surface %1 cannot be used for placement" ).arg( surface->fullName() ) );
    }
    if ( m_perforationFilter() && !isFilterInEnsemble( m_perforationFilter() ) )
        return std::unexpected( "The perforation filter must be a data filter of the grid ensemble" );
    if ( std::isnan( m_fraction() ) || m_fraction() < 0.0 || m_fraction() > 1.0 )
        return std::unexpected( "The fraction must be in the range [0, 1]" );
    if ( geometryDefinition()->activeWellTargets( false ).size() < 2 )
        return std::unexpected( "The well path needs at least two well targets" );

    return {};
}

//--------------------------------------------------------------------------------------------------
/// Move the targets inside the grid of the realization vertically into the zone defined by the placement type
//--------------------------------------------------------------------------------------------------
std::expected<cvf::ref<RigWellPath>, QString> RimWellPathEnsemble::computeGeometryForRealization( const RimEclipseCase* eclipseCase ) const
{
    const RigEclipseCaseData* caseData = eclipseCase->eclipseCaseData();
    if ( !caseData || !caseData->mainGrid() ) return std::unexpected( "Grid is not loaded" );

    auto adjustedZ = createZAdjuster( eclipseCase );
    if ( !adjustedZ ) return std::unexpected( adjustedZ.error() );

    const auto             anchor  = geometryDefinition()->anchorPointXyz();
    const cvf::BoundingBox gridBox = caseData->mainGrid()->boundingBox();

    size_t      adjustedCount = 0;
    QStringList skippedTargets;

    // A target where the vertical line does not hit the zone, e.g. where the zone is eroded in this realization or the
    // grid does not fill its bounding box, is not moved. The other targets are still moved into the zone.
    auto moveIntoZone = [&]( const cvf::Vec3d& relativePoint ) -> cvf::Vec3d
    {
        cvf::Vec3d point = relativePoint + anchor;
        if ( !gridBox.contains( point ) ) return relativePoint;

        auto z = adjustedZ.value()( point );
        if ( !z )
        {
            skippedTargets.push_back( z.error() );
            return relativePoint;
        }

        point.z() = z.value();
        adjustedCount++;
        return point - anchor;
    };

    auto geometry = geometryDefinition()->createTransformedWellPathGeometry( moveIntoZone );

    if ( adjustedCount == 0 )
    {
        if ( !skippedTargets.isEmpty() ) return std::unexpected( skippedTargets.join( ". " ) );

        return std::unexpected(
            "No well targets are located inside the bounding box of the grid. Place the default targets at reservoir depth" );
    }

    if ( !skippedTargets.isEmpty() )
    {
        RiaLogging::warning( QString( "Well path ensemble %1, %2: %3 well target(s) are not moved. %4" )
                                 .arg( name(), eclipseCase->caseUserDescription() )
                                 .arg( skippedTargets.size() )
                                 .arg( skippedTargets.join( ". " ) )
                                 .toStdString() );
    }

    if ( geometry.isNull() || geometry->measuredDepths().size() < 2 ) return std::unexpected( "Could not create the well path geometry" );

    return geometry;
}

//--------------------------------------------------------------------------------------------------
/// The function placing a point at the fraction of the zone for the realization, given by the placement type
//--------------------------------------------------------------------------------------------------
std::expected<RimWellPathEnsemble::ZAdjuster, QString> RimWellPathEnsemble::createZAdjuster( const RimEclipseCase* eclipseCase ) const
{
    // The surfaces are not loaded when the ensemble is computed on demand after the project is opened. Only the first
    // load is done here, as it does not report a geometry change. A load after a failed load reports a geometry change,
    // which would recompute the ensemble while a realization geometry is requested, so it is only done by compute().
    for ( auto surface : placementSurfaces() )
    {
        if ( surface && !surface->isDataLoaded() ) surface->loadDataIfRequired();
    }

    const double fraction = m_fraction();

    switch ( m_placementType() )
    {
        case PlacementType::CELL_FILTER:
        {
            if ( !m_cellFilter() ) return std::unexpected( "No cell filter selected" );

            // A static filter does not depend on the time step, and the time step is hidden in the UI
            size_t timeStep = 0;
            if ( m_cellFilter()->isDynamic() )
            {
                const size_t timeStepCount = static_cast<size_t>( std::max( eclipseCase->timeStepStrings().size(), qsizetype( 1 ) ) );
                if ( m_timeStep() < 0 || static_cast<size_t>( m_timeStep() ) >= timeStepCount )
                    return std::unexpected( QString( "Time step %1 is out of range" ).arg( m_timeStep() ) );
                timeStep = static_cast<size_t>( m_timeStep() );
            }

            // Evaluating the filter can load results into the case, which is not part of the observable state of the case
            auto visibility = m_cellFilter()->computeReservoirCellVisibility( const_cast<RimEclipseCase*>( eclipseCase ), timeStep );
            if ( visibility.isNull() ) return std::unexpected( "Could not evaluate the cell filter" );

            const RigEclipseCaseData* caseData = eclipseCase->eclipseCaseData();

            auto adjustZInFilterCells = [caseData, visibility, fraction]( const cvf::Vec3d& point )
            { return RigGeoGuidedWellPlacementTools::computeAdjustedZ( caseData, *visibility, point, fraction ); };
            return adjustZInFilterCells;
        }
        case PlacementType::TWO_SURFACES:
        {
            RigSurface* top    = m_topSurface() ? m_topSurface()->surfaceData() : nullptr;
            RigSurface* bottom = m_bottomSurface() ? m_bottomSurface()->surfaceData() : nullptr;
            if ( !RimSurface::hasGeometry( top ) ) return std::unexpected( "The top surface has no data" );
            if ( !RimSurface::hasGeometry( bottom ) ) return std::unexpected( "The bottom surface has no data" );

            auto adjustZBetweenSurfaces = [top, bottom, fraction]( const cvf::Vec3d& point )
            { return RigGeoGuidedWellPlacementTools::computeAdjustedZBetweenSurfaces( top, bottom, point, fraction ); };
            return adjustZBetweenSurfaces;
        }
        case PlacementType::SURFACE_AND_OFFSET:
        {
            RigSurface* surface = m_topSurface() ? m_topSurface()->surfaceData() : nullptr;
            if ( !RimSurface::hasGeometry( surface ) ) return std::unexpected( "The surface has no data" );

            const double depthOffset = m_depthOffset();

            auto adjustZFromSurface = [surface, depthOffset, fraction]( const cvf::Vec3d& point )
            { return RigGeoGuidedWellPlacementTools::computeAdjustedZFromSurface( surface, depthOffset, point, fraction ); };
            return adjustZFromSurface;
        }
    }

    return std::unexpected( "Unknown placement type" );
}

//--------------------------------------------------------------------------------------------------
/// The surfaces are shared by all realizations, and are loaded once before the realizations are computed
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> RimWellPathEnsemble::loadSurfaces() const
{
    for ( auto surface : placementSurfaces() )
    {
        if ( !surface ) continue;

        // Also loads a surface again where a previous load failed or gave empty data
        surface->loadDataIfNoGeometry();
        if ( !surface->hasGeometry() )
        {
            return std::unexpected(
                QString( "Well path ensemble %1: Could not load the data of surface %2" ).arg( name(), surface->fullName() ) );
        }
    }

    return {};
}

//--------------------------------------------------------------------------------------------------
/// The surfaces used by the placement type, including unselected surfaces as nullptr
//--------------------------------------------------------------------------------------------------
std::vector<RimSurface*> RimWellPathEnsemble::placementSurfaces() const
{
    switch ( m_placementType() )
    {
        case PlacementType::TWO_SURFACES:
            return { m_topSurface(), m_bottomSurface() };
        case PlacementType::SURFACE_AND_OFFSET:
            return { m_topSurface() };
        case PlacementType::CELL_FILTER:
            break;
    }

    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathEnsemble::usesCellFilter() const
{
    return m_placementType() == PlacementType::CELL_FILTER;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathEnsemble::isRealization( const RimEclipseCase* eclipseCase ) const
{
    if ( !eclipseCase || !m_gridEnsemble() ) return false;

    const auto cases = m_gridEnsemble()->cases();
    return std::find( cases.begin(), cases.end(), eclipseCase ) != cases.end();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathEnsemble::isFilterInEnsemble( RimCellFilter* filter ) const
{
    auto collection = dataFilterCollection();
    if ( !filter || !collection ) return false;

    auto filters = collection->filters();
    return std::find( filters.begin(), filters.end(), filter ) != filters.end();
}

//--------------------------------------------------------------------------------------------------
/// A surface removed from its folder has no parent, and a surface in a removed folder does not reach the topmost
/// collection of the project
//--------------------------------------------------------------------------------------------------
bool RimWellPathEnsemble::isSurfaceInProject( RimSurface* surface ) const
{
    auto topmost = RimTools::surfaceCollection();
    if ( !surface || !topmost ) return false;

    auto folder = surface->firstAncestorOfType<RimSurfaceCollection>();
    while ( folder && folder != topmost )
    {
        folder = folder->firstAncestorOfType<RimSurfaceCollection>();
    }

    return folder == topmost;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimDataFilterCollection* RimWellPathEnsemble::dataFilterCollection() const
{
    if ( m_gridEnsemble() ) return m_gridEnsemble()->dataFilterCollection();
    return nullptr;
}

//--------------------------------------------------------------------------------------------------
/// Create or update the perforation interval covering the whole well. The end is the deepest measured depth of
/// the default and the realization trajectories, and the start is the shallowest first measured depth.
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::updatePerforationInterval()
{
    if ( !wellPathGeometry() || !perforationIntervalCollection() ) return;

    double startMD = uniqueStartMD();
    double endMD   = uniqueEndMD();
    for ( const auto& [eclipseCase, entry] : m_realizationGeometries )
    {
        if ( entry.geometry.isNull() ) continue;

        auto mds = entry.geometry->uniqueMeasuredDepths();
        if ( mds.empty() ) continue;
        startMD = std::min( startMD, mds.front() );
        endMD   = std::max( endMD, mds.back() );
    }

    auto perforation = m_perforationInterval();
    if ( !perforation )
    {
        perforation = new RimPerforationInterval;
        perforationIntervalCollection()->appendPerforation( perforation );
        perforation->setUnitSystemSpecificDefaults();
        m_perforationInterval = perforation;
    }

    perforation->setStartAndEndMD( startMD, endMD );
    perforation->setCellFilter( m_perforationFilter() );
    perforation->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
/// Extend the perforation interval to cover the geometry. The interval is never reduced, as a longer interval is
/// clipped to the geometry of each realization, and it is set to cover all realizations by compute().
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::includeInPerforationInterval( const RigWellPath& geometry ) const
{
    auto perforation = m_perforationInterval();
    if ( !perforation ) return;

    const auto mds = geometry.uniqueMeasuredDepths();
    if ( mds.empty() ) return;

    const double startMD = std::min( perforation->startMD(), mds.front() );
    const double endMD   = std::max( perforation->endMD(), mds.back() );
    if ( startMD == perforation->startMD() && endMD == perforation->endMD() ) return;

    perforation->setStartAndEndMD( startMD, endMD );
    perforation->updateConnectedEditors();

    // Completion data and visualization of the other realizations are based on the shorter interval. This function is
    // called while computing data for a realization, so the update is deferred to the event loop.
    m_perforationIntervalExtendedTimer.start( 0 );
}

//--------------------------------------------------------------------------------------------------
/// Recompute the completion data and redraw the views of all realizations, as these may use the interval before
/// it was extended
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::onPerforationIntervalExtended()
{
    if ( !m_gridEnsemble() ) return;

    const auto cases = m_gridEnsemble()->cases();
    RiaCompletionTypeCalculationScheduler::instance()->scheduleRecalculateCompletionTypeAndRedrawAllViews( cases );

    for ( auto eclipseCase : cases )
    {
        if ( !eclipseCase ) continue;

        for ( auto view : eclipseCase->views() )
        {
            if ( view ) view->scheduleCreateDisplayModelAndRedraw();
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::scheduleRecompute()
{
    clearRealizationGeometries();
    m_isComputed = false;
    connectPlacementSignals();

    // Coalesce field notifications from the same edit before opening cases and rebuilding every realization.
    m_recomputeTimer.start( 0 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathEnsemble::clearRealizationGeometries() const
{
    if ( auto mainPlotCollection = RimMainPlotCollection::current() )
    {
        if ( auto plotCollection = mainPlotCollection->wellLogPlotCollection() )
        {
            for ( const auto& [eclipseCase, entry] : m_realizationGeometries )
            {
                if ( entry.geometry.notNull() ) plotCollection->removeExtractors( entry.geometry.p() );
            }
        }
    }

    m_realizationGeometries.clear();
}
