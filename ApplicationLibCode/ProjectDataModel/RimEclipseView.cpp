/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2011-     Statoil ASA
//  Copyright (C) 2013-     Ceetron Solutions AS
//  Copyright (C) 2011-2012 Ceetron AS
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

#include "RimEclipseView.h"

#include "RiaApplication.h"
#include "RiaColorTables.h"
#include "RiaFieldHandleTools.h"
#include "RiaLogging.h"
#include "RiaObsoleteFieldMacros.h"
#include "RiaPreferences.h"
#include "RiaResultNames.h"

#include "HoloLensCommands/RicExportToSharingServerScheduler.h"

#include "ContourMap/RimContourMapInViewCollection.h"

#include "RicfCommandObject.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigFlowDiagResults.h"
#include "RigFormationNames.h"
#include "RigMainGrid.h"
#include "RigResultAccessor.h"
#include "RigResultAccessorFactory.h"
#include "RigVirtualPerforationTransmissibilities.h"
#include "Well/RigSimWellData.h"
#include "Well/RigWellResultFrame.h"
#include "Well/RigWellResultPoint.h"

#include "Histogram/RimGridStatisticsHistogramDataSource.h"
#include "Polygons/RimPolygonInViewCollection.h"
#include "Rim2dIntersectionView.h"
#include "Rim3dOverlayInfoConfig.h"
#include "RimAnnotationCollection.h"
#include "RimAnnotationInViewCollection.h"
#include "RimCameraPosition.h"
#include "RimCellEdgeColors.h"
#include "RimCellFilter.h"
#include "RimCellFilterCollection.h"
#include "RimCombinedFilter.h"
#include "RimDataFilterCollection.h"
#include "RimDataFilterInView.h"
#include "RimDataFilterInViewCollection.h"
#include "RimEclipseCase.h"
#include "RimEclipseCaseTools.h"
#include "RimEclipseCellColors.h"
#include "RimEclipseFaultColors.h"
#include "RimEclipsePropertyFilter.h"
#include "RimEclipsePropertyFilterCollection.h"
#include "RimEclipseResultDefinition.h"
#include "RimElementVectorResult.h"
#include "RimExtrudedCurveIntersection.h"
#include "RimFaultDistanceCollection.h"
#include "RimFaultInViewCollection.h"
#include "RimFaultReactivationModelCollection.h"
#include "RimFilterInViewCollection.h"
#include "RimFlowCharacteristicsPlot.h"
#include "RimFlowDiagSolution.h"
#include "RimFracture.h"
#include "RimFractureTemplateCollection.h"
#include "RimGeoMechResultDefinition.h"
#include "RimGridCalculationCollection.h"
#include "RimGridCollection.h"
#include "RimGridCrossPlotDataSet.h"
#include "RimGridView.h"
#include "RimIntersectionCollection.h"
#include "RimIntersectionResultDefinition.h"
#include "RimIntersectionResultsDefinitionCollection.h"
#include "RimMultipleEclipseResults.h"
#include "RimOilField.h"
#include "RimProject.h"
#include "RimRefinementRegion.h"
#include "RimRefinementRegionCollection.h"
#include "RimRegularLegendConfig.h"
#include "RimReservoirCellResultsStorage.h"
#include "RimReservoirGridEnsemble.h"
#include "RimRoffCaseSumo.h"
#include "RimSeismicSection.h"
#include "RimSeismicSectionCollection.h"
#include "RimSimWellInView.h"
#include "RimSimWellInViewCollection.h"
#include "RimStimPlanColors.h"
#include "RimStreamlineInViewCollection.h"
#include "RimSurfaceInViewCollection.h"
#include "RimTernaryLegendConfig.h"
#include "RimTools.h"
#include "RimViewController.h"
#include "RimViewLinker.h"
#include "RimViewNameConfig.h"
#include "RimVirtualPerforationResults.h"
#include "RimWellMeasurementInView.h"
#include "RimWellMeasurementInViewCollection.h"
#include "RimWellPathCollection.h"

#include "Riu3dSelectionManager.h"
#include "RiuMainWindow.h"
#include "RiuTools.h"
#include "RiuViewer.h"

#include "RivRefinementRegionPartMgr.h"
#include "RivReservoirSimWellsPartMgr.h"
#include "RivReservoirViewPartMgr.h"
#include "RivSingleCellPartGenerator.h"
#include "RivStreamlinesPartMgr.h"
#include "RivTernarySaturationOverlayItem.h"
#include "RivWellFracturePartMgr.h"
#include "RivWellPathsPartMgr.h"

#include "cafCadNavigation.h"
#include "cafCeetronPlusNavigation.h"
#include "cafCmdFeatureMenuBuilder.h"
#include "cafDisplayCoordTransform.h"
#include "cafFrameAnimationControl.h"
#include "cafOverlayScalarMapperLegend.h"
#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"
#include "cafPdmUiComboBoxEditor.h"
#include "cafPdmUiTreeOrdering.h"
#include "cafSelectionManager.h"
#include "cafUpdateEditorsScheduler.h"

#include "cvfDrawable.h"
#include "cvfModelBasicList.h"
#include "cvfPart.h"
#include "cvfScene.h"
#include "cvfViewport.h"
#include "cvfqtUtils.h"

#include <QApplication>

#include <climits>

namespace caf
{
template <>
void caf::AppEnum<RimEclipseView::RimCaseChangeBehaviour>::setUp()
{
    addItem( RimEclipseView::RimCaseChangeBehaviour::KEEP_CURRENT_SETTINGS, "KEEP_CURRENT_SETTINGS", "Keep Current View Settings" );
    addItem( RimEclipseView::RimCaseChangeBehaviour::STORE_VIEW_SETTINGS_FOR_CASE,
             "STORE_VIEW_SETTINGS_FOR_CASE",
             "Store View Settings for Case" );
    addItem( RimEclipseView::RimCaseChangeBehaviour::ZOOM_TO_FIT, "ZOOM_TO_FIT", "Zoom to Fit" );
    setDefault( RimEclipseView::RimCaseChangeBehaviour::KEEP_CURRENT_SETTINGS );
}
} // namespace caf

