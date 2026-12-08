/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "gtest/gtest.h"

#include "RiaDefines.h"
#include "RiaLogging.h"
#include "RiaTestDataDirectory.h"

#include "ContourMap/RigContourMapCalculator.h"
#include "ContourMap/RigContourMapGrid.h"
#include "ContourMap/RigEclipseContourMapProjection.h"
#include "RifReaderInterface.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"

#include "ContourMap/RimStatisticsContourMap.h"
#include "ContourMap/RimStatisticsContourMapView.h"
#include "RiaResultNames.h"
#include "RimCellRangeFilter.h"
#include "RimDataFilterCollection.h"
#include "RimEclipsePropertyFilter.h"
#include "RimEclipseResultAddress.h"
#include "RimEclipseResultCase.h"
#include "RimEclipseResultDefinition.h"
#include "RimGridCalculation.h"
#include "RimGridCalculationCollection.h"
#include "RimGridCalculationVariable.h"
#include "RimProject.h"
#include "RimReservoirGridEnsemble.h"

#include "cafPdmChildField.h"
#include "cafPdmDefaultObjectFactory.h"
#include "cafPdmField.h"
#include "cafPdmPtrField.h"
#include "cafPdmXmlObjectHandle.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <cmath>
#include <memory>

namespace
{
using GridModeType   = RimReservoirGridEnsembleBase::GridModeType;
using GridImportMode = RimStatisticsContourMap::GridImportMode;

RimEclipseResultCase* openBruggeRealization( const QString& realizationFolder, const QString& fileName )
{
    QDir baseFolder( TEST_MODEL_DIR );
    if ( !baseFolder.cd( QString( "Case_with_10_timesteps/%1" ).arg( realizationFolder ) ) ) return nullptr;

    QString filePath = baseFolder.absoluteFilePath( fileName );
    if ( !QFile::exists( filePath ) ) return nullptr;

    auto eclipseCase = std::make_unique<RimEclipseResultCase>();
    eclipseCase->setCaseInfo( realizationFolder, filePath );
    if ( !eclipseCase->openEclipseGridFile() ) return nullptr;

    return eclipseCase.release();
}

std::unique_ptr<RimReservoirGridEnsemble> createBruggeEnsemble( GridModeType gridMode )
{
    auto ensemble = std::make_unique<RimReservoirGridEnsemble>();

    for ( const auto& [folder, fileName] : std::vector<std::pair<QString, QString>>{ { "Real0", "BRUGGE_0000.EGRID" },
                                                                                     { "Real10", "BRUGGE_0010.EGRID" },
                                                                                     { "Real30", "BRUGGE_0030.EGRID" },
                                                                                     { "Real40", "BRUGGE_0040.EGRID" } } )
    {
        auto* eclipseCase = openBruggeRealization( folder, fileName );
        if ( !eclipseCase ) return nullptr;
        ensemble->addCase( eclipseCase );
    }

    auto* autoDetectField = dynamic_cast<caf::PdmField<bool>*>( ensemble->findField( "AutoDetectGridType" ) );
    auto* gridModeField   = dynamic_cast<caf::PdmField<caf::AppEnum<GridModeType>>*>( ensemble->findField( "GridMode" ) );
    if ( !autoDetectField || !gridModeField ) return nullptr;

    autoDetectField->setValue( false );
    gridModeField->setValue( gridMode );

    return ensemble;
}

// "synthetic_ensemble_with_dynamic_filter" has unified .UNRST restart files (unlike Case_with_10_timesteps,
// which uses the legacy per-step .X#### format). Computing statistics forces the OPM_COMMON grid reader,
// which only supports unified restart files, so a dynamic (e.g. SWAT) filter needs this fixture instead.
// Real1-3 have their PORO and SWAT values scaled by a distinct per-realization factor relative to Real0,
// so the ensemble also exercises real inter-realization variability, not just identical copies.
template <typename CaseType = RimEclipseResultCase>
std::unique_ptr<RimReservoirGridEnsemble>
    createSyntheticDynamicFilterEnsemble( const QString& ensembleFolder = QString( TEST_MODEL_DIR ) +
                                                                          "/synthetic_ensemble_with_dynamic_filter" )
{
    auto ensemble = std::make_unique<RimReservoirGridEnsemble>();

    QDir baseFolder( ensembleFolder );
    if ( !baseFolder.exists() ) return nullptr;

    for ( const auto& folder : { "Real0", "Real1", "Real2", "Real3" } )
    {
        QDir realizationFolder( baseFolder );
        if ( !realizationFolder.cd( folder ) ) return nullptr;

        QString filePath = realizationFolder.absoluteFilePath( "SYNTH.EGRID" );
        if ( !QFile::exists( filePath ) ) return nullptr;

        auto eclipseCase = std::make_unique<CaseType>();
        eclipseCase->setCaseInfo( folder, filePath );
        if ( !eclipseCase->openEclipseGridFile() ) return nullptr;

        ensemble->addCase( eclipseCase.release() );
    }

    auto* autoDetectField = dynamic_cast<caf::PdmField<bool>*>( ensemble->findField( "AutoDetectGridType" ) );
    auto* gridModeField   = dynamic_cast<caf::PdmField<caf::AppEnum<GridModeType>>*>( ensemble->findField( "GridMode" ) );
    if ( !autoDetectField || !gridModeField ) return nullptr;

    autoDetectField->setValue( false );
    gridModeField->setValue( GridModeType::SHARED_GRID );

    return ensemble;
}

RimStatisticsContourMap* addPoroContourMap( RimReservoirGridEnsemble* ensemble, GridImportMode importMode )
{
    auto* map = new RimStatisticsContourMap;
    ensemble->addStatisticsContourMap( map );
    map->setEclipseCase( ensemble->cases().front() );
    map->setGridImportMode( importMode );

    auto* aggregationField =
        dynamic_cast<caf::PdmField<caf::AppEnum<RigContourMapCalculator::ResultAggregationType>>*>( map->findField( "ResultAggregation" ) );
    auto* resultDefinitionField = dynamic_cast<caf::PdmChildField<RimEclipseResultDefinition*>*>( map->findField( "ResultDefinition" ) );
    if ( !aggregationField || !resultDefinitionField ) return nullptr;

    aggregationField->setValue( RigContourMapCalculator::MEAN );
    ( *resultDefinitionField )()->setResultType( RiaDefines::ResultCatType::STATIC_NATIVE );
    ( *resultDefinitionField )()->setResultVariable( "PORO" );

    return map;
}

void setDataFilter( RimStatisticsContourMap* map, RimCellFilter* filter )
{
    auto* dataFilterField = dynamic_cast<caf::PdmPtrField<RimCellFilter*>*>( map->findField( "DataFilter" ) );
    ASSERT_TRUE( dataFilterField != nullptr );
    dataFilterField->setValue( filter );
}

// Filter including the top K layer of the grid only
RimCellRangeFilter* addTopLayerFilter( RimReservoirGridEnsemble* ensemble )
{
    const RigMainGrid* mainGrid = ensemble->cases().front()->eclipseCaseData()->mainGrid();

    auto* rangeFilter        = ensemble->dataFilterCollection()->addNewRangeFilter();
    rangeFilter->startIndexI = 1;
    rangeFilter->startIndexJ = 1;
    rangeFilter->startIndexK = 1;
    rangeFilter->cellCountI  = static_cast<int>( mainGrid->cellCountI() );
    rangeFilter->cellCountJ  = static_cast<int>( mainGrid->cellCountJ() );
    rangeFilter->cellCountK  = 1;

    return rangeFilter;
}

size_t countValidValues( const std::vector<double>& values )
{
    return std::count_if( values.begin(), values.end(), []( double v ) { return std::isfinite( v ); } );
}

size_t countDifferentValues( const std::vector<double>& lhs, const std::vector<double>& rhs )
{
    size_t differentCount = 0;
    for ( size_t i = 0; i < lhs.size(); i++ )
    {
        const bool lhsValid = std::isfinite( lhs[i] );
        const bool rhsValid = std::isfinite( rhs[i] );
        if ( lhsValid != rhsValid || ( lhsValid && std::abs( lhs[i] - rhs[i] ) > 1.0e-9 ) ) differentCount++;
    }
    return differentCount;
}

//--------------------------------------------------------------------------------------------------
/// Compute the mean PORO contour map with and without a top layer data filter, and verify that the
/// filter changes the result
//--------------------------------------------------------------------------------------------------
std::vector<double> verifyDataFilterIsApplied( GridModeType gridMode, GridImportMode importMode )
{
    auto ensemble = createBruggeEnsemble( gridMode );
    if ( !ensemble ) ADD_FAILURE() << "Failed to create Brugge ensemble";
    if ( !ensemble ) return {};

    auto* map = addPoroContourMap( ensemble.get(), importMode );
    if ( !map ) ADD_FAILURE() << "Failed to create contour map";
    if ( !map ) return {};

    RimStatisticsContourMap::computeStatisticsForMaps( { map } );
    const auto unfiltered = map->result( 0, RiaDefines::StatisticsType::MEAN );
    EXPECT_GT( countValidValues( unfiltered ), 0u );

    setDataFilter( map, addTopLayerFilter( ensemble.get() ) );
    RimStatisticsContourMap::computeStatisticsForMaps( { map } );
    const auto filtered = map->result( 0, RiaDefines::StatisticsType::MEAN );

    EXPECT_EQ( unfiltered.size(), filtered.size() );
    if ( unfiltered.size() != filtered.size() ) return {};

    EXPECT_GT( countValidValues( filtered ), 0u );
    EXPECT_GT( countDifferentValues( unfiltered, filtered ), 0u );

    // An EXCLUDE filter of the same layer must give yet another result
    auto* excludeFilter = addTopLayerFilter( ensemble.get() );
    excludeFilter->setFilterMode( RimCellFilter::EXCLUDE );
    setDataFilter( map, excludeFilter );
    RimStatisticsContourMap::computeStatisticsForMaps( { map } );
    const auto excluded = map->result( 0, RiaDefines::StatisticsType::MEAN );

    EXPECT_GT( countDifferentValues( filtered, excluded ), 0u );

    return filtered;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, DataFilterSharedGrid )
{
    verifyDataFilterIsApplied( GridModeType::SHARED_GRID, GridImportMode::SHARED_GRID );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, DataFilterIndividualGridImport )
{
    verifyDataFilterIsApplied( GridModeType::SHARED_GRID, GridImportMode::INDIVIDUAL_GRIDS );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, DataFilterIndividualGridEnsemble )
{
    verifyDataFilterIsApplied( GridModeType::INDIVIDUAL_GRIDS, GridImportMode::SHARED_GRID );
}

//--------------------------------------------------------------------------------------------------
/// The Brugge realizations have identical grids, so the shared and individual grid code paths must
/// give the same filtered result
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, DataFilterSharedAndIndividualGridsAgree )
{
    const auto shared     = verifyDataFilterIsApplied( GridModeType::SHARED_GRID, GridImportMode::SHARED_GRID );
    const auto individual = verifyDataFilterIsApplied( GridModeType::INDIVIDUAL_GRIDS, GridImportMode::INDIVIDUAL_GRIDS );

    ASSERT_FALSE( shared.empty() );
    ASSERT_EQ( shared.size(), individual.size() );
    EXPECT_EQ( 0u, countDifferentValues( shared, individual ) );
}

