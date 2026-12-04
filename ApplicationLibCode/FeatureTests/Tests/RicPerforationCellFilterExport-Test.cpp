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

#include "gtest/gtest.h"

#include "RiaDefines.h"
#include "RiaFeatureTestModelBuilder.h"
#include "RiaImportEclipseCaseTools.h"

#include "RicCloseCaseFeature.h"
#include "RicWellPathExportCompletionDataFeatureImpl.h"

#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigCompletionData.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "RigResultAccessor.h"
#include "RigResultAccessorFactory.h"
#include "Well/RigWellPath.h"

#include "RimCellRangeFilter.h"
#include "RimCombinedFilter.h"
#include "RimDataFilterCollection.h"
#include "RimEclipseCase.h"
#include "RimEclipsePropertyFilter.h"
#include "RimEclipseResultDefinition.h"
#include "RimPerforationCollection.h"
#include "RimPerforationInterval.h"
#include "RimProject.h"
#include "RimWellPath.h"

#include <cmath>
#include <set>
#include <vector>

namespace
{
std::set<size_t> exportedCells( const FeatureTestModel& model, const std::optional<QDateTime>& exportDate )
{
    std::set<size_t> cells;
    for ( const auto& completion :
          RicWellPathExportCompletionDataFeatureImpl::completionDataForWellPath( model.wellPath, model.eclipseCase, exportDate ) )
    {
        cells.insert( completion.completionDataGridCell().globalCellIndex() );
    }
    return cells;
}
} // namespace

class RicPerforationCellFilterExportTest : public ::testing::Test
{
protected:
    void TearDown() override { RiaFeatureTestModelBuilder::closeProject(); }
};

//--------------------------------------------------------------------------------------------------
/// The time step used to evaluate time dependent filters for an export date
//--------------------------------------------------------------------------------------------------
TEST_F( RicPerforationCellFilterExportTest, TimeStepForExportDate )
{
    const auto model = RiaFeatureTestModelBuilder::eclipseCaseWithResults();
    ASSERT_TRUE( model.eclipseCase );

    const auto timeSteps = model.eclipseCase->timeStepDates();
    ASSERT_GE( timeSteps.size(), 2u );
    ASSERT_LT( timeSteps.front(), timeSteps[1] );

    using Impl = RicWellPathExportCompletionDataFeatureImpl;

    EXPECT_EQ( 0u, Impl::timeStepForExportDate( nullptr, timeSteps.back() ) );
    EXPECT_EQ( 0u, Impl::timeStepForExportDate( model.eclipseCase, std::nullopt ) );

    // Before all time steps
    EXPECT_EQ( 0u, Impl::timeStepForExportDate( model.eclipseCase, timeSteps.front().addDays( -1 ) ) );

    // At each time step
    for ( size_t i = 0; i < timeSteps.size(); ++i )
    {
        EXPECT_EQ( i, Impl::timeStepForExportDate( model.eclipseCase, timeSteps[i] ) );
    }

    // Between two time steps, the time step before is used
    const auto betweenFirstAndSecond = timeSteps.front().addSecs( timeSteps.front().secsTo( timeSteps[1] ) / 2 );
    ASSERT_LT( timeSteps.front(), betweenFirstAndSecond );
    ASSERT_LT( betweenFirstAndSecond, timeSteps[1] );
    EXPECT_EQ( 0u, Impl::timeStepForExportDate( model.eclipseCase, betweenFirstAndSecond ) );

    // After all time steps
    EXPECT_EQ( timeSteps.size() - 1, Impl::timeStepForExportDate( model.eclipseCase, timeSteps.back().addDays( 1 ) ) );
}

