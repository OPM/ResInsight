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

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "RigResultAccessor.h"
#include "RigResultAccessorFactory.h"
#include "Well/RigWellPath.h"

#include "RimCellRangeFilter.h"
#include "RimDataFilterCollection.h"
#include "RimEclipseCase.h"
#include "RimEclipsePropertyFilter.h"
#include "RimEclipseResultDefinition.h"
#include "RimEclipseView.h"
#include "RimPerforationCollection.h"
#include "RimPerforationInterval.h"
#include "RimProject.h"
#include "RimWellPath.h"

#include "RivObjectSourceInfo.h"
#include "RivWellPathPartMgr.h"

#include "cafDisplayCoordTransform.h"
#include "cafPdmUiCommandSystemProxy.h"

#include "cvfModelBasicList.h"
#include "cvfPart.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
// Perforation from the center of cell (2, 5, 11) to the center of cell (2, 5, 13), with a range filter
// excluding the middle cell (2, 5, 12). Optionally, the well path starts above the grid.
struct PerforationSetup
{
    RimPerforationInterval* perforation = nullptr;
    RimCellRangeFilter*     filter      = nullptr;
    cvf::BoundingBox        middleCell;
};

PerforationSetup createPerforationWithFilter( const FeatureTestModel& model, RimEclipseCase* filterCase, bool startAboveGrid )
{
    const auto* grid       = model.eclipseCase->mainGrid();
    const auto  firstCell  = grid->cell( grid->cellIndexFromIJK( 2, 5, 11 ) ).boundingBox();
    const auto  middleCell = grid->cell( grid->cellIndexFromIJK( 2, 5, 12 ) ).boundingBox();
    const auto  lastCell   = grid->cell( grid->cellIndexFromIJK( 2, 5, 13 ) ).boundingBox();

    std::vector<cvf::Vec3d> points;
    if ( startAboveGrid )
    {
        auto aboveGrid = firstCell.center();
        aboveGrid.z()  = grid->boundingBox().max().z() + 50.0;
        points.push_back( aboveGrid );
    }
    points.push_back( firstCell.center() );
    points.push_back( lastCell.center() );

    std::vector<double> measuredDepths{ 0.0 };
    for ( size_t i = 1; i < points.size(); ++i )
    {
        measuredDepths.push_back( measuredDepths.back() + ( points[i] - points[i - 1] ).length() );
    }

    cvf::ref<RigWellPath> geometry = new RigWellPath( points, measuredDepths );
    model.wellPath->setWellPathGeometry( geometry.p() );

    PerforationSetup setup;
    setup.middleCell  = middleCell;
    setup.perforation = new RimPerforationInterval;
    setup.perforation->setStartAndEndMD( 0.0, measuredDepths.back() );
    model.wellPath->perforationIntervalCollection()->appendPerforation( setup.perforation );

    setup.filter              = filterCase->dataFilterCollection()->addNewRangeFilter();
    setup.filter->startIndexI = 3;
    setup.filter->startIndexJ = 6;
    setup.filter->startIndexK = 13;
    setup.filter->setFilterMode( RimCellFilter::EXCLUDE );
    setup.perforation->setCellFilter( setup.filter );

    return setup;
}

void setShowOnlyFilteredParts( RimPerforationInterval* perforation, bool show )
{
    auto* field = perforation->findField( "ShowOnlyFilteredParts" );
    ASSERT_TRUE( field );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( field->uiCapability(), show );
}