//--------------------------------------------------------------------------------------------------
/// An active data filter must be shown as overlay text in the contour map view (top left corner),
/// similar to the cell/property filter label shown in a regular 3d view.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, ActiveDataFilterIsShownInViewOverlayText )
{
    auto ensemble = createBruggeEnsemble( GridModeType::SHARED_GRID );
    ASSERT_TRUE( ensemble != nullptr );

    auto* map = addPoroContourMap( ensemble.get(), GridImportMode::SHARED_GRID );
    ASSERT_TRUE( map != nullptr );

    auto view = std::make_unique<RimStatisticsContourMapView>();
    view->setStatisticsContourMap( map );

    EXPECT_TRUE( view->activeFiltersDisplayText().isEmpty() );

    auto* filter = addTopLayerFilter( ensemble.get() );
    filter->setName( "Top Layer" );
    setDataFilter( map, filter );

    EXPECT_EQ( QString( "Top Layer" ), view->activeFiltersDisplayText() );

    filter->setActive( false );
    EXPECT_TRUE( view->activeFiltersDisplayText().isEmpty() );
}

//--------------------------------------------------------------------------------------------------
/// A static mapped property (PORO) with an active dynamic filter (SWAT) must still produce a result
/// per selected time step, since the filter's visible cells change over time even if PORO does not.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, StaticResultWithDynamicFilterProducesResultsPerTimeStep )
{
    auto ensemble = createSyntheticDynamicFilterEnsemble();
    ASSERT_TRUE( ensemble != nullptr );

    auto* map = addPoroContourMap( ensemble.get(), GridImportMode::SHARED_GRID );
    ASSERT_TRUE( map != nullptr );

    // The synthetic fixture's unified restart file has 13 time steps (indices 0..12)
    const int lastTimeStep = 12;

    auto* swatFilter = ensemble->dataFilterCollection()->addNewPropertyFilter();
    swatFilter->resultDefinition()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    swatFilter->resultDefinition()->setResultVariable( RiaResultNames::swat() );

    auto* lowerField = dynamic_cast<caf::PdmField<double>*>( swatFilter->findField( "LowerBound" ) );
    auto* upperField = dynamic_cast<caf::PdmField<double>*>( swatFilter->findField( "UpperBound" ) );
    ASSERT_TRUE( lowerField && upperField );
    lowerField->setValue( 0.25 );
    upperField->setValue( 0.255 );

    setDataFilter( map, swatFilter );

    auto* selectedTimeStepsField = dynamic_cast<caf::PdmField<std::vector<int>>*>( map->findField( "SelectedTimeSteps" ) );
    ASSERT_TRUE( selectedTimeStepsField != nullptr );
    selectedTimeStepsField->setValue( { 0, lastTimeStep } );

    // A dynamic filter must make selectedTimeSteps() return the full user selection, even for static PORO
    EXPECT_EQ( ( std::vector<int>{ 0, lastTimeStep } ), map->selectedTimeSteps() );

    RimStatisticsContourMap::computeStatisticsForMaps( { map } );

    const auto resultAtFirstStep = map->result( 0, RiaDefines::StatisticsType::MEAN );
    const auto resultAtLastStep  = map->result( 1, RiaDefines::StatisticsType::MEAN );

    EXPECT_GT( countValidValues( resultAtFirstStep ), 0u );
    EXPECT_GT( countValidValues( resultAtLastStep ), 0u );
    ASSERT_EQ( resultAtFirstStep.size(), resultAtLastStep.size() );

    // The filter's visible cells differ per time step (SWAT changes), so the aggregated PORO results differ too
    EXPECT_GT( countDifferentValues( resultAtFirstStep, resultAtLastStep ), 0u );
}