//--------------------------------------------------------------------------------------------------
/// A time dependent filter is evaluated at the export date, as used by the schedule export, not at
/// the default time step of the export settings
//--------------------------------------------------------------------------------------------------
TEST_F( RicPerforationCellFilterExportTest, EvaluatesDynamicFilterAtExportDate )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.wellPath );

    auto*       caseData  = model.eclipseCase->eclipseCaseData();
    const auto* grid      = caseData->mainGrid();
    const auto  timeSteps = model.eclipseCase->timeStepDates();
    ASSERT_GE( timeSteps.size(), 2u );
    ASSERT_EQ( model.wellPath->unitSystem(), caseData->unitsType() );

    // Well path from the center of cell (2, 5, 11) to the center of cell (2, 5, 13), perforated along its full length
    const size_t firstCell  = grid->cellIndexFromIJK( 2, 5, 11 );
    const size_t middleCell = grid->cellIndexFromIJK( 2, 5, 12 );
    const size_t lastCell   = grid->cellIndexFromIJK( 2, 5, 13 );

    const auto start  = grid->cell( firstCell ).boundingBox().center();
    const auto end    = grid->cell( lastCell ).boundingBox().center();
    const auto length = ( end - start ).length();

    cvf::ref<RigWellPath> geometry = new RigWellPath( { start, end }, { 0.0, length } );
    model.wellPath->setWellPathGeometry( geometry.p() );

    auto* perforation = new RimPerforationInterval;
    perforation->setStartAndEndMD( 0.0, length );
    model.wellPath->perforationIntervalCollection()->appendPerforation( perforation );

    // Exclude cells with the value of the middle cell at time step 0. The mock results differ between time steps.
    const RigEclipseResultAddress address( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "Dynamic_Result_0" );
    ASSERT_TRUE( caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL )->ensureKnownResultLoaded( address ) );

    const auto valueAt = [&]( size_t timeStep, size_t cellIndex )
    {
        auto accessor =
            RigResultAccessorFactory::createFromResultAddress( caseData, 0, RiaDefines::PorosityModelType::MATRIX_MODEL, timeStep, address );
        return accessor.notNull() ? accessor->cellScalar( cellIndex ) : HUGE_VAL;
    };
    const double excludedValue = valueAt( 0, middleCell );
    const auto   isExcluded    = [&]( double value ) { return std::abs( value - excludedValue ) < 0.01; };
    for ( size_t cellIndex : { firstCell, middleCell, lastCell } )
    {
        EXPECT_FALSE( isExcluded( valueAt( 1, cellIndex ) ) );
        if ( cellIndex != middleCell ) EXPECT_FALSE( isExcluded( valueAt( 0, cellIndex ) ) );
    }

    auto* propertyFilter = model.eclipseCase->dataFilterCollection()->addNewPropertyFilter();
    propertyFilter->resultDefinition()->setEclipseCase( model.eclipseCase );
    propertyFilter->resultDefinition()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    propertyFilter->resultDefinition()->setResultVariable( "Dynamic_Result_0" );
    propertyFilter->setFilterMode( RimCellFilter::EXCLUDE );
    auto* lowerField = dynamic_cast<caf::PdmField<double>*>( propertyFilter->findField( "LowerBound" ) );
    auto* upperField = dynamic_cast<caf::PdmField<double>*>( propertyFilter->findField( "UpperBound" ) );
    ASSERT_TRUE( lowerField && upperField );
    lowerField->setValue( excludedValue - 0.01 );
    upperField->setValue( excludedValue + 0.01 );
    ASSERT_TRUE( propertyFilter->isDynamic() );
    perforation->setCellFilter( propertyFilter );

    const auto atFirstTimeStep = exportedCells( model, timeSteps[0] );
    EXPECT_TRUE( atFirstTimeStep.contains( firstCell ) );
    EXPECT_FALSE( atFirstTimeStep.contains( middleCell ) );
    EXPECT_TRUE( atFirstTimeStep.contains( lastCell ) );

    const auto atSecondTimeStep = exportedCells( model, timeSteps[1] );
    EXPECT_TRUE( atSecondTimeStep.contains( firstCell ) );
    EXPECT_TRUE( atSecondTimeStep.contains( middleCell ) );
    EXPECT_TRUE( atSecondTimeStep.contains( lastCell ) );
}