std::vector<cvf::BoundingBox> perforationBounds( RivWellPathPartMgr*           partManager,
                                                 const FeatureTestModel&       model,
                                                 const RimPerforationInterval* perforation,
                                                 bool                          flattened,
                                                 bool                          rebuildStatic = false,
                                                 size_t                        timeStepIndex = 0 )
{
    const auto*                   grid  = model.eclipseCase->mainGrid();
    cvf::ref<cvf::ModelBasicList> parts = new cvf::ModelBasicList;
    caf::DisplayCoordTransform    transform;
    if ( rebuildStatic )
    {
        cvf::ref<cvf::ModelBasicList> staticParts = new cvf::ModelBasicList;
        partManager->appendStaticGeometryPartsToModel( staticParts.p(), &transform, 1.0, grid->boundingBox() );
    }
    if ( flattened )
        partManager->appendFlattenedDynamicGeometryPartsToModel( parts.p(), timeStepIndex, &transform, 1.0, grid->boundingBox() );
    else
        partManager->appendDynamicGeometryPartsToModel( parts.p(), timeStepIndex, &transform, 1.0, grid->boundingBox() );

    parts->updateBoundingBoxesRecursive();
    std::vector<cvf::BoundingBox> bounds;
    for ( size_t i = 0; i < parts->partCount(); ++i )
    {
        const auto* part   = parts->part( i );
        const auto* source = dynamic_cast<const RivObjectSourceInfo*>( part->sourceInfo() );
        if ( source && source->object() == perforation ) bounds.push_back( part->boundingBox() );
    }
    return bounds;
}

std::vector<cvf::BoundingBox> perforationBounds( const FeatureTestModel& model, const RimPerforationInterval* perforation, bool flattened )
{
    cvf::ref<RivWellPathPartMgr> partManager = new RivWellPathPartMgr( model.wellPath, model.eclipseView );
    return perforationBounds( partManager.p(), model, perforation, flattened );
}

// Expects only parts above and below the middle cell, and at least one of each
void expectPartsAboveAndBelowOnly( const std::vector<cvf::BoundingBox>& filtered, const cvf::BoundingBox& middleCell )
{
    bool hasPartAbove = false;
    bool hasPartBelow = false;
    for ( const auto& bounds : filtered )
    {
        const bool above = bounds.min().z() >= middleCell.max().z() - 1e-5;
        const bool below = bounds.max().z() <= middleCell.min().z() + 1e-5;
        EXPECT_TRUE( above || below );
        hasPartAbove |= above;
        hasPartBelow |= below;
    }
    EXPECT_TRUE( hasPartAbove );
    EXPECT_TRUE( hasPartBelow );
}
} // namespace

class RivWellPathPartMgrTest : public ::testing::Test
{
protected:
    void TearDown() override { RiaFeatureTestModelBuilder::closeProject(); }
};

TEST_F( RivWellPathPartMgrTest, OnlyRendersAcceptedPerforationSegmentsWhenEnabled )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.eclipseView );
    ASSERT_TRUE( model.wellPath );

    auto [perforation, filter, middleCell] = createPerforationWithFilter( model, model.eclipseCase, false );

    const auto unfiltered = perforationBounds( model, perforation, false );
    ASSERT_FALSE( unfiltered.empty() );
    EXPECT_LT( unfiltered.front().min().z(), middleCell.min().z() );
    EXPECT_GT( unfiltered.front().max().z(), middleCell.max().z() );

    setShowOnlyFilteredParts( perforation, true );

    for ( bool flattened : { false, true } )
    {
        SCOPED_TRACE( flattened );
        expectPartsAboveAndBelowOnly( perforationBounds( model, perforation, flattened ), middleCell );
    }

    filter->startIndexK = 12;
    filter->cellCountK  = 3;
    EXPECT_TRUE( perforationBounds( model, perforation, false ).empty() );

    filter->setActive( false );
    EXPECT_EQ( unfiltered.size(), perforationBounds( model, perforation, false ).size() );
}