//--------------------------------------------------------------------------------------------------
/// A GENERATED result only reports as dynamic once it has actually been computed for the case, since
/// hasDynamicResult() inspects the case's in-memory result entry. Before that, selectedTimeSteps()
/// collapses to a single time step, so the disk cache key differs between sessions, and the cache is
/// always rejected.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, GeneratedDynamicResultIsNotReportedAsDynamicBeforeItIsComputed )
{
    auto ensemble = createSyntheticDynamicFilterEnsemble();
    ASSERT_TRUE( ensemble != nullptr );

    RimEclipseCase* primaryCase = ensemble->cases().front();

    RimGridCalculation calculation;
    calculation.setExpression( "GenSwat := x" );
    auto* variable = dynamic_cast<RimGridCalculationVariable*>( calculation.addVariable( "x" ) );
    ASSERT_TRUE( variable != nullptr );

    RimEclipseResultAddress sourceAddress;
    sourceAddress.setEclipseCase( primaryCase );
    sourceAddress.setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    sourceAddress.setResultName( RiaResultNames::swat() );
    variable->setEclipseResultAddress( sourceAddress );

    auto* destinationEnsembleField =
        dynamic_cast<caf::PdmPtrField<RimReservoirGridEnsemble*>*>( calculation.findField( "DestinationEnsemble" ) );
    ASSERT_TRUE( destinationEnsembleField != nullptr );
    destinationEnsembleField->setValue( ensemble.get() );

    auto* map = addPoroContourMap( ensemble.get(), GridImportMode::SHARED_GRID );
    ASSERT_TRUE( map != nullptr );

    auto* resultDefinitionField = dynamic_cast<caf::PdmChildField<RimEclipseResultDefinition*>*>( map->findField( "ResultDefinition" ) );
    ASSERT_TRUE( resultDefinitionField != nullptr );
    ( *resultDefinitionField )()->setResultType( RiaDefines::ResultCatType::GENERATED );
    ( *resultDefinitionField )()->setResultVariable( "GenSwat" );

    // The synthetic fixture's unified restart file has 13 time steps (indices 0..12)
    const int lastTimeStep = 12;

    auto* selectedTimeStepsField = dynamic_cast<caf::PdmField<std::vector<int>>*>( map->findField( "SelectedTimeSteps" ) );
    ASSERT_TRUE( selectedTimeStepsField != nullptr );
    selectedTimeStepsField->setValue( { 0, lastTimeStep } );

    // Before the calculation has run, the GENERATED result is not yet reported as dynamic, so
    // selectedTimeSteps() collapses to a single time step.
    EXPECT_FALSE( ( *resultDefinitionField )()->hasDynamicResult() );
    EXPECT_EQ( ( std::vector<int>{ 0 } ), map->selectedTimeSteps() );

    ASSERT_TRUE( calculation.calculateForCases( { primaryCase }, nullptr, std::nullopt, true ) );

    // Once computed, the GENERATED result is reported as dynamic, and selectedTimeSteps() reports the
    // full user selection.
    EXPECT_TRUE( ( *resultDefinitionField )()->hasDynamicResult() );
    EXPECT_EQ( ( std::vector<int>{ 0, lastTimeStep } ), map->selectedTimeSteps() );
}

