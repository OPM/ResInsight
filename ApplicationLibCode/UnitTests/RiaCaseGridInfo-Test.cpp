/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026 Equinor ASA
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

#include "RiaCaseGridInfo.h"

#include "RifReaderMockModel.h"

#include "RigActiveCellInfo.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "RigTypeSafeIndex.h"

#include "RimEclipseResultCase.h"

#include <memory>

namespace
{
class GridInfoFixture
{
public:
    explicit GridInfoFixture( size_t resultCount, size_t timeStepCount )
        : m_resultCase( new RimEclipseResultCase )
    {
        m_caseData = new RigEclipseCaseData( m_resultCase.get() );

        cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
        mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
        mockReader->setCellCounts( cvf::Vec3st( 2, 3, 4 ) );
        mockReader->setResultInfo( resultCount, timeStepCount );
        mockReader->enableWellData( false );
        mockReader->open( "", m_caseData.p() );
        m_caseData->mainGrid()->computeCachedData();
    }

    RigEclipseCaseData* caseData() { return m_caseData.p(); }

private:
    std::unique_ptr<RimEclipseResultCase> m_resultCase;
    cvf::ref<RigEclipseCaseData>          m_caseData;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// Active cells are reported in reservoir order, with zero based indices
//--------------------------------------------------------------------------------------------------
TEST( RiaCaseGridInfo, DescribesActiveCellsInReservoirOrder )
{
    GridInfoFixture fixture( 0, 0 );

    const RiaCaseGridInfo gridInfo( fixture.caseData() );

    const auto dimensions = gridInfo.gridDimensions();
    ASSERT_EQ( 1u, dimensions.size() );
    EXPECT_EQ( ( std::array<size_t, 3>{ 2, 3, 4 } ), dimensions[0] );

    const size_t activeCount = fixture.caseData()->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL )->reservoirActiveCellCount();
    std::vector<RiaCellDescriptor> cells;
    gridInfo.forEachActiveCell( RiaDefines::PorosityModelType::MATRIX_MODEL,
                                [&cells]( const RiaCellDescriptor& cell ) { cells.push_back( cell ); } );
    ASSERT_EQ( activeCount, cells.size() );
    ASSERT_GT( cells.size(), 1u );

    EXPECT_EQ( 0u, cells[0].gridIndex );
    EXPECT_EQ( ( std::array<size_t, 3>{ 0, 0, 0 } ), cells[0].ijk );
    EXPECT_EQ( ( std::array<size_t, 3>{ 1, 0, 0 } ), cells[1].ijk );

    // The main grid is its own parent, and has no coarsening
    EXPECT_EQ( cells[1].gridIndex, cells[1].parentGridIndex );
    EXPECT_EQ( cells[1].ijk, cells[1].parentIjk );
    EXPECT_FALSE( cells[1].globalCoarseningBoxIndex.has_value() );

    EXPECT_TRUE( gridInfo.coarseningBoxes().empty() );
}

//--------------------------------------------------------------------------------------------------
/// Cell information and geometry have one row per active cell property value, also for coarsened
/// cells sharing a result index
//--------------------------------------------------------------------------------------------------
TEST( RiaCaseGridInfo, CoarsenedCellsAreDescribedOnce )
{
    GridInfoFixture fixture( 0, 0 );

    const auto         porosityModel = RiaDefines::PorosityModelType::MATRIX_MODEL;
    RigActiveCellInfo* info          = fixture.caseData()->activeCellInfo( porosityModel );
    for ( size_t cellIdx = 0; cellIdx < info->reservoirCellCount(); cellIdx++ )
    {
        const size_t resultIdx = cellIdx < 2 ? 0 : ( cellIdx == 2 ? 1 : cvf::UNDEFINED_SIZE_T );
        info->setCellResultIndex( ReservoirCellIndex( cellIdx ), ActiveCellIndex( resultIdx ) );
    }
    info->setGridCount( 1 );
    info->setGridActiveCellCounts( 0, 2 );
    info->computeDerivedData();

    std::vector<std::array<size_t, 3>> ijk;
    RiaCaseGridInfo( fixture.caseData() )
        .forEachActiveCell( porosityModel, [&ijk]( const RiaCellDescriptor& cell ) { ijk.push_back( cell.ijk ); } );

    EXPECT_EQ( ( std::vector<std::array<size_t, 3>>{ { 0, 0, 0 }, { 0, 1, 0 } } ), ijk );
}

//--------------------------------------------------------------------------------------------------
/// Time steps are taken from the result with the most time steps
//--------------------------------------------------------------------------------------------------
TEST( RiaCaseGridInfo, TimeSteps )
{
    GridInfoFixture withoutTimeSteps( 0, 0 );
    EXPECT_FALSE( RiaCaseGridInfo::timeStepDates( withoutTimeSteps.caseData() ).has_value() );
    EXPECT_FALSE( RiaCaseGridInfo::daysSinceStart( withoutTimeSteps.caseData() ).has_value() );
    EXPECT_FALSE( RiaCaseGridInfo::daysSinceStart( nullptr ).has_value() );

    GridInfoFixture withTimeSteps( 1, 3 );

    const auto dates = RiaCaseGridInfo::timeStepDates( withTimeSteps.caseData() );
    ASSERT_TRUE( dates.has_value() );
    ASSERT_EQ( 3u, dates->size() );
    EXPECT_EQ( 2012, ( *dates )[0].date().year() );
    EXPECT_EQ( 2014, ( *dates )[2].date().year() );

    const auto days = RiaCaseGridInfo::daysSinceStart( withTimeSteps.caseData() );
    ASSERT_TRUE( days.has_value() );
    EXPECT_EQ( ( std::vector<double>{ 0.0, 1.0, 2.0 } ), *days );
}