TEST_F( RivWellPathPartMgrTest, HidesPerforationPartsOutsideGrid )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.eclipseView );
    ASSERT_TRUE( model.wellPath );

    auto [perforation, filter, middleCell] = createPerforationWithFilter( model, model.eclipseCase, true );

    const double gridTop    = model.eclipseCase->mainGrid()->boundingBox().max().z();
    const auto   isAbove    = [&]( const cvf::BoundingBox& bounds ) { return bounds.max().z() > gridTop + 1.0; };
    const auto   unfiltered = perforationBounds( model, perforation, false );
    EXPECT_TRUE( std::ranges::any_of( unfiltered, isAbove ) );

    setShowOnlyFilteredParts( perforation, true );

    const auto filtered = perforationBounds( model, perforation, false );
    expectPartsAboveAndBelowOnly( filtered, middleCell );
    EXPECT_TRUE( std::ranges::none_of( filtered, isAbove ) );
}

TEST_F( RivWellPathPartMgrTest, HidesPerforationPartsInInactiveCells )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.eclipseView );
    ASSERT_TRUE( model.wellPath );

    auto [perforation, filter, middleCell] = createPerforationWithFilter( model, model.eclipseCase, false );

    const auto* grid           = model.eclipseCase->mainGrid();
    auto*       activeCellInfo = model.eclipseCase->eclipseCaseData()->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_TRUE( activeCellInfo );
    const ReservoirCellIndex lastCellIndex( grid->cellIndexFromIJK( 2, 5, 13 ) );
    ASSERT_TRUE( activeCellInfo->isActive( lastCellIndex ) );
    activeCellInfo->setCellResultIndex( lastCellIndex, ActiveCellIndex( cvf::UNDEFINED_SIZE_T ) );

    // The inactive cell is still drawn without "Show Only Filtered Parts"
    const auto unfiltered = perforationBounds( model, perforation, false );
    ASSERT_FALSE( unfiltered.empty() );
    EXPECT_LT( unfiltered.front().min().z(), middleCell.min().z() );

    // With it, only the part in the first cell remains, above the excluded middle cell
    setShowOnlyFilteredParts( perforation, true );
    const auto filtered = perforationBounds( model, perforation, false );
    ASSERT_FALSE( filtered.empty() );
    for ( const auto& bounds : filtered )
    {
        EXPECT_GE( bounds.min().z(), middleCell.max().z() - 1e-5 );
    }
}

TEST_F( RivWellPathPartMgrTest, AppliesFilterFromAnotherCase )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.eclipseView );
    ASSERT_TRUE( model.wellPath );

    RiaImportEclipseCaseTools::openMockModel( RiaDefines::mockModelBasicWithResults() );
    const auto cases = RimProject::current()->eclipseCases();
    ASSERT_EQ( 2u, cases.size() );
    auto* otherCase = cases.front() == model.eclipseCase ? cases.back() : cases.front();

    auto [perforation, filter, middleCell] = createPerforationWithFilter( model, otherCase, false );
    setShowOnlyFilteredParts( perforation, true );

    expectPartsAboveAndBelowOnly( perforationBounds( model, perforation, false ), middleCell );
}

TEST_F( RivWellPathPartMgrTest, ReusesFilteredRangesUntilStaticGeometryIsRebuilt )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.eclipseView );
    ASSERT_TRUE( model.wellPath );

    auto [perforation, filter, middleCell] = createPerforationWithFilter( model, model.eclipseCase, false );
    setShowOnlyFilteredParts( perforation, true );

    cvf::ref<RivWellPathPartMgr> partManager = new RivWellPathPartMgr( model.wellPath, model.eclipseView );
    expectPartsAboveAndBelowOnly( perforationBounds( partManager.p(), model, perforation, false, true ), middleCell );

    // A dynamic-only update (time step change) reuses the cached ranges, as a range filter does not change with time
    filter->startIndexK = 12;
    filter->cellCountK  = 3;
    expectPartsAboveAndBelowOnly( perforationBounds( partManager.p(), model, perforation, false, false, 1 ), middleCell );

    // A static rebuild, as scheduled when a filter changes, recomputes them
    EXPECT_TRUE( perforationBounds( partManager.p(), model, perforation, false, true ).empty() );
}