//--------------------------------------------------------------------------------------------------
/// ensureResultsComputed() must make the GENERATED result known for the primary case before checking
/// the disk cache, otherwise the cache key is unstable across sessions and the cache is always
/// rejected.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, EnsureResultsComputedMakesGeneratedResultDynamicBeforeCacheCheck )
{
    auto ensemble = createSyntheticDynamicFilterEnsemble();
    ASSERT_TRUE( ensemble != nullptr );

    RimProject* project = RimProject::current();
    ASSERT_TRUE( project != nullptr );

    auto* calculation = dynamic_cast<RimGridCalculation*>( project->gridCalculationCollection()->addCalculation( false ) );
    ASSERT_TRUE( calculation != nullptr );
    calculation->setExpression( "GenSwat := x" );
    auto* variable = dynamic_cast<RimGridCalculationVariable*>( calculation->addVariable( "x" ) );
    ASSERT_TRUE( variable != nullptr );

    RimEclipseCase* primaryCase = ensemble->cases().front();

    RimEclipseResultAddress sourceAddress;
    sourceAddress.setEclipseCase( primaryCase );
    sourceAddress.setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    sourceAddress.setResultName( RiaResultNames::swat() );
    variable->setEclipseResultAddress( sourceAddress );

    auto* destinationEnsembleField =
        dynamic_cast<caf::PdmPtrField<RimReservoirGridEnsemble*>*>( calculation->findField( "DestinationEnsemble" ) );
    ASSERT_TRUE( destinationEnsembleField != nullptr );
    destinationEnsembleField->setValue( ensemble.get() );

    auto* map = addPoroContourMap( ensemble.get(), GridImportMode::SHARED_GRID );
    ASSERT_TRUE( map != nullptr );

    auto* resultDefinitionField = dynamic_cast<caf::PdmChildField<RimEclipseResultDefinition*>*>( map->findField( "ResultDefinition" ) );
    ASSERT_TRUE( resultDefinitionField != nullptr );
    ( *resultDefinitionField )()->setResultType( RiaDefines::ResultCatType::GENERATED );
    ( *resultDefinitionField )()->setResultVariable( "GenSwat" );

    // The synthetic fixture's unified restart file has 13 time steps (indices 0..12)
    const int lastTimeStep = 12;

    auto* selectedTimeStepsField = dynamic_cast<caf::PdmField<std::vector<int>>*>( map->findField( "SelectedTimeSteps" ) );
    ASSERT_TRUE( selectedTimeStepsField != nullptr );
    selectedTimeStepsField->setValue( { 0, lastTimeStep } );

    // Sanity check: before anything has run, the GENERATED result is not yet known on the primary case
    EXPECT_FALSE( ( *resultDefinitionField )()->hasDynamicResult() );

    map->ensureResultsComputed();

    // The GENERATED result is now known, so selectedTimeSteps() reports the full selection.
    EXPECT_TRUE( ( *resultDefinitionField )()->hasDynamicResult() );
    EXPECT_EQ( ( std::vector<int>{ 0, lastTimeStep } ), map->selectedTimeSteps() );

    const auto resultAtFirstStep = map->result( 0, RiaDefines::StatisticsType::MEAN );
    const auto resultAtLastStep  = map->result( 1, RiaDefines::StatisticsType::MEAN );
    EXPECT_GT( countValidValues( resultAtFirstStep ), 0u );
    EXPECT_GT( countValidValues( resultAtLastStep ), 0u );

    project->gridCalculationCollection()->deleteCalculation( calculation );
}