//--------------------------------------------------------------------------------------------------
/// The virtual perforation transmissibilities, computed per time step using the perforation filters,
/// are recomputed when a filter used by a perforation changes or is deleted
//--------------------------------------------------------------------------------------------------
TEST_F( RicPerforationCellFilterExportTest, RecomputesCompletionsWhenFilterChanges )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.wellPath );

    auto*       caseData = model.eclipseCase->eclipseCaseData();
    const auto* grid     = caseData->mainGrid();

    const auto start  = grid->cell( grid->cellIndexFromIJK( 2, 5, 11 ) ).boundingBox().center();
    const auto end    = grid->cell( grid->cellIndexFromIJK( 2, 5, 13 ) ).boundingBox().center();
    const auto length = ( end - start ).length();

    cvf::ref<RigWellPath> geometry = new RigWellPath( { start, end }, { 0.0, length } );
    model.wellPath->setWellPathGeometry( geometry.p() );

    auto* perforation = new RimPerforationInterval;
    perforation->setStartAndEndMD( 0.0, length );
    model.wellPath->perforationIntervalCollection()->appendPerforation( perforation );

    auto* filters = model.eclipseCase->dataFilterCollection();

    auto* staticFilter = filters->addNewRangeFilter();
    ASSERT_FALSE( staticFilter->isDynamic() );

    auto* dynamicFilter = filters->addNewPropertyFilter();
    dynamicFilter->resultDefinition()->setEclipseCase( model.eclipseCase );
    dynamicFilter->resultDefinition()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    dynamicFilter->resultDefinition()->setResultVariable( "Dynamic_Result_0" );
    ASSERT_TRUE( dynamicFilter->isDynamic() );

    auto* unusedFilter = filters->addNewRangeFilter();

    const auto computeTransmissibilities = [&]()
    {
        model.eclipseCase->computeAndGetVirtualPerforationTransmissibilities();
        EXPECT_TRUE( caseData->virtualPerforationTransmissibilities() );
    };
    const auto isRecomputed = [&]() { return caseData->virtualPerforationTransmissibilities() == nullptr; };

    const auto changeFilterAndCheckRecomputed = [&]( RimCellFilter* filter )
    {
        computeTransmissibilities();
        filter->filterChanged.send();
        return isRecomputed();
    };

    perforation->setCellFilter( staticFilter );
    EXPECT_TRUE( changeFilterAndCheckRecomputed( staticFilter ) );

    perforation->setCellFilter( dynamicFilter );
    EXPECT_TRUE( changeFilterAndCheckRecomputed( dynamicFilter ) );

    // A filter not used by any perforation does not trigger a recompute
    EXPECT_FALSE( changeFilterAndCheckRecomputed( unusedFilter ) );

    // Unchecked perforations do not contribute to the completions
    perforation->setCheckState( false );
    EXPECT_FALSE( changeFilterAndCheckRecomputed( dynamicFilter ) );
    perforation->setCheckState( true );

    // Deleting a filter not used by any perforation does not trigger a recompute
    computeTransmissibilities();
    filters->removeFilter( unusedFilter );
    EXPECT_FALSE( isRecomputed() );

    // Deleting a used filter triggers a recompute, and resets the settings depending on the filter
    perforation->setShowOnlyFilteredParts( true );
    computeTransmissibilities();
    filters->removeFilter( dynamicFilter );
    EXPECT_FALSE( perforation->cellFilter() );
    EXPECT_FALSE( perforation->showOnlyFilteredParts() );
    EXPECT_TRUE( isRecomputed() );

    // The deletion is only reported once, and the remaining filters are no longer used
    EXPECT_FALSE( changeFilterAndCheckRecomputed( staticFilter ) );

    // Combining a used filter with another replaces it by the combined filter
    perforation->setCellFilter( staticFilter );
    auto* otherFilter = filters->addNewRangeFilter();
    computeTransmissibilities();
    auto* combinedFilter = filters->combineFilters( { staticFilter, otherFilter } );
    ASSERT_TRUE( combinedFilter );
    EXPECT_EQ( combinedFilter, perforation->cellFilter() );
    EXPECT_TRUE( isRecomputed() );
}

//--------------------------------------------------------------------------------------------------
/// A perforation may use a filter of another case. Closing that case deletes the filter without
/// reporting it through the filter collection. The perforation is still reset, and the completions
/// of the remaining case, computed using the filter, are recomputed.
//--------------------------------------------------------------------------------------------------
TEST_F( RicPerforationCellFilterExportTest, ResetsPerforationWhenCaseOwningFilterIsClosed )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.wellPath );

    RiaImportEclipseCaseTools::openMockModel( RiaDefines::mockModelBasicWithResults() );
    const auto cases = RimProject::current()->eclipseCases();
    ASSERT_EQ( 2u, cases.size() );
    auto* otherCase = cases.front() == model.eclipseCase ? cases.back() : cases.front();

    auto*       caseData = model.eclipseCase->eclipseCaseData();
    const auto* grid     = caseData->mainGrid();

    const auto start  = grid->cell( grid->cellIndexFromIJK( 2, 5, 11 ) ).boundingBox().center();
    const auto end    = grid->cell( grid->cellIndexFromIJK( 2, 5, 13 ) ).boundingBox().center();
    const auto length = ( end - start ).length();

    cvf::ref<RigWellPath> geometry = new RigWellPath( { start, end }, { 0.0, length } );
    model.wellPath->setWellPathGeometry( geometry.p() );

    auto* perforation = new RimPerforationInterval;
    perforation->setStartAndEndMD( 0.0, length );
    model.wellPath->perforationIntervalCollection()->appendPerforation( perforation );

    auto* otherCaseFilter = otherCase->dataFilterCollection()->addNewRangeFilter();
    perforation->setCellFilter( otherCaseFilter );
    perforation->setShowOnlyFilteredParts( true );

    model.eclipseCase->computeAndGetVirtualPerforationTransmissibilities();
    ASSERT_TRUE( caseData->virtualPerforationTransmissibilities() );

    RicCloseCaseFeature::deleteEclipseCase( otherCase );
    ASSERT_EQ( 1u, RimProject::current()->eclipseCases().size() );

    EXPECT_FALSE( perforation->cellFilter() );
    EXPECT_FALSE( perforation->showOnlyFilteredParts() );
    EXPECT_FALSE( caseData->virtualPerforationTransmissibilities() );
}