TEST_F( RivWellPathPartMgrTest, EvaluatesDynamicFilterAtViewTimeStep )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.eclipseView );
    ASSERT_TRUE( model.wellPath );
    ASSERT_GE( model.eclipseCase->timeStepDates().size(), 2u );

    auto [perforation, rangeFilter, middleCell] = createPerforationWithFilter( model, model.eclipseCase, false );
    setShowOnlyFilteredParts( perforation, true );

    // Exclude cells with the value of the middle cell at time step 0. The mock results differ between time steps.
    const RigEclipseResultAddress address( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "Dynamic_Result_0" );
    auto*                         caseData = model.eclipseCase->eclipseCaseData();
    ASSERT_TRUE( caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL )->ensureKnownResultLoaded( address ) );

    const auto* grid      = caseData->mainGrid();
    const auto  pathCells = { grid->cellIndexFromIJK( 2, 5, 11 ), grid->cellIndexFromIJK( 2, 5, 12 ), grid->cellIndexFromIJK( 2, 5, 13 ) };
    const auto  valueAt   = [&]( size_t timeStep, size_t cellIndex )
    {
        auto accessor =
            RigResultAccessorFactory::createFromResultAddress( caseData, 0, RiaDefines::PorosityModelType::MATRIX_MODEL, timeStep, address );
        return accessor.notNull() ? accessor->cellScalar( cellIndex ) : HUGE_VAL;
    };
    const double excludedValue = valueAt( 0, grid->cellIndexFromIJK( 2, 5, 12 ) );
    const auto   isExcluded    = [&]( double value ) { return std::abs( value - excludedValue ) < 0.01; };
    for ( size_t cellIndex : pathCells )
    {
        EXPECT_FALSE( isExcluded( valueAt( 1, cellIndex ) ) );
        if ( cellIndex != grid->cellIndexFromIJK( 2, 5, 12 ) ) EXPECT_FALSE( isExcluded( valueAt( 0, cellIndex ) ) );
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

    // The same part manager is used for both time steps, as when stepping through time in a view
    cvf::ref<RivWellPathPartMgr> partManager = new RivWellPathPartMgr( model.wellPath, model.eclipseView );
    expectPartsAboveAndBelowOnly( perforationBounds( partManager.p(), model, perforation, false, true, 0 ), middleCell );

    const auto atSecondTimeStep = perforationBounds( partManager.p(), model, perforation, false, false, 1 );
    ASSERT_FALSE( atSecondTimeStep.empty() );
    for ( const auto& bounds : atSecondTimeStep )
    {
        EXPECT_LT( bounds.min().z(), middleCell.min().z() );
        EXPECT_GT( bounds.max().z(), middleCell.max().z() );
    }
}

TEST_F( RivWellPathPartMgrTest, ResetsShowOnlyFilteredPartsWhenFilterIsRemoved )
{
    const auto model = RiaFeatureTestModelBuilder::combinedModel();
    ASSERT_TRUE( model.eclipseCase );
    ASSERT_TRUE( model.wellPath );

    auto [perforation, filter, middleCell] = createPerforationWithFilter( model, model.eclipseCase, false );

    // Clearing the filter
    setShowOnlyFilteredParts( perforation, true );
    ASSERT_TRUE( perforation->showOnlyFilteredParts() );
    perforation->setCellFilter( nullptr );
    EXPECT_FALSE( perforation->showOnlyFilteredParts() );

    // Deleting the filter
    perforation->setCellFilter( filter );
    setShowOnlyFilteredParts( perforation, true );
    ASSERT_TRUE( perforation->showOnlyFilteredParts() );
    model.eclipseCase->dataFilterCollection()->removeFilter( filter );
    EXPECT_FALSE( perforation->cellFilter() );
    EXPECT_FALSE( perforation->showOnlyFilteredParts() );
}