namespace
{
//--------------------------------------------------------------------------------------------------
/// Stands in for a cloud-backed case such as RimRoffCaseSumo, where reading a dynamic result time step is a
/// download. Records what the statistics ask to prefetch, and stores only those time steps in the case results,
/// the way RifReaderSumoGridProperty::prefetchDynamicResult does.
//--------------------------------------------------------------------------------------------------
class PrefetchingCase : public RimEclipseResultCase
{
public:
    bool prefetchDynamicResult( const QString& resultName, const std::vector<size_t>& stepIndices ) override
    {
        prefetchedSteps[resultName].insert( prefetchedSteps[resultName].end(), stepIndices.begin(), stepIndices.end() );

        auto* cellResults = results( RiaDefines::PorosityModelType::MATRIX_MODEL );
        if ( !cellResults ) return false;

        const RigEclipseResultAddress address( RiaDefines::ResultCatType::DYNAMIC_NATIVE, resultName );
        if ( !cellResults->hasResultEntry( address ) ) return false;

        auto* timeStepValues = cellResults->modifiableCellScalarResultTimesteps( address );
        timeStepValues->resize( cellResults->timeStepDates( address ).size() );

        auto* reader = const_cast<RifReaderInterface*>( cellResults->readerInterface() );
        for ( size_t step : stepIndices )
        {
            if ( step < timeStepValues->size() )
            {
                reader->dynamicResult( resultName, RiaDefines::PorosityModelType::MATRIX_MODEL, step, &( *timeStepValues )[step] );
            }
        }

        return true;
    }

    std::map<QString, std::vector<size_t>> prefetchedSteps;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// Computing statistics for a cloud-backed ensemble must only request the selected time steps of a dynamic
/// result. Loading the result before prefetching makes the reader read, i.e. download, every time step of it.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, OnlySelectedTimeStepsAreRequestedFromCloudBackedCases )
{
    auto ensemble = createSyntheticDynamicFilterEnsemble<PrefetchingCase>();
    ASSERT_TRUE( ensemble != nullptr );

    auto* map = addPoroContourMap( ensemble.get(), GridImportMode::SHARED_GRID );
    ASSERT_TRUE( map != nullptr );

    auto* resultDefinitionField = dynamic_cast<caf::PdmChildField<RimEclipseResultDefinition*>*>( map->findField( "ResultDefinition" ) );
    ASSERT_TRUE( resultDefinitionField != nullptr );
    ( *resultDefinitionField )()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    ( *resultDefinitionField )()->setResultVariable( RiaResultNames::swat() );

    const std::vector<int> selectedSteps = { 2, 7 };

    auto* selectedTimeStepsField = dynamic_cast<caf::PdmField<std::vector<int>>*>( map->findField( "SelectedTimeSteps" ) );
    ASSERT_TRUE( selectedTimeStepsField != nullptr );
    selectedTimeStepsField->setValue( selectedSteps );

    RimStatisticsContourMap::computeStatisticsForMaps( { map } );

    const RigEclipseResultAddress swatAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() );