CAF_PDM_XML_SOURCE_INIT( RimEclipseView, "ReservoirView" );
//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipseView::RimEclipseView()
{
    RiaPreferences* preferences = RiaPreferences::current();
    CAF_ASSERT( preferences );

    CAF_PDM_InitScriptableObjectWithNameAndComment( "Reservoir View",
                                                    ":/3DView16x16.png",
                                                    "",
                                                    "The Eclipse 3d Reservoir View",
                                                    "EclipseView",
                                                    "The Eclipse 3d Reservoir View" );

    RIA_PDM_InitObsoleteFieldNoDefault( &m_customEclipseCase_OBSOLETE, "CustomEclipseCase", "2024.09" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_eclipseCase, "EclipseCase", "Eclipse Case" );
    RiuTools::enableUpDownArrowsForComboBox( &m_eclipseCase );
    CAF_PDM_InitFieldNoDefault( &m_caseChangeBehaviour, "CaseChangeBehaviour", "Zoom Operation When Changing Case" );

    CAF_PDM_InitScriptableFieldWithScriptKeywordNoDefault( &m_cellResult, "GridCellResult", "CellResult", "Cell Result", ":/CellResult.png" );
    m_cellResult = new RimEclipseCellColors();
    m_cellResult->enableDeltaResults( true );

    CAF_PDM_InitFieldNoDefault( &m_cellEdgeResult, "GridCellEdgeResult", "Cell Edge Result", ":/EdgeResult_1.png" );
    m_cellEdgeResult = new RimCellEdgeColors();

    CAF_PDM_InitFieldNoDefault( &m_elementVectorResult, "ElementVectorResult", "Vector Result", ":/CellResult.png" );
    m_elementVectorResult = new RimElementVectorResult;

    CAF_PDM_InitFieldNoDefault( &m_faultResultSettings, "FaultResultSettings", "Fault Result" );
    m_faultResultSettings = new RimEclipseFaultColors();

    CAF_PDM_InitFieldNoDefault( &m_fractureColors, "StimPlanColors", "Fracture" );
    m_fractureColors = new RimStimPlanColors();

    CAF_PDM_InitFieldNoDefault( &m_virtualPerforationResult, "VirtualPerforationResult", "" );
    m_virtualPerforationResult = new RimVirtualPerforationResults();

    CAF_PDM_InitFieldNoDefault( &m_wellCollection, "WellCollection", "Simulation Wells" );
    m_wellCollection = new RimSimWellInViewCollection;

    CAF_PDM_InitScriptableFieldNoDefault( &m_faultCollection, "FaultCollection", "Faults" );
    m_faultCollection = new RimFaultInViewCollection;

    CAF_PDM_InitFieldNoDefault( &m_faultReactivationModelCollection, "FaultReactivationModelCollection", "Fault Reactivation Models" );
    m_faultReactivationModelCollection = new RimFaultReactivationModelCollection;

    CAF_PDM_InitFieldNoDefault( &m_annotationCollection, "AnnotationCollection", "Annotations" );
    m_annotationCollection = new RimAnnotationInViewCollection;

    CAF_PDM_InitFieldNoDefault( &m_streamlineCollection, "StreamlineCollection", "Streamlines" );
    m_streamlineCollection = new RimStreamlineInViewCollection();

    CAF_PDM_InitFieldNoDefault( &m_propertyFilterCollection, "PropertyFilters", "Property Filters" );
    m_propertyFilterCollection = new RimEclipsePropertyFilterCollection();

    CAF_PDM_InitFieldNoDefault( &m_dataFiltersInView, "DataFiltersInView", "Data Filters" );
    m_dataFiltersInView = new RimDataFilterInViewCollection();

    CAF_PDM_InitFieldNoDefault( &m_filterInViewCollection, "FilterInViewCollection", "Filters" );
    m_filterInViewCollection = new RimFilterInViewCollection();
    m_filterInViewCollection->setSourceCollections( cellFilterCollection(), m_propertyFilterCollection(), m_dataFiltersInView() );

    cellFilterCollection()->uiCapability()->setUiTreeHidden( true );
    m_propertyFilterCollection()->uiCapability()->setUiTreeHidden( true );
    m_dataFiltersInView()->uiCapability()->setUiTreeHidden( true );

    // Visualization fields
    CAF_PDM_InitField( &m_showInactiveCells, "ShowInactiveCells", false, "Show Inactive Cells" );
    CAF_PDM_InitField( &m_showInvalidCells, "ShowInvalidCells", false, "Show Invalid Cells" );

    cellResult()->setReservoirView( this );
    cellEdgeResult()->setReservoirView( this );
    cellEdgeResult()->legendConfig()->setColorLegend(
        RimRegularLegendConfig::mapToColorLegend( RimRegularLegendConfig::ColorRangesType::PINK_WHITE ) );

    faultResultSettings()->setReservoirView( this );

    m_reservoirGridPartManager    = new RivReservoirViewPartMgr( this );
    m_simWellsPartManager         = new RivReservoirSimWellsPartMgr( this );
    m_streamlinesPartManager      = new RivStreamlinesPartMgr( this );
    m_refinementRegionPartManager = new RivRefinementRegionPartMgr;
    m_eclipseCase                 = nullptr;

    nameConfig()->setCustomName( "3D View" );
    nameConfig()->hideCaseNameField( false );
    nameConfig()->hideAggregationTypeField( true );
    nameConfig()->hidePropertyField( false );
    nameConfig()->hideSampleSpacingField( true );

    CAF_PDM_InitFieldNoDefault( &m_additionalResultsForResultInfo, "AdditionalResultsForResultInfo", "Additional Result Info" );
    m_additionalResultsForResultInfo = new RimMultipleEclipseResults;
    m_additionalResultsForResultInfo->setEclipseView( this );

    m_cellResult()->setAdditionalUiTreeObjects( { m_additionalResultsForResultInfo() } );

    CAF_PDM_InitFieldNoDefault( &m_cameraPositions, "CameraPositions", "Camera Positions for Cases" );

    CAF_PDM_InitFieldNoDefault( &m_refinementRegions, "RefinementRegions", "Refinement Regions" );
    m_refinementRegions = new RimRefinementRegionCollection();

    setDeletable( true );

    updateAnimations.connect( this, &RimEclipseView::onAnimationsUpdate );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipseView::~RimEclipseView()
{
    delete faultResultSettings();
    delete cellResult();
    delete cellEdgeResult();
    delete elementVectorResult();

    delete m_propertyFilterCollection;
    delete wellCollection();
    delete faultCollection();
    delete annotationCollection();

    m_reservoirGridPartManager->clearGeometryCache();

    m_eclipseCase = nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaDefines::View3dContent RimEclipseView::viewContent() const
{
    return RiaDefines::View3dContent::ECLIPSE_DATA;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipseCellColors* RimEclipseView::cellResult() const
{
    return m_cellResult;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCellEdgeColors* RimEclipseView::cellEdgeResult() const
{
    return m_cellEdgeResult;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimElementVectorResult* RimEclipseView::elementVectorResult() const
{
    return m_elementVectorResult;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipseFaultColors* RimEclipseView::faultResultSettings() const
{
    return m_faultResultSettings;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimStimPlanColors* RimEclipseView::fractureColors() const
{
    return m_fractureColors;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSimWellInViewCollection* RimEclipseView::wellCollection() const
{
    return m_wellCollection;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimFaultInViewCollection* RimEclipseView::faultCollection() const
{
    return m_faultCollection;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimFaultDistanceCollection* RimEclipseView::faultDistanceCollection() const
{
    RimEclipseCase* eclipseCase = this->eclipseCase();
    return eclipseCase ? eclipseCase->faultDistanceCollection() : nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimFaultReactivationModelCollection* RimEclipseView::faultReactivationModelCollection() const
{
    return m_faultReactivationModelCollection;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimRefinementRegionCollection* RimEclipseView::refinementRegionCollection() const
{
    return m_refinementRegions();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimVirtualPerforationResults* RimEclipseView::virtualPerforationResult() const
{
    return m_virtualPerforationResult();
}

//--------------------------------------------------------------------------------------------------
/// Clamp the current timestep to actual possibilities
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onClampCurrentTimestep()
{
    if ( currentGridCellResults() )
    {
        if ( m_currentTimeStep() >= static_cast<int>( currentGridCellResults()->maxTimeStepCount() ) )
        {
            m_currentTimeStep = static_cast<int>( currentGridCellResults()->maxTimeStepCount() ) - 1;
        }
    }

    if ( m_currentTimeStep < 0 ) m_currentTimeStep = 0;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RimEclipseView::onTimeStepCountRequested()
{
    if ( currentGridCellResults() )
    {
        return currentGridCellResults()->maxTimeStepCount();
    }

    return 0;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::setVisibleGridParts( const std::vector<RivCellSetEnum>& cellSets )
{
    m_visibleGridParts = cellSets;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::setVisibleGridPartsWatertight()
{
    for ( RivCellSetEnum cellSetType : m_visibleGridParts )
    {
        m_reservoirGridPartManager->forceWatertightGeometryOnForType( cellSetType );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::propagateEclipseCaseToChildObjects()
{
    auto currentEclipseCase = eclipseCase();

    cellResult()->setEclipseCase( currentEclipseCase );
    faultResultSettings()->customFaultResult()->setEclipseCase( currentEclipseCase );
    cellFilterCollection()->setCase( currentEclipseCase );
    m_streamlineCollection->setEclipseCase( currentEclipseCase );

    if ( m_dataFiltersInView() )
    {
        auto* sourceCollection = currentEclipseCase ? currentEclipseCase->dataFilterCollection() : nullptr;
        if ( auto* gridEnsemble = firstAncestorOfType<RimReservoirGridEnsemble>() )
        {
            sourceCollection = gridEnsemble->dataFilterCollection();
        }
        m_dataFiltersInView()->setSourceCollection( sourceCollection );
    }

    // Update grids node
    std::vector<RimGridCollection*> gridColls = descendantsIncludingThisOfType<RimGridCollection>();
    for ( RimGridCollection* gridCollection : gridColls )
    {
        gridCollection->syncFromMainEclipseGrid();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::storeCurrentAndApplyNewCameraPosition( RimEclipseCase* currentCase, RimEclipseCase* newCase )
{
    auto settingsForCases = m_cameraPositions.childrenByType();

    // Propagate viewer UI settings to RimEclipseView before accessing camera positions
    setupBeforeSave();

    auto findSettingsForCase = [&]( RimEclipseCase* eclipseCase ) -> RimCameraPosition*
    {
        for ( auto settingsForCase : settingsForCases )
        {
            if ( settingsForCase->eclipseCase() == eclipseCase )
            {
                return settingsForCase;
            }
        }
        return nullptr;
    };

    if ( currentCase )
    {
        RimCameraPosition* settingsForCurrentCase = findSettingsForCase( currentCase );
        if ( !settingsForCurrentCase )
        {
            settingsForCurrentCase = new RimCameraPosition;
            settingsForCurrentCase->setEclipseCase( currentCase );
            m_cameraPositions.push_back( settingsForCurrentCase );
        }

        settingsForCurrentCase->setCameraPosition( cameraPosition() );
        settingsForCurrentCase->setCameraPointOfInterest( cameraPointOfInterest() );
    }

    if ( newCase )
    {
        if ( RimCameraPosition* settingsForNewCase = findSettingsForCase( newCase ) )
        {
            viewer()->mainCamera()->setViewMatrix( settingsForNewCase->cameraPosition() );
            viewer()->setPointOfInterest( settingsForNewCase->cameraPointOfInterest() );
            return;
        }
    }

    zoomAll();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    RimGridView::fieldChangedByUi( changedField, oldValue, newValue );

    if ( changedField == &m_eclipseCase )
    {
        // The field is already updated to the new case at this point. Cancel any in-flight grid and property
        // downloads for the realization just switched away from, so they stop competing with the newly
        // selected realization's transfers for bandwidth and connections, which could otherwise make the new
        // realization's grid download fail. Already loaded data is kept, so switching back later does not
        // force a full reload. Skipped when another view still shows it.
        auto* previousCase     = dynamic_cast<RimEclipseCase*>( oldValue.value<caf::PdmPointer<PdmObjectHandle>>().rawPtr() );
        auto* previousSumoCase = dynamic_cast<RimRoffCaseSumo*>( previousCase );
        if ( previousSumoCase && previousSumoCase->reservoirViews().empty() && previousSumoCase->contourMapViews().empty() )
        {
            previousSumoCase->cancelPendingTransfers();
        }

        // Grid calculation results are not stored with the case, so compute them before the result
        // definitions are updated, otherwise generated results are missing and the view is cleared.
        if ( auto project = RimProject::current(); project && project->gridCalculationCollection() )
        {
            project->gridCalculationCollection()->ensureCalculationsAreComputed( m_eclipseCase );
        }

        propagateEclipseCaseToChildObjects();

        // Sync with RimReloadCaseTools::updateAll3dViews
        loadDataAndUpdate();
        updateGridBoxData();
        updateAnnotationItems();

        if ( m_caseChangeBehaviour() == RimEclipseView::RimCaseChangeBehaviour::STORE_VIEW_SETTINGS_FOR_CASE )
        {
            auto currentEclipseCase = dynamic_cast<RimEclipseCase*>( oldValue.value<caf::PdmPointer<PdmObjectHandle>>().rawPtr() );
            storeCurrentAndApplyNewCameraPosition( currentEclipseCase, m_eclipseCase );
        }
        else if ( m_caseChangeBehaviour() == RimEclipseView::RimCaseChangeBehaviour::ZOOM_TO_FIT )
        {
            // Required to update the view after the case change. zoomAll() is not working without this.
            QApplication::processEvents();

            zoomAll();
        }

        return;
    }

    if ( changedField == &m_showInvalidCells )
    {
        scheduleGeometryRegen( INACTIVE );
        scheduleGeometryRegen( RANGE_FILTERED_INACTIVE );

        scheduleCreateDisplayModelAndRedraw();
    }
    else if ( changedField == &m_showInactiveCells )
    {
        updateGridBoxData();

        scheduleGeometryRegen( INACTIVE );
        scheduleGeometryRegen( RANGE_FILTERED_INACTIVE );

        scheduleCreateDisplayModelAndRedraw();
    }
    else if ( changedField == &m_cellFilterCollection )
    {
        scheduleGeometryRegen( RANGE_FILTERED );
        scheduleGeometryRegen( RANGE_FILTERED_INACTIVE );

        scheduleCreateDisplayModelAndRedraw();
    }
    else if ( changedField == &m_propertyFilterCollection )
    {
        scheduleGeometryRegen( PROPERTY_FILTERED );

        scheduleCreateDisplayModelAndRedraw();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::childFieldChangedByUi( const caf::PdmFieldHandle* changedChildField )
{
    if ( changedChildField == &m_cellResult )
    {
        updateWindowTitle();

        m_propertyFilterCollection->updateDefaultResult( m_cellResult() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onUpdateScaleTransform()
{
    cvf::Mat4d scale = cvf::Mat4d::IDENTITY;
    scale( 2, 2 )    = scaleZ();

    scaleTransform()->setLocalTransform( scale );
    m_simWellsPartManager->setScaleTransform( scaleTransform() );

    if ( nativeOrOverrideViewer() ) nativeOrOverrideViewer()->updateCachedValuesInScene();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<size_t> RimEclipseView::activeTimeStepIndices( bool propertyFiltersActive )
{
    std::vector<size_t> timeStepIndices;

    // First entry in this vector is used to define the geometry only result mode with no results.
    timeStepIndices.push_back( 0 );

    // Find the number of time frames the animation needs to show the requested data.
    if ( ( isTimeStepDependentDataVisibleInThisOrComparisonView() && currentGridCellResults()->maxTimeStepCount() > 0 ) )
    {
        CAF_ASSERT( currentGridCellResults() );

        size_t i;
        for ( i = 0; i < currentGridCellResults()->maxTimeStepCount(); i++ )
        {
            timeStepIndices.push_back( i );
        }
    }
    else if ( cellResult()->hasStaticResult() || cellEdgeResult()->hasResult() || propertyFiltersActive ||
              intersectionCollection()->hasAnyActiveSeparateResults() ||
              ( surfaceInViewCollection() && surfaceInViewCollection()->hasAnyActiveSeparateResults() ) )
    {
        // The one and only static result entry
        timeStepIndices.push_back( 0 );
    }

    return timeStepIndices;
}

//--------------------------------------------------------------------------------------------------
/// Create display model,
/// or at least empty scenes as frames that is delivered to the viewer
/// The real geometry generation is done inside RivReservoirViewGeometry and friends
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onCreateDisplayModel()
{
    clearReservoirCellVisibilities();

    if ( nativeOrOverrideViewer() == nullptr ) return;

#if 0 // Debug info
    static int callCount = 0;
    std::cout << "RimEclipseView::onCreateDisplayModel() " << callCount++ << std::endl;
    RiuMainWindow::instance()->setResultInfo(QString("RimEclipseView::onCreateDisplayModel() ") + QString::number(callCount++));
#endif

    if ( !( eclipseCase() && eclipseCase()->eclipseCaseData() ) ) return;

    const bool cellFiltersActive     = cellFilterCollection()->hasActiveFilters();
    const bool propertyFiltersActive = hasActivePropertyOrDataFilters();

    // Define a vector containing time step indices to produce geometry for.
    // First entry in this vector is used to define the geometry only result mode with no results.
    std::vector<size_t> timeStepIndices = activeTimeStepIndices( propertyFiltersActive );

    cvf::Collection<cvf::ModelBasicList> frameModels;
    size_t                               timeIdx;
    for ( timeIdx = 0; timeIdx < timeStepIndices.size(); timeIdx++ )
    {
        frameModels.push_back( new cvf::ModelBasicList );
    }

    // Remove all existing animation frames from the viewer.
    // The parts are still cached in the RivReservoir geometry and friends
    nativeOrOverrideViewer()->removeAllFrames( isUsingOverrideViewer() );

    wellCollection()->scheduleIsWellPipesVisibleRecalculation();

    // Create vector of grid indices to render
    std::vector<size_t> gridIndices = indicesToVisibleGrids();

    ///
    // Get or create the parts for "static" type geometry. The same geometry is used
    // for the different frames. updateCurrentTimeStep updates the colors etc.
    // For property filtered geometry : just set all the models as empty scenes
    // updateCurrentTimeStep requests the actual parts

    if ( !propertyFiltersActive || ( viewController() && viewController()->isVisibleCellsOveridden() ) )
    {
        std::vector<RivCellSetEnum> geometryTypesToAdd;

        if ( viewController() && viewController()->isVisibleCellsOveridden() )
        {
            geometryTypesToAdd.push_back( OVERRIDDEN_CELL_VISIBILITY );
        }
        else if ( cellFiltersActive && wellCollection()->hasVisibleWellCells() )
        {
            geometryTypesToAdd.push_back( RANGE_FILTERED );
            geometryTypesToAdd.push_back( RANGE_FILTERED_WELL_CELLS );
            geometryTypesToAdd.push_back( VISIBLE_WELL_CELLS_OUTSIDE_RANGE_FILTER );
            geometryTypesToAdd.push_back( VISIBLE_WELL_FENCE_CELLS_OUTSIDE_RANGE_FILTER );
            if ( showInactiveCells() )
            {
                geometryTypesToAdd.push_back( RANGE_FILTERED_INACTIVE );
            }
        }
        else if ( !cellFiltersActive && wellCollection()->hasVisibleWellCells() )
        {
            geometryTypesToAdd.push_back( VISIBLE_WELL_CELLS );
            geometryTypesToAdd.push_back( VISIBLE_WELL_FENCE_CELLS );
        }
        else if ( cellFiltersActive && !wellCollection()->hasVisibleWellCells() )
        {
            geometryTypesToAdd.push_back( RANGE_FILTERED );
            geometryTypesToAdd.push_back( RANGE_FILTERED_WELL_CELLS );
            if ( showInactiveCells() )
            {
                geometryTypesToAdd.push_back( RANGE_FILTERED_INACTIVE );
            }
        }
        else
        {
            geometryTypesToAdd.push_back( ALL_WELL_CELLS ); // Should be all well cells
            geometryTypesToAdd.push_back( ACTIVE );

            if ( showInactiveCells() )
            {
                geometryTypesToAdd.push_back( INACTIVE );
            }
        }

        // NOTE: This assignment must be done here, as m_visibleGridParts is used in code triggered by
        // m_reservoirGridPartManager->appendStaticGeometryPartsToModel()
        setVisibleGridParts( geometryTypesToAdd );

        size_t frameIdx;
        for ( frameIdx = 0; frameIdx < frameModels.size(); ++frameIdx )
        {
            for ( size_t gtIdx = 0; gtIdx < geometryTypesToAdd.size(); ++gtIdx )
            {
                if ( isGridVisualizationMode() )
                {
                    m_reservoirGridPartManager->appendStaticGeometryPartsToModel( frameModels[frameIdx].p(),
                                                                                  geometryTypesToAdd[gtIdx],
                                                                                  gridIndices );
                }
                else
                {
                    m_reservoirGridPartManager->ensureStaticGeometryPartsCreated( geometryTypesToAdd[gtIdx] );
                }
            }
        }
        // Set static colors
        onUpdateStaticCellColors();
    }
    else
    {
        std::vector<RivCellSetEnum> empty;
        setVisibleGridParts( empty );
    }

    m_reservoirGridPartManager->clearWatertightGeometryFlags();

    if ( faultCollection()->isActive() || !propertyFiltersActive )
    {
        setVisibleGridPartsWatertight();

        std::set<RivCellSetEnum> faultGeometryTypesToAppend = allVisibleFaultGeometryTypes();
        RivCellSetEnum           faultLabelType =
            m_reservoirGridPartManager->geometryTypeForFaultLabels( faultGeometryTypesToAppend,
                                                                    !faultCollection()->shouldApplyCellFiltersToFaults() );

        for ( size_t frameIdx = 0; frameIdx < frameModels.size(); ++frameIdx )
        {
            for ( RivCellSetEnum geometryType : faultGeometryTypesToAppend )
            {
                if ( geometryType == PROPERTY_FILTERED || geometryType == PROPERTY_FILTERED_WELL_CELLS ) continue;

                m_reservoirGridPartManager->appendFaultsStaticGeometryPartsToModel( frameModels[frameIdx].p(), geometryType );
            }

            m_reservoirGridPartManager->appendFaultLabelsStaticGeometryPartsToModel( frameModels[frameIdx].p(), faultLabelType );
        }
    }

    // Intersections
    appendIntersectionsToModel( cellFiltersActive, propertyFiltersActive );

    // Seismic sections
    cvf::ref<caf::DisplayCoordTransform> transform = displayCoordTransform();
    auto* seismicVizModel = m_vizModels.findOrCreateAndClear( RivNamedVisualizationModels::seismicSectionModelName() );
    m_seismicSectionCollection->appendPartsToModel( this, seismicVizModel, transform.p(), ownerCase()->allCellsBoundingBox() );
    nativeOrOverrideViewer()->addStaticModelOnce( seismicVizModel, isUsingOverrideViewer() );

    // Fault reactivation models
    auto* faultReactVizModel = m_vizModels.findOrCreateAndClear( RivNamedVisualizationModels::faultReactivationModelName() );
    m_faultReactivationModelCollection->appendPartsToModel( this, faultReactVizModel, transform.p(), ownerCase()->allCellsBoundingBox() );
    nativeOrOverrideViewer()->addStaticModelOnce( faultReactVizModel, isUsingOverrideViewer() );

    // Refinement region preview boxes
    auto* refinementRegionsVizModel = m_vizModels.findOrCreateAndClear( RivNamedVisualizationModels::refinementRegionsModelName() );
    m_refinementRegionPartManager->buildGeometry( refinementRegionCollection(), eclipseCase(), transform.p() );
    m_refinementRegionPartManager->appendStaticPartsToModel( refinementRegionsVizModel );
    m_refinementRegionPartManager->updateCellResultColor( m_currentTimeStep, cellResult() );
    refinementRegionsVizModel->updateBoundingBoxesRecursive();
    nativeOrOverrideViewer()->addStaticModelOnce( refinementRegionsVizModel, isUsingOverrideViewer() );

    // Surfaces
    auto* surfaceVizModel = m_vizModels.findOrCreateAndClear( RivNamedVisualizationModels::surfaceModelName() );
    if ( surfaceInViewCollection() )
    {
        surfaceInViewCollection()->appendPartsToModel( surfaceVizModel, m_reservoirGridPartManager->scaleTransform() );
        nativeOrOverrideViewer()->addStaticModelOnce( surfaceVizModel, isUsingOverrideViewer() );
    }

    // Polygons
    appendPolygonPartsToModel( transform.p(), ownerCase()->allCellsBoundingBox() );

    // Well path model
    auto* wellPathPipeVizModel = m_vizModels.findOrCreateAndClear( RivNamedVisualizationModels::wellPathPipeModelName() );

    // NB! StimPlan legend colors must be updated before well path geometry is added to the model
    // as the fracture geometry depends on the StimPlan legend colors
    fractureColors()->updateLegendData();

    addWellPathsToModel( wellPathPipeVizModel, currentActiveCellInfo()->geometryBoundingBox(), ownerCase()->characteristicCellSize() );

    m_wellPathsPartManager->appendStaticFracturePartsToModel( wellPathPipeVizModel, currentActiveCellInfo()->geometryBoundingBox() );
    wellPathPipeVizModel->updateBoundingBoxesRecursive();
    nativeOrOverrideViewer()->addStaticModelOnce( wellPathPipeVizModel, isUsingOverrideViewer() );

    // Create Scenes from the frameModels
    // Animation frames for results display, starts from frame 1

    size_t frameIndex;
    for ( frameIndex = 0; frameIndex < frameModels.size(); frameIndex++ )
    {
        cvf::ModelBasicList* model = frameModels.at( frameIndex );
        model->updateBoundingBoxesRecursive();

        cvf::ref<cvf::Scene> scene = new cvf::Scene;
        scene->addModel( model );

        if ( frameIndex == 0 )
            nativeOrOverrideViewer()->setMainScene( scene.p(), isUsingOverrideViewer() );
        else
            nativeOrOverrideViewer()->addFrame( scene.p(), isUsingOverrideViewer() );
    }

    // If the animation was active before recreating everything, make viewer view current frame

    if ( frameModels.size() > 1 )
    {
        if ( viewer() && !isUsingOverrideViewer() ) viewer()->setCurrentFrame( m_currentTimeStep );
    }
    else
    {
        // onUpdateDisplayModelForCurrentTimeStep is not called for a view showing only static results,
        // so the contour maps have to be appended here to be shown at all
        appendContourMapsToModel();

        m_overlayInfoConfig()->update3DInfo();
        onUpdateLegends();
    }

    if ( m_faultResultSettings && m_faultResultSettings->hasValidCustomResult() )
    {
        updateFaultColors();
    }

    std::vector<RimFlowCharacteristicsPlot*> characteristicsPlots = objectsWithReferringPtrFieldsOfType<RimFlowCharacteristicsPlot>();
    for ( auto plot : characteristicsPlots )
    {
        if ( plot != nullptr )
        {
            plot->viewGeometryUpdated();
        }
    }

    std::vector<RimGridCrossPlotDataSet*> curveSets = objectsWithReferringPtrFieldsOfType<RimGridCrossPlotDataSet>();
    for ( auto curveSet : curveSets )
    {
        if ( curveSet != nullptr )
        {
            // https://github.com/OPM/ResInsight/issues/12189
            //
            // If a 3D interaction process is active, like adding new well targets or creating a polyline, this process can be interrupted
            // by the update of property editors in the plot window.
            // The update of the view can cause new grid cross plot curves in the Plot Window to be created. If this happens, the project
            // tree view is recreated and updated. The selection will be updated when this happens. Make sure that all scheduled updates for
            // PdmUiEditors is processed, and reset the selection to initial selection.
            //
            // Related code
            //   PdmUiTreeViewEditor::updateSelectionManager(),
            //   PdmUiTreeViewEditor::enableSelectionManagerUpdating

            const auto selectedItems = caf::SelectionManager::instance()->selectedItems();

            curveSet->cellFilterViewUpdated();

            caf::UpdateEditorsScheduler::instance()->performScheduledUpdates();

            caf::SelectionManager::instance()->setSelectedItems( selectedItems );
        }
    }

    std::vector<RimGridStatisticsHistogramDataSource*> gridStatisticsHistogramDataSources =
        objectsWithReferringPtrFieldsOfType<RimGridStatisticsHistogramDataSource>();
    for ( auto gridStatisticsPlot : gridStatisticsHistogramDataSources )
    {
        if ( gridStatisticsPlot != nullptr )
        {
            gridStatisticsPlot->cellFilterViewUpdated();
        }
    }

    RicExportToSharingServerScheduler::instance()->scheduleUpdateSession();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onAnimationsUpdate( const caf::SignalEmitter* emitter )
{
    m_streamlinesPartManager->updateAnimation();

    if ( viewer() )
    {
        viewer()->update();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onUpdateDisplayModelForCurrentTimeStep()
{
    clearReservoirCellVisibilities();

    m_propertyFilterCollection()->updateFromCurrentTimeStep();
    m_streamlineCollection()->updateFromCurrentTimeStep( currentTimeStep() );

    updateVisibleGeometries();

    onUpdateLegends(); // To make sure the scalar mappers are set up correctly

    if ( intersectionCollection()->shouldApplyCellFiltersToIntersections() && hasActivePropertyOrDataFilters() )
    {
        appendIntersectionsForCurrentTimeStep();
    }

    if ( surfaceInViewCollection() )
    {
        auto* surfaceVizModel = m_vizModels.findOrCreateAndClear( RivNamedVisualizationModels::surfaceModelName() );

        surfaceInViewCollection()->loadData( currentTimeStep() );
        surfaceInViewCollection()->appendPartsToModel( surfaceVizModel, m_reservoirGridPartManager->scaleTransform() );
    }

    updateVisibleCellColors();

    m_refinementRegionPartManager->updateCellResultColor( m_currentTimeStep, cellResult() );

    wellCollection()->scaleWellDisks();

    appendWellsAndFracturesToModel();
    appendElementVectorResultToModel();
    appendStreamlinesToModel();
    appendContourMapsToModel();

    m_overlayInfoConfig()->update3DInfo();

    // Invisible Wells are marked as read only when "show wells intersecting visible cells" is enabled
    // Visibility of wells differ between time steps, so trigger a rebuild of tree state items
    wellCollection()->updateConnectedEditors();

    RicExportToSharingServerScheduler::instance()->scheduleUpdateSession();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateVisibleGeometries()
{
    if ( viewController() && viewController()->isVisibleCellsOveridden() ) return;

    if ( hasActivePropertyOrDataFilters() )
    {
        cvf::ref<cvf::ModelBasicList> frameParts = new cvf::ModelBasicList;
        frameParts->setName( "GridModel" );

        std::vector<size_t> gridIndices = indicesToVisibleGrids();

        if ( isGridVisualizationMode() )
        {
            m_reservoirGridPartManager->appendDynamicGeometryPartsToModel( frameParts.p(), PROPERTY_FILTERED, m_currentTimeStep, gridIndices );
            m_reservoirGridPartManager->appendDynamicGeometryPartsToModel( frameParts.p(),
                                                                           PROPERTY_FILTERED_WELL_CELLS,
                                                                           m_currentTimeStep,
                                                                           gridIndices );
        }
        else
        {
            m_reservoirGridPartManager->ensureDynamicGeometryPartsCreated( PROPERTY_FILTERED, m_currentTimeStep );
            m_reservoirGridPartManager->ensureDynamicGeometryPartsCreated( PROPERTY_FILTERED_WELL_CELLS, m_currentTimeStep );
        }

        std::vector<RivCellSetEnum> visibleGridParts;
        visibleGridParts.push_back( PROPERTY_FILTERED );
        visibleGridParts.push_back( PROPERTY_FILTERED_WELL_CELLS );

        setVisibleGridParts( visibleGridParts );
        setVisibleGridPartsWatertight();

        std::set<RivCellSetEnum> faultGeometryTypesToAppend = allVisibleFaultGeometryTypes();
        for ( RivCellSetEnum geometryType : faultGeometryTypesToAppend )
        {
            if ( geometryType == PROPERTY_FILTERED || geometryType == PROPERTY_FILTERED_WELL_CELLS )
            {
                m_reservoirGridPartManager->appendFaultsDynamicGeometryPartsToModel( frameParts.p(), geometryType, m_currentTimeStep );
            }
            else
            {
                m_reservoirGridPartManager->appendFaultsStaticGeometryPartsToModel( frameParts.p(), geometryType );
            }
        }

        RivCellSetEnum faultLabelType =
            m_reservoirGridPartManager->geometryTypeForFaultLabels( faultGeometryTypesToAppend,
                                                                    !faultCollection()->shouldApplyCellFiltersToFaults() );
        if ( faultLabelType == PROPERTY_FILTERED )
        {
            m_reservoirGridPartManager->appendFaultLabelsDynamicGeometryPartsToModel( frameParts.p(), faultLabelType, m_currentTimeStep );
        }
        else
        {
            m_reservoirGridPartManager->appendFaultLabelsStaticGeometryPartsToModel( frameParts.p(), faultLabelType );
        }

        // Set the transparency on all the Wellcell parts before setting the result color
        float opacity = static_cast<float>( 1 - std::clamp( wellCollection()->wellCellTransparencyLevel(), 0.0, 1.0 ) );
        m_reservoirGridPartManager->updateCellColor( PROPERTY_FILTERED_WELL_CELLS,
                                                     m_currentTimeStep,
                                                     cvf::Color4f( cvf::Color3f( cvf::Color3::WHITE ), opacity ) );

        if ( showInactiveCells() )
        {
            if ( cellFilterCollection()->hasActiveFilters() ) // Wells not considered, because we do not have a
                                                              // INACTIVE_WELL_CELLS group yet.
            {
                m_reservoirGridPartManager->appendStaticGeometryPartsToModel( frameParts.p(), RANGE_FILTERED_INACTIVE, gridIndices );

                if ( faultCollection()->shouldApplyCellFiltersToFaults() )
                {
                    m_reservoirGridPartManager->appendFaultsStaticGeometryPartsToModel( frameParts.p(), RANGE_FILTERED_INACTIVE );
                }
            }
            else
            {
                m_reservoirGridPartManager->appendStaticGeometryPartsToModel( frameParts.p(), INACTIVE, gridIndices );

                if ( faultCollection()->shouldApplyCellFiltersToFaults() )
                {
                    m_reservoirGridPartManager->appendFaultsStaticGeometryPartsToModel( frameParts.p(), INACTIVE );
                }
            }
        }

        if ( nativeOrOverrideViewer() )
        {
            cvf::Scene* frameScene = nativeOrOverrideViewer()->frame( m_currentTimeStep, isUsingOverrideViewer() );
            if ( frameScene )
            {
                RimEclipseView::removeModelByName( frameScene, frameParts->name() );
                frameScene->addModel( frameParts.p() );
                frameParts->updateBoundingBoxesRecursive();
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateVisibleCellColors()
{
    std::vector<RivCellSetEnum> geometriesToRecolor;

    if ( viewController() && viewController()->isVisibleCellsOveridden() )
    {
        geometriesToRecolor.push_back( OVERRIDDEN_CELL_VISIBILITY );
    }
    else if ( hasActivePropertyOrDataFilters() )
    {
        geometriesToRecolor.push_back( PROPERTY_FILTERED );
        geometriesToRecolor.push_back( PROPERTY_FILTERED_WELL_CELLS );
    }
    else if ( cellFilterCollection()->hasActiveFilters() && wellCollection()->hasVisibleWellCells() )
    {
        geometriesToRecolor.push_back( RANGE_FILTERED );
        geometriesToRecolor.push_back( RANGE_FILTERED_WELL_CELLS );
        geometriesToRecolor.push_back( VISIBLE_WELL_CELLS_OUTSIDE_RANGE_FILTER );
        geometriesToRecolor.push_back( VISIBLE_WELL_FENCE_CELLS_OUTSIDE_RANGE_FILTER );
    }
    else if ( !cellFilterCollection()->hasActiveFilters() && wellCollection()->hasVisibleWellCells() )
    {
        geometriesToRecolor.push_back( VISIBLE_WELL_CELLS );
        geometriesToRecolor.push_back( VISIBLE_WELL_FENCE_CELLS );
    }
    else if ( cellFilterCollection()->hasActiveFilters() && !wellCollection()->hasVisibleWellCells() )
    {
        geometriesToRecolor.push_back( RANGE_FILTERED );
        geometriesToRecolor.push_back( RANGE_FILTERED_WELL_CELLS );
    }
    else
    {
        geometriesToRecolor.push_back( ACTIVE );
        geometriesToRecolor.push_back( ALL_WELL_CELLS );
    }

    for ( size_t i = 0; i < geometriesToRecolor.size(); ++i )
    {
        if ( cellEdgeResult()->hasResult() )
        {
            m_reservoirGridPartManager->updateCellEdgeResultColor( geometriesToRecolor[i], m_currentTimeStep, cellResult(), cellEdgeResult() );
        }
        else if ( cellResult()->hasResult() || cellResult()->isTernarySaturationSelected() )
        {
            m_reservoirGridPartManager->updateCellResultColor( geometriesToRecolor[i], m_currentTimeStep, cellResult() );
        }
        else
        {
            updateStaticCellColors( geometriesToRecolor[i] );
        }
    }

    updateFaultColors();

    bool hasGeneralCellResult = cellResult()->hasResult() || cellResult()->isTernarySaturationSelected();

    m_intersectionCollection->updateCellResultColor( hasGeneralCellResult, m_currentTimeStep );
    if ( surfaceInViewCollection() ) surfaceInViewCollection()->updateCellResultColor( hasGeneralCellResult, m_currentTimeStep );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::appendWellsAndFracturesToModel()
{
    if ( !( eclipseCase() && eclipseCase()->eclipseCaseData() ) ) return;

    if ( nativeOrOverrideViewer() )
    {
        cvf::Scene* frameScene = nativeOrOverrideViewer()->frame( m_currentTimeStep, isUsingOverrideViewer() );
        if ( frameScene )
        {
            // Simulation Wells
            {
                cvf::String name = "SimWellPipeMod";
                RimEclipseView::removeModelByName( frameScene, name );

                cvf::ref<cvf::ModelBasicList> simWellModelBasicList = new cvf::ModelBasicList;
                simWellModelBasicList->setName( name );

                m_simWellsPartManager->appendDynamicGeometryPartsToModel( simWellModelBasicList.p(), m_currentTimeStep );

                simWellModelBasicList->updateBoundingBoxesRecursive();

                frameScene->addModel( simWellModelBasicList.p() );

                m_simWellsPartManager->updatePipeResultColor( m_currentTimeStep );
            }

            // Well Paths
            {
                cvf::String name = "WellPathMod";
                RimEclipseView::removeModelByName( frameScene, name );

                cvf::ref<cvf::ModelBasicList> wellPathModelBasicList = new cvf::ModelBasicList;
                wellPathModelBasicList->setName( name );

                addDynamicWellPathsToModel( wellPathModelBasicList.p(),
                                            currentActiveCellInfo()->geometryBoundingBox(),
                                            ownerCase()->characteristicCellSize() );

                frameScene->addModel( wellPathModelBasicList.p() );
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::appendElementVectorResultToModel()
{
    if ( nativeOrOverrideViewer() )
    {
        cvf::Scene* frameScene = nativeOrOverrideViewer()->frame( m_currentTimeStep, isUsingOverrideViewer() );
        if ( frameScene )
        {
            // Element Vector Results
            cvf::String name = "ElementVectorModelMod";
            RimEclipseView::removeModelByName( frameScene, name );

            if ( m_elementVectorResult->showResult() )
            {
                cvf::ref<cvf::ModelBasicList> frameParts = new cvf::ModelBasicList;
                frameParts->setName( name );

                m_reservoirGridPartManager->appendElementVectorResultDynamicGeometryPartsToModel( frameParts.p(),
                                                                                                  PROPERTY_FILTERED,
                                                                                                  m_currentTimeStep );

                // TODO: should this be ACTIVE?
                m_reservoirGridPartManager->appendElementVectorResultDynamicGeometryPartsToModel( frameParts.p(),
                                                                                                  PROPERTY_FILTERED_WELL_CELLS,
                                                                                                  m_currentTimeStep );

                frameScene->addModel( frameParts.p() );
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::appendStreamlinesToModel()
{
    if ( nativeOrOverrideViewer() )
    {
        cvf::Scene* frameScene = nativeOrOverrideViewer()->frame( m_currentTimeStep, isUsingOverrideViewer() );
        if ( frameScene )
        {
            cvf::String name = "StreamlinesModel";
            RimEclipseView::removeModelByName( frameScene, name );

            cvf::ref<cvf::ModelBasicList> frameParts = new cvf::ModelBasicList;
            frameParts->setName( name );

            m_streamlinesPartManager->appendDynamicGeometryPartsToModel( frameParts.p(), m_currentTimeStep );

            frameScene->addModel( frameParts.p() );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::appendContourMapsToModel()
{
    if ( !nativeOrOverrideViewer() ) return;
    if ( !contourMapInViewCollection() ) return;

    // A contour map draped on the geometry follows the cell visibility, which is time step dependent, so
    // the parts belong to the frame scene rather than to a static model. A view showing only static
    // results has no frame scenes at all, and everything it shows lives in the main scene.
    cvf::Scene* scene = nativeOrOverrideViewer()->frame( m_currentTimeStep, isUsingOverrideViewer() );
    if ( !scene ) scene = nativeOrOverrideViewer()->mainScene( isUsingOverrideViewer() );
    if ( !scene ) return;

    cvf::String name = "ContourMapsInView";
    RimEclipseView::removeModelByName( scene, name );

    cvf::ref<cvf::ModelBasicList> frameParts = new cvf::ModelBasicList;
    frameParts->setName( name );

    cvf::ref<caf::DisplayCoordTransform> transform = displayCoordTransform();

    contourMapInViewCollection()->appendPartsToModel( frameParts.p(), transform.p(), nativeOrOverrideViewer()->mainCamera() );

    frameParts->updateBoundingBoxesRecursive();
    scene->addModel( frameParts.p() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onLoadDataAndUpdate()
{
    updateViewTreeItems( RiaDefines::ItemIn3dView::ALL );

    onUpdateScaleTransform();

    if ( eclipseCase() )
    {
        if ( !eclipseCase()->openReservoirCase() )
        {
            RiaLogging::warning( "Could not open the Eclipse Grid file: \n" + eclipseCase()->gridFileName().toStdString() );
            setEclipseCase( nullptr );
            return;
        }
    }

    // The reservoir case may be null here, either because none was assigned or because opening the grid file above
    // failed and cleared it. This method can be invoked again after such a failure (e.g. RicNewViewFeature calls
    // loadDataAndUpdate once more after the view is added), and the code below dereferences eclipseCase() directly
    // (e.g. dataFilterCollection()). Without a case there is nothing to load, so bail out.
    if ( !eclipseCase() ) return;

    CAF_ASSERT( cellResult() != nullptr );
    cellResult()->loadResult();

    CAF_ASSERT( cellEdgeResult() != nullptr );
    cellEdgeResult()->loadResult();

    faultResultSettings()->customFaultResult()->loadResult();
    fractureColors()->loadDataAndUpdate();

    updateDockWindowVisibility();

    m_propertyFilterCollection()->loadAndInitializePropertyFilters();

    if ( auto* dataFilters = eclipseCase()->dataFilterCollection() )
    {
        dataFilters->loadAndInitializeFilters();
    }

    faultCollection()->synchronizeFaults();

    if ( m_surfaceCollection ) m_surfaceCollection->loadData( m_currentTimeStep );

    scheduleReservoirGridGeometryRegen();
    m_simWellsPartManager->clearGeometryCache();

    synchronizeWellsWithResults();

    // Scale well disks after the wells have been (re)populated by synchronizeWellsWithResults(). Calling this earlier
    // would iterate an empty well list, leaving each well's disk marked invalid so the disks are not drawn on the first
    // display-model build after a project reload (see #14083).
    m_wellCollection->scaleWellDisks();

    synchronizeLocalAnnotationsFromGlobal();

    if ( isVirtualConnectionFactorGeometryVisible() )
    {
        m_virtualPerforationResult->loadData();
    }

    m_wellMeasurementCollection->syncWithChangesInWellMeasurementCollection();

    m_faultReactivationModelCollection->syncTimeSteps();

    scheduleCreateDisplayModelAndRedraw();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* RimEclipseView::userDescriptionField()
{
    return nameConfig()->nameField();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::initAfterRead()
{
    RimGridView::initAfterRead();

    faultResultSettings()->setReservoirView( this );
    cellResult()->setReservoirView( this );
    cellEdgeResult()->setReservoirView( this );

    if ( !m_refinementRegions() )
    {
        m_refinementRegions = new RimRefinementRegionCollection();
    }

    // Re-resolve the data filter source (case or ensemble) now that the view is attached to the tree.
    propagateEclipseCaseToChildObjects();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onUpdateStaticCellColors()
{
    updateStaticCellColors( OVERRIDDEN_CELL_VISIBILITY );
    updateStaticCellColors( ACTIVE );
    updateStaticCellColors( ALL_WELL_CELLS );
    updateStaticCellColors( VISIBLE_WELL_CELLS );
    updateStaticCellColors( VISIBLE_WELL_FENCE_CELLS );
    updateStaticCellColors( VISIBLE_WELL_CELLS_OUTSIDE_RANGE_FILTER );
    updateStaticCellColors( VISIBLE_WELL_FENCE_CELLS_OUTSIDE_RANGE_FILTER );
    updateStaticCellColors( INACTIVE );
    updateStaticCellColors( RANGE_FILTERED );
    updateStaticCellColors( RANGE_FILTERED_WELL_CELLS );
    updateStaticCellColors( RANGE_FILTERED_INACTIVE );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateStaticCellColors( RivCellSetEnum geometryType )
{
    cvf::Color4f color = colorFromCellCategory( geometryType );

    if ( geometryType == PROPERTY_FILTERED || geometryType == PROPERTY_FILTERED_WELL_CELLS )
    {
        // Always use current time step when updating color of property geometry
        m_reservoirGridPartManager->updateCellColor( geometryType, m_currentTimeStep, color );
    }
    else
    {
        // Use static timestep (timestep 0) for geometry with no change between time steps
        m_reservoirGridPartManager->updateCellColor( geometryType, 0, color );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::Color4f RimEclipseView::colorFromCellCategory( RivCellSetEnum geometryType ) const
{
    float        opacity = static_cast<float>( 1 - std::clamp( wellCollection()->wellCellTransparencyLevel(), 0.0, 1.0 ) );
    cvf::Color4f color( cvf::Color3::ORANGE );

    switch ( geometryType )
    {
        case ACTIVE:
            color = cvf::Color4f( cvf::Color3::ORANGE );
            break;
        case ALL_WELL_CELLS:
            color = cvf::Color4f( cvf::Color3f( cvf::Color3::BROWN ), opacity );
            break;
        case VISIBLE_WELL_CELLS:
            color = cvf::Color4f( cvf::Color3f( cvf::Color3::BROWN ), opacity );
            break;
        case VISIBLE_WELL_FENCE_CELLS:
            color = cvf::Color4f( cvf::Color3::ORANGE );
            break;
        case VISIBLE_WELL_CELLS_OUTSIDE_RANGE_FILTER:
            color = cvf::Color4f( cvf::Color3f( cvf::Color3::BROWN ), opacity );
            break;
        case VISIBLE_WELL_FENCE_CELLS_OUTSIDE_RANGE_FILTER:
            color = cvf::Color4f( cvf::Color3::ORANGE );
            break;
        case INACTIVE:
            color = cvf::Color4f( RiaColorTables::undefinedCellColor() );
            break;
        case RANGE_FILTERED:
            color = cvf::Color4f( cvf::Color3::ORANGE );
            break;
        case RANGE_FILTERED_WELL_CELLS:
            color = cvf::Color4f( cvf::Color3f( cvf::Color3::BROWN ), opacity );
            break;
        case RANGE_FILTERED_INACTIVE:
            color = cvf::Color4f( RiaColorTables::undefinedCellColor() );
            break;
    }

    return color;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const
{
    menuBuilder << "RicPasteEclipseViewsFeature";
    menuBuilder << "Separator";
    menuBuilder << "RicNewViewFeature";
    menuBuilder << "Separator";
    menuBuilder << "RicNewStatisticsContourMapFeature";
    menuBuilder << "RicNewContourMapViewFeature";
    menuBuilder << "Separator";
    menuBuilder << "RicCreateGridCrossPlotFeature";
    menuBuilder << "RicCreateSaturationPressurePlotsFeature";
    menuBuilder << "RicNewRefinementRegionFeature";
    menuBuilder << "Separator";
    menuBuilder << "RicCopyReferencesToClipboardFeature";
    menuBuilder.subMenuStart( "Export" );
    menuBuilder << "RicExportSectorModelFeature";
    menuBuilder << "RicExportEclipseInputGridFeature";
    menuBuilder << "RicSaveEclipseResultAsInputPropertyFeature";
    menuBuilder << "RicExportContourMapToTextFeature";
    menuBuilder << "RicExportContourMapToIrapFeature";
    menuBuilder << "RicSaveEclipseInputVisibleCellsFeature";
    menuBuilder.subMenuEnd();
    menuBuilder << "RicAddEclipseInputPropertyFeature";

    RimGridView::appendMenuItems( menuBuilder );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimEclipseView::createAutoName() const
{
    QStringList autoName;

    if ( !nameConfig()->customName().isEmpty() )
    {
        autoName.push_back( nameConfig()->customName() );
    }

    QStringList generatedAutoTags;
    if ( nameConfig()->addCaseName() && ownerCase() )
    {
        generatedAutoTags.push_back( ownerCase()->caseUserDescription() );
    }

    if ( nameConfig()->addProperty() )
    {
        generatedAutoTags.push_back( cellResult()->resultVariable() );
    }

    if ( !generatedAutoTags.empty() )
    {
        autoName.push_back( generatedAutoTags.join( ", " ) );
    }
    return autoName.join( ": " );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onUpdateDisplayModelVisibility()
{
    faultCollection()->updateConnectedEditors();
    m_faultResultSettings->updateConnectedEditors();

    // This is required to update the read-only state of simulation wells
    // when a range filter is manipulated and visible simulation wells might change
    //
    // The visibility is controlled by RimEclipseWell::defineUiTreeOrdering
    // updateConnectedEditors will call recursively on child objects
    wellCollection()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
/// Convenience for quick access to results
//--------------------------------------------------------------------------------------------------
RigCaseCellResultsData* RimEclipseView::currentGridCellResults() const
{
    if ( eclipseCase() )
    {
        return eclipseCase()->results( cellResult()->porosityModel() );
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigActiveCellInfo* RimEclipseView::currentActiveCellInfo() const
{
    if ( eclipseCase() && eclipseCase()->eclipseCaseData() )
    {
        return eclipseCase()->eclipseCaseData()->activeCellInfo( cellResult()->porosityModel() );
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::scheduleGeometryRegen( RivCellSetEnum geometryType )
{
    m_reservoirGridPartManager->scheduleGeometryRegen( geometryType );

    if ( isMasterView() )
    {
        RimViewLinker* viewLinker = assosiatedViewLinker();
        if ( viewLinker )
        {
            viewLinker->scheduleGeometryRegenForDepViews( geometryType );
        }
    }

    clearReservoirCellVisibilities();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::scheduleReservoirGridGeometryRegen()
{
    m_reservoirGridPartManager->clearGeometryCache();
    clearReservoirCellVisibilities();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::scheduleSimWellGeometryRegen()
{
    m_simWellsPartManager->scheduleGeometryRegen();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<size_t> RimEclipseView::indicesToVisibleGrids() const
{
    CAF_ASSERT( gridCollection() );

    return gridCollection()->indicesToVisibleGrids();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::onUpdateLegends()
{
    if ( nativeOrOverrideViewer() )
    {
        if ( !isUsingOverrideViewer() )
        {
            nativeOrOverrideViewer()->removeAllColorLegends();
        }
        else
        {
            std::vector<RimLegendConfig*> legendConfs = legendConfigs();

            for ( auto legendConf : legendConfs )
            {
                nativeOrOverrideViewer()->removeColorLegend( legendConf->titledOverlayFrame() );
            }
        }
    }

    if ( !eclipseCase() || !nativeOrOverrideViewer() || !eclipseCase()->eclipseCaseData() )
    {
        return;
    }

    RigEclipseCaseData* eclipseCaseData = eclipseCase()->eclipseCaseData();
    CAF_ASSERT( eclipseCaseData );

    RigCaseCellResultsData* results = eclipseCaseData->results( cellResult()->porosityModel() );
    CAF_ASSERT( results );

    updateLegendRangesTextAndVisibility( cellResult()->legendConfig(),
                                         cellResult()->ternaryLegendConfig(),
                                         QString( "Cell Results: \n" ),
                                         cellResult(),
                                         m_currentTimeStep );

    if ( faultResultSettings()->showCustomFaultResult() && faultResultSettings()->hasValidCustomResult() )
    {
        updateLegendRangesTextAndVisibility( currentFaultResultColors()->legendConfig(),
                                             currentFaultResultColors()->ternaryLegendConfig(),
                                             QString( "Fault Results: \n" ),
                                             currentFaultResultColors(),
                                             m_currentTimeStep );
    }

    for ( RimIntersectionResultDefinition* sepInterResDef : separateIntersectionResultsCollection()->intersectionResultsDefinitions() )
    {
        sepInterResDef->updateLegendRangesTextAndVisibility( "Intersection Results:\n", nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }

    for ( RimIntersectionResultDefinition* sepInterResDef : separateSurfaceResultsCollection()->intersectionResultsDefinitions() )
    {
        sepInterResDef->updateLegendRangesTextAndVisibility( "Surface Results:\n", nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }

    if ( cellEdgeResult()->legendConfig()->showLegend() )
    {
        if ( cellEdgeResult()->hasResult() )
        {
            {
                double globalMin, globalMax;
                double globalPosClosestToZero, globalNegClosestToZero;
                cellEdgeResult()->minMaxCellEdgeValues( globalMin, globalMax );
                cellEdgeResult()->posNegClosestToZero( globalPosClosestToZero, globalNegClosestToZero );

                cellEdgeResult()->legendConfig()->setClosestToZeroValues( globalPosClosestToZero,
                                                                          globalNegClosestToZero,
                                                                          globalPosClosestToZero,
                                                                          globalNegClosestToZero );
                cellEdgeResult()->legendConfig()->setAutomaticRanges( globalMin, globalMax, globalMin, globalMax );
            }

            cellEdgeResult()->legendConfig()->setTitle( QString( "Edge Results: \n" ) + cellEdgeResult()->resultVariableUiShortName() );
            nativeOrOverrideViewer()->addColorLegendToBottomLeftCorner( cellEdgeResult()->legendConfig()->titledOverlayFrame(),
                                                                        isUsingOverrideViewer() );
        }
        else
        {
            cellEdgeResult()->legendConfig()->setClosestToZeroValues( 0, 0, 0, 0 );
            cellEdgeResult()->legendConfig()->setAutomaticRanges( cvf::UNDEFINED_DOUBLE,
                                                                  cvf::UNDEFINED_DOUBLE,
                                                                  cvf::UNDEFINED_DOUBLE,
                                                                  cvf::UNDEFINED_DOUBLE );
        }
    }

    if ( elementVectorResult()->showResult() )
    {
        elementVectorResult()->updateLegendRangesTextAndVisibility( nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }

    {
        bool hasAnyVisibleFractures = false;
        {
            std::vector<RimFracture*> fractures = RimProject::current()->activeOilField()->descendantsIncludingThisOfType<RimFracture>();
            for ( const auto& f : fractures )
            {
                if ( f->isEnabled() ) hasAnyVisibleFractures = true;
            }
        }

        if ( hasAnyVisibleFractures )
        {
            RimRegularLegendConfig* stimPlanLegend = fractureColors()->activeLegend();
            if ( stimPlanLegend && stimPlanLegend->showLegend() )
            {
                fractureColors()->updateLegendData();

                if ( fractureColors()->isChecked() && stimPlanLegend->titledOverlayFrame() )
                {
                    nativeOrOverrideViewer()->addColorLegendToBottomLeftCorner( stimPlanLegend->titledOverlayFrame(), isUsingOverrideViewer() );
                }
            }
        }
    }

    if ( m_virtualPerforationResult->showConnectionFactors() && m_virtualPerforationResult->legendConfig()->showLegend() )
    {
        updateVirtualConnectionLegendRanges();

        RimRegularLegendConfig* virtLegend = m_virtualPerforationResult->legendConfig();
        virtLegend->setTitle( m_virtualPerforationResult->uiName() );
        nativeOrOverrideViewer()->addColorLegendToBottomLeftCorner( virtLegend->titledOverlayFrame(), isUsingOverrideViewer() );
    }

    if ( m_wellMeasurementCollection->isChecked() )
    {
        for ( RimWellMeasurementInView* wellMeasurement : m_wellMeasurementCollection->measurements() )
        {
            if ( wellMeasurement->isChecked() && wellMeasurement->legendConfig()->showLegend() )
            {
                wellMeasurement->updateLegendRangesTextAndVisibility( nativeOrOverrideViewer(), isUsingOverrideViewer() );
            }
        }
    }

    if ( m_surfaceCollection && m_surfaceCollection->isChecked() )
    {
        m_surfaceCollection->updateLegendRangesTextAndVisibility( nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }

    if ( m_seismicSectionCollection->isChecked() )
    {
        m_seismicSectionCollection->updateLegendRangesTextAndVisibility( nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }

    if ( auto contourMaps = contourMapInViewCollection() )
    {
        contourMaps->updateLegendRangesTextAndVisibility( nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }

    if ( m_streamlineCollection )
    {
        m_streamlineCollection->updateLegendRangesTextAndVisibility( nativeOrOverrideViewer(), isUsingOverrideViewer() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateLegendRangesTextAndVisibility( RimRegularLegendConfig*     legendConfig,
                                                          RimTernaryLegendConfig*     ternaryLegendConfig,
                                                          QString                     legendHeading,
                                                          RimEclipseResultDefinition* eclResultDef,
                                                          int                         timeStepIndex )
{
    eclResultDef->updateRangesForExplicitLegends( legendConfig, ternaryLegendConfig, timeStepIndex );

    if ( eclResultDef->hasResult() && legendConfig->showLegend() )
    {
        eclResultDef->updateLegendTitle( legendConfig, legendHeading );

        nativeOrOverrideViewer()->addColorLegendToBottomLeftCorner( legendConfig->titledOverlayFrame(), isUsingOverrideViewer() );
    }

    if ( RigCaseCellResultsData* cellResultsData = eclResultDef->currentGridCellResults() )
    {
        size_t maxTimeStepCount = cellResultsData->maxTimeStepCount();
        if ( eclResultDef->isTernarySaturationSelected() && maxTimeStepCount > 1 )
        {
            if ( ternaryLegendConfig->showLegend() && ternaryLegendConfig->titledOverlayFrame() )
            {
                ternaryLegendConfig->setTitle( legendHeading );
                nativeOrOverrideViewer()->addColorLegendToBottomLeftCorner( ternaryLegendConfig->titledOverlayFrame(),
                                                                            isUsingOverrideViewer() );
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::setEclipseCase( RimEclipseCase* reservoir )
{
    // TODO: How should we manage the view settings? See storeCurrentAndApplyNewCameraPosition()

    m_eclipseCase = reservoir;

    propagateEclipseCaseToChildObjects();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipseCase* RimEclipseView::eclipseCase() const
{
    return m_eclipseCase;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::setEclipseCaseProvider( std::function<std::vector<RimEclipseCase*>()> provider )
{
    m_eclipseCaseProvider = provider;
}

//--------------------------------------------------------------------------------------------------
//
/*
    wells vs wellres
    For all wellres
        find well
            if no well, create new
        connect well and wellres
    for all wells not connected
        Delete ?

*/
//--------------------------------------------------------------------------------------------------
void RimEclipseView::synchronizeWellsWithResults()
{
    if ( !( eclipseCase() && eclipseCase()->eclipseCaseData() ) ) return;

    cvf::Collection<RigSimWellData> wellResults = eclipseCase()->eclipseCaseData()->wellResults();

    std::vector<caf::PdmPointer<RimSimWellInView>> newWells;

    // Clear the possible well results data present
    for ( size_t wIdx = 0; wIdx < wellCollection()->wells().size(); ++wIdx )
    {
        RimSimWellInView* well = wellCollection()->wells()[wIdx];
        well->setSimWellData( nullptr, -1 );
    }

    bool isAnyWellCreated = false;

    // Find corresponding well from well result, or create a new

    for ( size_t wIdx = 0; wIdx < wellResults.size(); ++wIdx )
    {
        RimSimWellInView* well = wellCollection()->findWell( wellResults[wIdx]->m_wellName );

        if ( !well )
        {
            well       = new RimSimWellInView;
            well->name = wellResults[wIdx]->m_wellName;

            isAnyWellCreated = true;
        }
        newWells.push_back( well );

        well->setSimWellData( wellResults[wIdx].p(), wIdx );
    }

    // Delete all wells that does not have a result

    for ( size_t wIdx = 0; wIdx < wellCollection()->wells().size(); ++wIdx )
    {
        RimSimWellInView* well        = wellCollection()->wells()[wIdx];
        RigSimWellData*   simWellData = well->simWellData();
        if ( simWellData == nullptr )
        {
            delete well;
        }
    }
    wellCollection()->wells().clearWithoutDelete();

    // Set the new wells into the field.
    wellCollection()->wells().insert( 0, newWells );

    // Make sure all the wells have their reservoirView ptr setup correctly
    wellCollection()->setReservoirView( this );

    // Sort wells before assigning colors, as the colors are distributed based on sorting
    wellCollection()->sortWellsByName();

    if ( isAnyWellCreated )
    {
        wellCollection()->assignDefaultWellColors();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RimEclipseView::additionalResultsForResultInfo() const
{
    return m_additionalResultsForResultInfo()->additionalResultAddresses();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::map<QString, std::vector<caf::PdmFieldHandle*>> RimEclipseView::quickAccessFields()
{
    std::map<QString, std::vector<caf::PdmFieldHandle*>> fields;
    fields[""].push_back( &m_eclipseCase );

    return fields;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimStreamlineInViewCollection* RimEclipseView::streamlineCollection() const
{
    return m_streamlineCollection;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RivReservoirViewPartMgr* RimEclipseView::reservoirGridPartManager() const
{
    return m_reservoirGridPartManager.p();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RivReservoirViewPartMgr* RimEclipseView::reservoirGridPartManager()
{
    return m_reservoirGridPartManager.p();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::calculateVisibleWellCellsIncFence( cvf::UByteArray* visibleCells, RigGridBase* grid )
{
    CAF_ASSERT( visibleCells != nullptr );

    // Initialize the return array
    if ( visibleCells->size() != grid->cellCount() )
    {
        visibleCells->resize( grid->cellCount() );
    }
    visibleCells->setAll( false );

    const RigActiveCellInfo* activeCellInfo = currentActiveCellInfo();

    CAF_ASSERT( activeCellInfo );

    // Loop over the wells and find their contribution
    for ( size_t wIdx = 0; wIdx < wellCollection()->wells().size(); ++wIdx )
    {
        RimSimWellInView* well = wellCollection()->wells()[wIdx];
        if ( well->isWellCellsVisible() )
        {
            RigSimWellData* simWellData = well->simWellData();
            if ( !simWellData ) continue;

            const std::vector<RigWellResultFrame>& wellResFrames = simWellData->m_wellCellsTimeSteps;
            for ( const auto& frame : wellResFrames )
            {
                // Add all the cells from the branches
                for ( const auto& segment : frame.wellResultBranches() )
                {
                    for ( const auto& cell : segment.branchResultPoints() )
                    {
                        if ( cell.gridIndex() == grid->gridIndex() )
                        {
                            if ( !cell.isCell() )
                            {
                                continue;
                            }

                            size_t gridCellIndex             = cell.cellIndex();
                            ( *visibleCells )[gridCellIndex] = true;

                            // Calculate well fence cells
                            if ( well->showWellCellFence() )
                            {
                                size_t i, j, k;
                                if ( !grid->ijkFromCellIndex( gridCellIndex, &i, &j, &k ) ) continue;

                                size_t* pI                      = &i;
                                size_t* pJ                      = &j;
                                size_t* pK                      = &k;
                                size_t  cellCountFenceDirection = 0;
                                size_t  fIdx                    = 0;

                                if ( wellCollection()->wellCellFenceType == RimSimWellInViewCollection::K_DIRECTION )
                                {
                                    cellCountFenceDirection = grid->cellCountK();
                                    pK                      = &fIdx;
                                }
                                else if ( wellCollection()->wellCellFenceType == RimSimWellInViewCollection::J_DIRECTION )
                                {
                                    cellCountFenceDirection = grid->cellCountJ();
                                    pJ                      = &fIdx;
                                }
                                else if ( wellCollection()->wellCellFenceType == RimSimWellInViewCollection::I_DIRECTION )
                                {
                                    cellCountFenceDirection = grid->cellCountI();
                                    pI                      = &fIdx;
                                }

                                for ( fIdx = 0; fIdx < cellCountFenceDirection; ++fIdx )
                                {
                                    size_t fenceCellIndex     = grid->cellIndexFromIJK( *pI, *pJ, *pK );
                                    size_t reservoirCellIndex = grid->reservoirCellIndex( fenceCellIndex );

                                    if ( activeCellInfo && activeCellInfo->isActive( ReservoirCellIndex( reservoirCellIndex ) ) )
                                    {
                                        ( *visibleCells )[fenceCellIndex] = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateDisplayModelForWellResults()
{
    m_reservoirGridPartManager->clearGeometryCache();
    m_simWellsPartManager->clearGeometryCache();

    synchronizeWellsWithResults();

    onCreateDisplayModel();
    updateDisplayModelVisibility();

    if ( nativeOrOverrideViewer() )
    {
        nativeOrOverrideViewer()->animationControl()->setCurrentFrame( m_currentTimeStep );
    }

    if ( auto mainWindow = RiuMainWindow::instance() )
    {
        mainWindow->refreshAnimationActions();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::calculateCompletionTypeAndRedrawIfRequired()
{
    bool isDependingOnCompletionType = false;

    if ( cellResult()->isCompletionTypeSelected() )
    {
        isDependingOnCompletionType = true;
    }

    if ( cellEdgeResult()->hasResult() )
    {
        std::vector<RimCellEdgeMetaData> metaData;
        cellEdgeResult()->cellEdgeMetaData( &metaData );
        for ( const auto& cellEdgeMeta : metaData )
        {
            if ( cellEdgeMeta.m_resultVariable == RiaResultNames::completionTypeResultName() )
            {
                isDependingOnCompletionType = true;
            }
        }
    }

    if ( currentFaultResultColors() && currentFaultResultColors()->isCompletionTypeSelected() )
    {
        isDependingOnCompletionType = true;
    }

    for ( const auto& propFilter : m_propertyFilterCollection()->propertyFilters() )
    {
        if ( propFilter->isActive() && propFilter->resultDefinition()->resultVariable() == RiaResultNames::completionTypeResultName() )
        {
            isDependingOnCompletionType = true;
        }
    }

    if ( isDependingOnCompletionType )
    {
        loadDataAndUpdate();

        std::vector<RimExtrudedCurveIntersection*> intersections = m_intersectionCollection->intersections();
        for ( auto intersection : intersections )
        {
            if ( intersection && intersection->correspondingIntersectionView() )
            {
                intersection->correspondingIntersectionView()->scheduleCreateDisplayModelAndRedraw();
            }
        }
    }

    for ( const auto& propFilter : m_propertyFilterCollection()->propertyFilters() )
    {
        if ( propFilter->isActive() && propFilter->resultDefinition()->resultVariable() == RiaResultNames::completionTypeResultName() )
        {
            propFilter->updateConnectedEditors();
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::isVirtualConnectionFactorGeometryVisible() const
{
    if ( !m_showWindow() ) return false;

    if ( !m_virtualPerforationResult->showConnectionFactors() ) return false;

    // TODO: Consider check if no well paths are visible

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::isMainGridVisible() const
{
    auto indicesToVisibleGrids = m_gridCollection->indicesToVisibleGrids();
    bool isMainGridVisible     = std::find( indicesToVisibleGrids.begin(), indicesToVisibleGrids.end(), 0 ) != indicesToVisibleGrids.end();

    if ( !isMainGridVisible ) return false;

    return m_gridCollection->isActive();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<RivCellSetEnum>& RimEclipseView::visibleGridParts() const
{
    return m_visibleGridParts;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    // Only show case option when not under a case in the project tree.
    if ( !firstAncestorOrThisOfType<RimEclipseCase>() )
    {
        caf::PdmUiGroup* dataSourceGroup = uiOrdering.addNewGroup( "Data Source" );

        dataSourceGroup->add( &m_eclipseCase );
        dataSourceGroup->add( &m_caseChangeBehaviour );
    }

    Rim3dView::defineUiOrdering( uiConfigName, uiOrdering );

    caf::PdmUiGroup* cellGroup = uiOrdering.addNewGroup( "Cell Visibility" );
    cellGroup->add( &m_showInactiveCells );
    cellGroup->add( &m_showInvalidCells );

    caf::PdmUiGroup* nameGroup = uiOrdering.addNewGroup( "View Name" );
    nameConfig()->uiOrdering( uiConfigName, *nameGroup );

    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName /*= ""*/ )
{
    uiTreeOrdering.add( m_overlayInfoConfig() );
    uiTreeOrdering.add( m_gridCollection() );
    if ( m_refinementRegions() && m_refinementRegions()->shouldBeVisibleInTree() ) uiTreeOrdering.add( m_refinementRegions() );
    uiTreeOrdering.add( cellResult() );
    uiTreeOrdering.add( cellEdgeResult() );
    uiTreeOrdering.add( m_filterInViewCollection() );

    uiTreeOrdering.add( elementVectorResult() );
    if ( m_streamlineCollection->shouldBeAvailable() ) uiTreeOrdering.add( &m_streamlineCollection );

    addRequiredUiTreeObjects( uiTreeOrdering );

    uiTreeOrdering.add( wellCollection() );

    {
        std::vector<RimFracture*> fractures = m_wellCollection->descendantsIncludingThisOfType<RimFracture>();

        auto otherFractures = wellPathCollection()->descendantsIncludingThisOfType<RimFracture>();
        fractures.insert( fractures.end(), otherFractures.begin(), otherFractures.end() );

        if ( !fractures.empty() )
        {
            uiTreeOrdering.add( fractureColors() );
        }
    }

    uiTreeOrdering.add( faultCollection() );

    if ( faultReactivationModelCollection()->shouldBeVisibleInTree() ) uiTreeOrdering.add( faultReactivationModelCollection() );

    uiTreeOrdering.add( intersectionCollection() );
    uiTreeOrdering.add( m_polygonInViewCollection );

    if ( surfaceInViewCollection() ) uiTreeOrdering.add( surfaceInViewCollection() );
    if ( contourMapInViewCollection() ) uiTreeOrdering.add( contourMapInViewCollection() );
    if ( seismicSectionCollection()->shouldBeVisibleInTree() ) uiTreeOrdering.add( seismicSectionCollection() );

    uiTreeOrdering.add( annotationCollection() );

    uiTreeOrdering.skipRemainingChildren( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::set<RivCellSetEnum> RimEclipseView::allVisibleFaultGeometryTypes() const
{
    std::set<RivCellSetEnum> faultGeoTypes;
    faultGeoTypes.insert( m_visibleGridParts.begin(), m_visibleGridParts.end() );

    if ( !faultCollection()->shouldApplyCellFiltersToFaults() )
    {
        faultGeoTypes.insert( ACTIVE );
        faultGeoTypes.insert( ALL_WELL_CELLS );

        if ( showInactiveCells() )
        {
            faultGeoTypes.insert( INACTIVE );
        }
    }

    return faultGeoTypes;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimEclipseView::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    if ( fieldNeedingOptions == &m_eclipseCase )
    {
        QList<caf::PdmOptionItemInfo> options;

        // Use callback if provided, otherwise use global case list
        std::vector<RimEclipseCase*> availableCases;
        if ( m_eclipseCaseProvider )
        {
            availableCases = m_eclipseCaseProvider();
        }
        else
        {
            availableCases = RimEclipseCaseTools::allEclipseGridCases();
        }

        for ( auto eclCase : availableCases )
        {
            options.push_back( caf::PdmOptionItemInfo( eclCase->caseUserDescription(), eclCase, false, eclCase->uiIconProvider() ) );
        }

        return options;
    }

    return RimGridView::calculateValueOptions( fieldNeedingOptions );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateFaultColors()
{
    std::set<RivCellSetEnum> faultGeometriesToRecolor = allVisibleFaultGeometryTypes();

    RimEclipseCellColors* faultResultColors = currentFaultResultColors();

    for ( RivCellSetEnum cellSetType : faultGeometriesToRecolor )
    {
        if ( cellEdgeResult()->hasResult() )
        {
            m_reservoirGridPartManager->updateFaultCellEdgeResultColor( cellSetType, m_currentTimeStep, faultResultColors, cellEdgeResult() );
        }
        else
        {
            m_reservoirGridPartManager->updateFaultColors( cellSetType, m_currentTimeStep, faultResultColors );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::isTimeStepDependentDataVisible() const
{
    if ( cellResult()->hasDynamicResult() ) return true;

    if ( hasActiveDynamicPropertyOrDataFilters() ) return true;

    if ( wellCollection()->hasVisibleWellPipes() ) return true;

    if ( cellResult()->isTernarySaturationSelected() ) return true;

    if ( faultResultSettings()->showCustomFaultResult() )
    {
        if ( faultResultSettings()->customFaultResult()->hasDynamicResult() ) return true;

        if ( faultResultSettings()->customFaultResult()->isTernarySaturationSelected() ) return true;
    }

    if ( intersectionCollection()->hasAnyActiveSeparateResults() )
    {
        return true;
    }

    if ( surfaceInViewCollection() && surfaceInViewCollection()->hasAnyActiveSeparateResults() )
    {
        return true;
    }

    if ( wellPathCollection() && wellPathCollection()->anyWellsContainingPerforationIntervals() ) return true;

    if ( hasVisibleTimeStepDependent3dWellLogCurves() ) return true;

    if ( wellPathCollection() && wellCollection()->isWellDisksVisible() ) return true;

    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipseCellColors* RimEclipseView::currentFaultResultColors()
{
    RimEclipseCellColors* faultResultColors = cellResult();

    if ( faultResultSettings()->showCustomFaultResult() )
    {
        faultResultColors = faultResultSettings()->customFaultResult();
    }

    return faultResultColors;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateVirtualConnectionLegendRanges()
{
    if ( !eclipseCase() ) return;

    const RigVirtualPerforationTransmissibilities* virtualTransmissibilities =
        eclipseCase()->computeAndGetVirtualPerforationTransmissibilities();
    if ( virtualTransmissibilities )
    {
        double minValue         = HUGE_VAL;
        double maxValue         = -HUGE_VAL;
        double posClosestToZero = HUGE_VAL;
        double negClosestToZero = -HUGE_VAL;

        virtualTransmissibilities->computeMinMax( &minValue, &maxValue, &posClosestToZero, &negClosestToZero );

        RimRegularLegendConfig* legendConfig = virtualPerforationResult()->legendConfig();

        legendConfig->setAutomaticRanges( minValue, maxValue, minValue, maxValue );
        legendConfig->setClosestToZeroValues( posClosestToZero, negClosestToZero, posClosestToZero, negClosestToZero );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::Transform* RimEclipseView::scaleTransform()
{
    return m_reservoirGridPartManager->scaleTransform();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCase* RimEclipseView::ownerCase() const
{
    return eclipseCase();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigMainGrid* RimEclipseView::mainGrid() const
{
    if ( eclipseCase() && eclipseCase()->eclipseCaseData() )
    {
        return eclipseCase()->eclipseCaseData()->mainGrid();
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipsePropertyFilterCollection* RimEclipseView::eclipsePropertyFilterCollection()
{
    if ( m_overridePropertyFilterCollection )
    {
        return m_overridePropertyFilterCollection;
    }
    else
    {
        return m_propertyFilterCollection;
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RimEclipsePropertyFilterCollection* RimEclipseView::eclipsePropertyFilterCollection() const
{
    if ( m_overridePropertyFilterCollection )
    {
        return m_overridePropertyFilterCollection;
    }
    else
    {
        return m_propertyFilterCollection;
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimDataFilterInViewCollection* RimEclipseView::dataFiltersInView() const
{
    return m_dataFiltersInView();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::hasActivePropertyOrDataFilters() const
{
    if ( eclipsePropertyFilterCollection()->hasActiveFilters() ) return true;
    if ( m_dataFiltersInView() && m_dataFiltersInView()->hasActiveFilters() ) return true;
    return false;
}

//--------------------------------------------------------------------------------------------------
/// Used to invalidate per-time-step caches: true if any active filter (view-level or case-level)
/// depends on a dynamic Eclipse result. Mirrors the logic in
/// RimEclipsePropertyFilterCollection::hasActiveDynamicFilters and RimCombinedFilter's recursive
/// helper, but extended to traverse case-level wrappers as well.
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::hasActiveDynamicPropertyOrDataFilters() const
{
    if ( eclipsePropertyFilterCollection()->hasActiveDynamicFilters() ) return true;

    if ( m_dataFiltersInView() )
    {
        for ( RimDataFilterInView* wrapper : m_dataFiltersInView()->activeWrappers() )
        {
            RimCellFilter* src = wrapper ? wrapper->sourceFilter() : nullptr;
            if ( src && src->isDynamic() ) return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::setOverridePropertyFilterCollection( RimEclipsePropertyFilterCollection* pfc )
{
    m_overridePropertyFilterCollection = pfc;
    if ( m_overridePropertyFilterCollection != nullptr )
    {
        m_propertyFilterCollection->isActive = m_overridePropertyFilterCollection->isActive;
    }
    uiCapability()->updateConnectedEditors();
    scheduleGeometryRegen( PROPERTY_FILTERED );
    scheduleCreateDisplayModelAndRedraw();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::calculateCurrentTotalCellVisibility( cvf::UByteArray* totalVisibility, int timeStep )
{
    if ( !mainGrid() ) return;

    size_t cellCount = mainGrid()->totalCellCount();

    totalVisibility->resize( cellCount );
    totalVisibility->setAll( false );

    std::vector<size_t> gridIndices = indicesToVisibleGrids();

    for ( auto gridIdx : gridIndices )
    {
        RigGridBase* grid          = eclipseCase()->eclipseCaseData()->grid( gridIdx );
        int          gridCellCount = static_cast<int>( grid->cellCount() );

        for ( size_t gpIdx = 0; gpIdx < m_visibleGridParts.size(); ++gpIdx )
        {
            const cvf::UByteArray* visibility = m_reservoirGridPartManager->cellVisibility( m_visibleGridParts[gpIdx], gridIdx, timeStep );

            for ( int lcIdx = 0; lcIdx < gridCellCount; ++lcIdx )
            {
                ( *totalVisibility )[grid->reservoirCellIndex( lcIdx )] |= ( *visibility )[lcIdx];
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::calculateCellVisibility( cvf::UByteArray* visibility, std::vector<RivCellSetEnum> geomTypes, int timeStep )
{
    if ( !mainGrid() ) return;

    size_t cellCount = mainGrid()->totalCellCount();

    visibility->resize( cellCount );
    visibility->setAll( false );

    std::vector<size_t> gridIndices = indicesToVisibleGrids();

    const auto gridCount = eclipseCase()->eclipseCaseData()->gridCount();

    for ( size_t gridIdx = 0; gridIdx < gridCount; gridIdx++ )
    {
        RigGridBase* grid          = eclipseCase()->eclipseCaseData()->grid( gridIdx );
        int          gridCellCount = static_cast<int>( grid->cellCount() );

        for ( auto vizType : geomTypes )
        {
            const cvf::UByteArray* gridVisibility = m_reservoirGridPartManager->cellVisibility( vizType, gridIdx, timeStep );

            for ( int lcIdx = 0; lcIdx < gridCellCount; ++lcIdx )
            {
                ( *visibility )[grid->reservoirCellIndex( lcIdx )] |= ( *gridVisibility )[lcIdx];
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimLegendConfig*> RimEclipseView::legendConfigs() const
{
    std::vector<RimLegendConfig*> absLegends;

    absLegends.push_back( cellResult()->legendConfig() );
    absLegends.push_back( cellResult()->ternaryLegendConfig() );
    absLegends.push_back( faultResultSettings()->customFaultResult()->legendConfig() );
    absLegends.push_back( faultResultSettings()->customFaultResult()->ternaryLegendConfig() );
    absLegends.push_back( cellEdgeResult()->legendConfig() );
    absLegends.push_back( fractureColors()->activeLegend() );
    absLegends.push_back( virtualPerforationResult()->legendConfig() );

    for ( RimIntersectionResultDefinition* sepInterResDef : separateIntersectionResultsCollection()->intersectionResultsDefinitions() )
    {
        absLegends.push_back( sepInterResDef->regularLegendConfig() );
        absLegends.push_back( sepInterResDef->ternaryLegendConfig() );
    }

    for ( RimIntersectionResultDefinition* sepInterResDef : separateSurfaceResultsCollection()->intersectionResultsDefinitions() )
    {
        absLegends.push_back( sepInterResDef->regularLegendConfig() );
        absLegends.push_back( sepInterResDef->ternaryLegendConfig() );
    }

    for ( RimWellMeasurementInView* wellMeasurement : m_wellMeasurementCollection->measurements() )
    {
        absLegends.push_back( wellMeasurement->legendConfig() );
    }

    if ( surfaceInViewCollection() )
    {
        for ( auto legendConfig : surfaceInViewCollection()->legendConfigs() )
        {
            absLegends.push_back( legendConfig );
        }
    }

    if ( auto contourMaps = contourMapInViewCollection() )
    {
        for ( auto legendConfig : contourMaps->legendConfigs() )
        {
            absLegends.push_back( legendConfig );
        }
    }

    for ( auto section : seismicSectionCollection()->seismicSections() )
    {
        absLegends.push_back( section->legendConfig() );
    }

    absLegends.erase( std::remove( absLegends.begin(), absLegends.end(), nullptr ), absLegends.end() );

    return absLegends;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::isShowingActiveCellsOnly()
{
    return !m_showInactiveCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::updateIconStateForFilterCollections()
{
    m_cellFilterCollection()->updateIconState();
    m_cellFilterCollection()->uiCapability()->updateConnectedEditors();

    // NB - notice that it is the filter collection managed by this view that the icon update applies to
    m_propertyFilterCollection()->updateIconState();
    m_propertyFilterCollection()->uiCapability()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimEclipseView::defineAxisLabels( cvf::String* xLabel, cvf::String* yLabel, cvf::String* zLabel )
{
    CAF_ASSERT( xLabel && yLabel && zLabel );

    *xLabel = "E(x)";
    *yLabel = "N(y)";
    *zLabel = "Z";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::isUsingFormationNames() const
{
    if ( cellResult()->resultType() == RiaDefines::ResultCatType::FORMATION_NAMES ) return true;

    if ( faultResultSettings()->customFaultResult()->resultType() == RiaDefines::ResultCatType::ALLAN_DIAGRAMS )
    {
        return true;
    }

    return eclipsePropertyFilterCollection()->isUsingFormationNames();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::showInvalidCells() const
{
    return m_showInvalidCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimEclipseView::showInactiveCells() const
{
    return m_showInactiveCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RimPropertyFilterCollection* RimEclipseView::propertyFilterCollection() const
{
    return eclipsePropertyFilterCollection();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimEclipseView::activeFiltersDisplayText() const
{
    if ( m_filterInViewCollection() ) return m_filterInViewCollection()->activeFiltersDisplayText();

    return RimGridView::activeFiltersDisplayText();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimPropertyFilterCollection* RimEclipseView::nativePropertyFilterCollection()
{
    return m_propertyFilterCollection();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimFilterInViewCollection* RimEclipseView::filterInViewCollection() const
{
    return m_filterInViewCollection();
}