    for ( auto* eclipseCase : ensemble->cases() )
    {
        auto* prefetchingCase = dynamic_cast<PrefetchingCase*>( eclipseCase );
        ASSERT_TRUE( prefetchingCase != nullptr );

        auto requested = prefetchingCase->prefetchedSteps[RiaResultNames::swat()];
        std::sort( requested.begin(), requested.end() );
        EXPECT_EQ( ( std::vector<size_t>{ 2, 7 } ), requested ) << eclipseCase->caseUserDescription().toStdString();

        auto* cellResults = eclipseCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
        ASSERT_TRUE( cellResults != nullptr );

        const auto& values = cellResults->cellScalarResults( swatAddress );
        ASSERT_GT( values.size(), 7u );

        for ( size_t step = 0; step < values.size(); step++ )
        {
            const bool isSelected = std::find( selectedSteps.begin(), selectedSteps.end(), static_cast<int>( step ) ) != selectedSteps.end();
            EXPECT_EQ( isSelected, !values[step].empty() )
                << "time step " << step << " of " << eclipseCase->caseUserDescription().toStdString();
        }
    }

    EXPECT_GT( countValidValues( map->result( 0, RiaDefines::StatisticsType::MEAN ) ), 0u );
    EXPECT_GT( countValidValues( map->result( 1, RiaDefines::StatisticsType::MEAN ) ), 0u );
}

//--------------------------------------------------------------------------------------------------
/// A column result reads SOIL/SGAS rather than the result definition's result, so those must be prefetched for the
/// selected time steps only too, or reading them downloads the whole time series of a cloud-backed case.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, ColumnResultInputsArePrefetchedForSelectedTimeStepsOnly )
{
    auto ensemble = createSyntheticDynamicFilterEnsemble<PrefetchingCase>();
    ASSERT_TRUE( ensemble != nullptr );

    auto* map = addPoroContourMap( ensemble.get(), GridImportMode::SHARED_GRID );
    ASSERT_TRUE( map != nullptr );

    auto* aggregationField =
        dynamic_cast<caf::PdmField<caf::AppEnum<RigContourMapCalculator::ResultAggregationType>>*>( map->findField( "ResultAggregation" ) );
    ASSERT_TRUE( aggregationField != nullptr );
    aggregationField->setValue( RigContourMapCalculator::HYDROCARBON_COLUMN );

    // The result definition keeps a dynamic result (SOIL by default) for column results, which makes the map per time step
    auto* resultDefinitionField = dynamic_cast<caf::PdmChildField<RimEclipseResultDefinition*>*>( map->findField( "ResultDefinition" ) );
    ASSERT_TRUE( resultDefinitionField != nullptr );
    ( *resultDefinitionField )()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    ( *resultDefinitionField )()->setResultVariable( RiaResultNames::soil() );

    auto* selectedTimeStepsField = dynamic_cast<caf::PdmField<std::vector<int>>*>( map->findField( "SelectedTimeSteps" ) );
    ASSERT_TRUE( selectedTimeStepsField != nullptr );
    selectedTimeStepsField->setValue( { 2, 7 } );

    RimStatisticsContourMap::computeStatisticsForMaps( { map } );

    for ( auto* eclipseCase : ensemble->cases() )
    {
        auto* prefetchingCase = dynamic_cast<PrefetchingCase*>( eclipseCase );
        ASSERT_TRUE( prefetchingCase != nullptr );

        for ( const auto& name : { RiaResultNames::soil(), RiaResultNames::sgas() } )
        {
            auto requested = prefetchingCase->prefetchedSteps[name];
            std::sort( requested.begin(), requested.end() );
            requested.erase( std::unique( requested.begin(), requested.end() ), requested.end() );
            EXPECT_EQ( ( std::vector<size_t>{ 2, 7 } ), requested ) << name.toStdString();
        }
    }
}

namespace
{
// Copy of the synthetic ensemble where the SOWCR keyword is renamed in the INIT file of the given realizations,
// so those realizations lack the residual oil saturation that mobile oil column needs with water flooding.
struct EnsembleLackingSowcr
{
    std::unique_ptr<QTemporaryDir>            folder;
    std::unique_ptr<RimReservoirGridEnsemble> ensemble;
};

EnsembleLackingSowcr createEnsembleLackingSowcr( const QStringList& realizationsWithoutSowcr )
{
    EnsembleLackingSowcr result;
    result.folder = std::make_unique<QTemporaryDir>();
    if ( !result.folder->isValid() ) return result;

    const QDir sourceFolder( QString( TEST_MODEL_DIR ) + "/synthetic_ensemble_with_dynamic_filter" );

    for ( const auto& realization : { "Real0", "Real1", "Real2", "Real3" } )
    {
        const QString targetPath = result.folder->filePath( realization );
        if ( !QDir().mkpath( targetPath ) ) return result;

        for ( const auto& fileName : { "SYNTH.EGRID", "SYNTH.INIT", "SYNTH.UNRST" } )
        {
            QFile source( sourceFolder.absoluteFilePath( QString( "%1/%2" ).arg( realization ).arg( fileName ) ) );
            if ( !source.open( QIODevice::ReadOnly ) ) return result;
            QByteArray content = source.readAll();

            if ( QString( fileName ) == "SYNTH.INIT" && realizationsWithoutSowcr.contains( realization ) )
            {
                content.replace( "SOWCR", "SOWXX" );
            }

            QFile target( QDir( targetPath ).absoluteFilePath( fileName ) );
            if ( !target.open( QIODevice::WriteOnly ) || target.write( content ) != content.size() ) return result;
        }
    }

    result.ensemble = createSyntheticDynamicFilterEnsemble( result.folder->path() );
    return result;
}

RimStatisticsContourMap* addMobileOilColumnMap( RimReservoirGridEnsemble* ensemble )
{
    auto* map = addPoroContourMap( ensemble, GridImportMode::SHARED_GRID );
    if ( !map ) return nullptr;

    auto* aggregationField =
        dynamic_cast<caf::PdmField<caf::AppEnum<RigContourMapCalculator::ResultAggregationType>>*>( map->findField( "ResultAggregation" ) );
    auto* resultDefinitionField = dynamic_cast<caf::PdmChildField<RimEclipseResultDefinition*>*>( map->findField( "ResultDefinition" ) );
    if ( !aggregationField || !resultDefinitionField ) return nullptr;

    aggregationField->setValue( RigContourMapCalculator::MOBILE_OIL_COLUMN );
    ( *resultDefinitionField )()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    ( *resultDefinitionField )()->setResultVariable( RiaResultNames::soil() );

    return map;
}

const RigFloodingSettings
    waterFlooding( RigFloodingSettings::FloodingType::WATER_FLOODING, 0.0, RigFloodingSettings::FloodingType::GAS_FLOODING, 0.0 );
} // namespace

//--------------------------------------------------------------------------------------------------
/// The residual oil saturation is needed for mobile oil column with water flooding, and is reported as missing
/// when the realization lacks it. A dynamic input only counts as missing if none of the used time steps has data,
/// as a lazily loaded (cloud) realization may legitimately lack data at some of them.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, MissingResultsReportsUnavailableInputs )
{
    auto lacking = createEnsembleLackingSowcr( { "Real0" } );
    ASSERT_TRUE( lacking.ensemble != nullptr );

    auto* resultsWithoutSowcr = lacking.ensemble->cases().front()->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_TRUE( lacking.ensemble->cases().front()->ensureReservoirCaseIsOpen() );
    ASSERT_TRUE( resultsWithoutSowcr != nullptr );

    const RigEclipseResultAddress noAddress;

    EXPECT_EQ( ( std::vector<std::string>{ "SOWCR" } ),
               RigEclipseContourMapProjection::missingResults( *resultsWithoutSowcr,
                                                               RigContourMapCalculator::MOBILE_OIL_COLUMN,
                                                               waterFlooding,
                                                               noAddress,
                                                               { 0 } ) );

    // The residual oil saturation is not needed for a column result that is not mobile
    EXPECT_TRUE(
        RigEclipseContourMapProjection::missingResults( *resultsWithoutSowcr, RigContourMapCalculator::OIL_COLUMN, waterFlooding, noAddress, { 0 } )
            .empty() );

    // A selected result that does not exist
    const RigEclipseResultAddress unknownResult( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "NOT_A_RESULT" );
    EXPECT_EQ( ( std::vector<std::string>{ "NOT_A_RESULT" } ),
               RigEclipseContourMapProjection::missingResults( *resultsWithoutSowcr,
                                                               RigContourMapCalculator::MEAN,
                                                               waterFlooding,
                                                               unknownResult,
                                                               { 0 } ) );

    // A realization holding only some of the time steps, like a cloud-backed one after prefetching
    auto sparse = createSyntheticDynamicFilterEnsemble<PrefetchingCase>();
    ASSERT_TRUE( sparse != nullptr );

    auto* sparseCase = dynamic_cast<PrefetchingCase*>( sparse->cases().front() );
    ASSERT_TRUE( sparseCase != nullptr );
    ASSERT_TRUE( sparseCase->ensureReservoirCaseIsOpen() );
    ASSERT_TRUE( sparseCase->prefetchDynamicResult( RiaResultNames::swat(), { 2 } ) );

    auto* sparseResults = sparseCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_TRUE( sparseResults != nullptr );

    const RigEclipseResultAddress swat( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() );

    EXPECT_TRUE(
        RigEclipseContourMapProjection::missingResults( *sparseResults, RigContourMapCalculator::MEAN, waterFlooding, swat, { 0, 2, 5 } ).empty() );

    EXPECT_EQ( ( std::vector<std::string>{ RiaResultNames::swat().toStdString() } ),
               RigEclipseContourMapProjection::missingResults( *sparseResults, RigContourMapCalculator::MEAN, waterFlooding, swat, { 0, 5 } ) );
}

//--------------------------------------------------------------------------------------------------
/// A realization that lacks a required input is left out with a warning, so the other realizations still give
/// statistics. The map only fails when no realization has the data.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, RealizationLackingRequiredResultIsLeftOut )
{
    {
        auto complete = createEnsembleLackingSowcr( {} );
        ASSERT_TRUE( complete.ensemble != nullptr );

        auto* map = addMobileOilColumnMap( complete.ensemble.get() );
        ASSERT_TRUE( map != nullptr );
        RimStatisticsContourMap::computeStatisticsForMaps( { map } );

        EXPECT_GT( countValidValues( map->result( 0, RiaDefines::StatisticsType::MEAN ) ), 0u );
    }

    {
        auto partial = createEnsembleLackingSowcr( { "Real2" } );
        ASSERT_TRUE( partial.ensemble != nullptr );

        auto* map = addMobileOilColumnMap( partial.ensemble.get() );
        ASSERT_TRUE( map != nullptr );
        RimStatisticsContourMap::computeStatisticsForMaps( { map } );

        EXPECT_GT( countValidValues( map->result( 0, RiaDefines::StatisticsType::MEAN ) ), 0u );
    }

    {
        auto none = createEnsembleLackingSowcr( { "Real0", "Real1", "Real2", "Real3" } );
        ASSERT_TRUE( none.ensemble != nullptr );

        auto* map = addMobileOilColumnMap( none.ensemble.get() );
        ASSERT_TRUE( map != nullptr );
        RimStatisticsContourMap::computeStatisticsForMaps( { map } );

        EXPECT_EQ( 0u, countValidValues( map->result( 0, RiaDefines::StatisticsType::MEAN ) ) );
    }
}

namespace
{
//--------------------------------------------------------------------------------------------------
/// Minimal logger capturing warning messages, used to verify the obsolete formation filter warning.
//--------------------------------------------------------------------------------------------------
class RecordingLogger : public RiaLogger
{
public:
    int  level() const override { return static_cast<int>( RILogLevel::RI_LL_WARNING ); }
    void setLevel( int ) override {}

    void error( const char* ) override {}
    void warning( const char* message ) override { warnings.push_back( message ); }
    void info( const char* ) override {}
    void debug( const char* ) override {}

    std::vector<std::string> warnings;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// Loading a project with the obsolete formation filter fields set (#14710) should warn, not silently drop them.
//--------------------------------------------------------------------------------------------------
TEST( RimStatisticsContourMapTest, ObsoleteFormationFilterWarnsOnLoad )
{
    auto sourceMap = std::make_unique<RimStatisticsContourMap>();
    sourceMap->setName( "MyContourMap" );

    auto* enableField     = dynamic_cast<caf::PdmField<bool>*>( sourceMap->findField( "EnableFormationFilter" ) );
    auto* formationsField = dynamic_cast<caf::PdmField<std::vector<QString>>*>( sourceMap->findField( "Formations" ) );
    ASSERT_TRUE( enableField != nullptr );
    ASSERT_TRUE( formationsField != nullptr );

    enableField->setValue( true );
    formationsField->setValue( { "Zone1", "Zone2" } );

    // The obsolete fields are marked non-writable so current projects never persist them again; force
    // writing here to simulate an XML string produced by an older ResInsight version.
    enableField->xmlCapability()->setIOWritable( true );
    formationsField->xmlCapability()->setIOWritable( true );

    QString xml = sourceMap->xmlCapability()->writeObjectToXmlString();

    auto* recordingLogger = new RecordingLogger();
    RiaLogging::appendLoggerInstance( std::unique_ptr<RiaLogger>( recordingLogger ) );

    // Simulate the project having been saved by an older ResInsight version, so the version guard in
    // initAfterRead() lets the obsolete-field warning through.
    auto* versionField = dynamic_cast<caf::PdmField<QString>*>( RimProject::current()->findField( "ProjectFileVersionString" ) );
    ASSERT_TRUE( versionField != nullptr );
    QString originalVersion = versionField->value();
    versionField->setValue( "2026.06.0" );

    auto readMap = std::make_unique<RimStatisticsContourMap>();
    readMap->xmlCapability()->readObjectFromXmlString( xml, caf::PdmDefaultObjectFactory::instance() );
    readMap->xmlCapability()->resolveReferencesRecursively();
    readMap->xmlCapability()->initAfterReadRecursively();

    versionField->setValue( originalVersion );

    bool foundWarning = false;
    for ( const auto& message : recordingLogger->warnings )
    {
        if ( message.find( "Zone1, Zone2" ) != std::string::npos ) foundWarning = true;
    }
    EXPECT_TRUE( foundWarning );
}
