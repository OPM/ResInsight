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

#include "RiaGridPropertyReader.h"
#include "RiaPropertyCatalog.h"

#include "RifReaderMockModel.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"

#include "RimEclipseResultCase.h"

#include <cmath>
#include <memory>

namespace
{
const RigEclipseResultAddress s_gridAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "TESTGRIDPROP" );

class GridReaderFixture
{
public:
    GridReaderFixture()
        : m_resultCase( new RimEclipseResultCase )
    {
        m_caseData = new RigEclipseCaseData( m_resultCase.get() );

        cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
        mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
        mockReader->setCellCounts( cvf::Vec3st( 2, 2, 2 ) );
        mockReader->setResultInfo( 0, 0 );
        mockReader->enableWellData( false );
        mockReader->open( "", m_caseData.p() );
        m_caseData->mainGrid()->computeCachedData();
    }

    void setFrames( const std::vector<std::vector<double>>& frames )
    {
        results()->createResultEntry( s_gridAddress, true );
        *results()->modifiableCellScalarResultTimesteps( s_gridAddress ) = frames;
    }

    RigCaseCellResultsData* results() { return m_caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL ); }

    std::optional<RiaGridPropertyReader> reader( std::optional<double> infinityReplacement )
    {
        return RiaGridPropertyReader::open( m_caseData.p(), 0, RiaDefines::PorosityModelType::MATRIX_MODEL, s_gridAddress, infinityReplacement );
    }

    RigEclipseCaseData* caseData() { return m_caseData.p(); }

    std::vector<double> readFrame( RiaGridPropertyReader& reader, size_t frameIndex, size_t chunkSize )
    {
        EXPECT_TRUE( reader.beginFrame( frameIndex ) );

        std::vector<double> values;
        std::vector<double> chunk( chunkSize );
        size_t              count = 0;
        while ( ( count = reader.read( chunk.data(), chunkSize ) ) > 0 )
        {
            for ( size_t i = 0; i < count; i++ )
            {
                values.push_back( chunk[i] );
            }
        }
        return values;
    }

private:
    std::unique_ptr<RimEclipseResultCase> m_resultCase;
    cvf::ref<RigEclipseCaseData>          m_caseData;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// The values must not depend on the chunk size, and reading must not modify the stored frame
//--------------------------------------------------------------------------------------------------
TEST( RiaGridPropertyReader, ReadsAllCellsInOrderForAnyChunkSize )
{
    GridReaderFixture         fixture;
    const std::vector<double> frame = { 0, 1, 2, 3, 4, 5, 6, 7 };
    fixture.setFrames( { frame, { 10, 11, 12, 13, 14, 15, 16, 17 } } );

    auto reader = fixture.reader( std::nullopt );
    ASSERT_TRUE( reader.has_value() );
    EXPECT_EQ( 2u, reader->frameCount() );
    EXPECT_EQ( 8u, reader->valueCount() );

    EXPECT_EQ( frame, fixture.readFrame( *reader, 0, 100 ) );
    EXPECT_EQ( frame, fixture.readFrame( *reader, 0, 3 ) );
    EXPECT_EQ( frame, fixture.readFrame( *reader, 0, 1 ) );
    EXPECT_EQ( ( std::vector<double>{ 10, 11, 12, 13, 14, 15, 16, 17 } ), fixture.readFrame( *reader, 1, 5 ) );

    EXPECT_EQ( frame, fixture.results()->cellScalarResults( s_gridAddress, 0 ) );
}

//--------------------------------------------------------------------------------------------------
/// Cells without a value are HUGE_VAL, unless a replacement is requested. An empty frame is not modified.
//--------------------------------------------------------------------------------------------------
TEST( RiaGridPropertyReader, MissingValuesAndEmptyFrames )
{
    GridReaderFixture fixture;
    fixture.setFrames( { { 0, 1, 2, HUGE_VAL, 4, 5, 6, 7 }, {} } );

    auto keepMissing = fixture.reader( std::nullopt );
    ASSERT_TRUE( keepMissing.has_value() );
    EXPECT_EQ( ( std::vector<double>{ 0, 1, 2, HUGE_VAL, 4, 5, 6, 7 } ), fixture.readFrame( *keepMissing, 0, 100 ) );
    EXPECT_EQ( ( std::vector<double>( 8, HUGE_VAL ) ), fixture.readFrame( *keepMissing, 1, 100 ) );

    auto replaceMissing = fixture.reader( 0.0 );
    ASSERT_TRUE( replaceMissing.has_value() );
    EXPECT_EQ( ( std::vector<double>{ 0, 1, 2, 0, 4, 5, 6, 7 } ), fixture.readFrame( *replaceMissing, 0, 100 ) );
    EXPECT_EQ( ( std::vector<double>( 8, 0.0 ) ), fixture.readFrame( *replaceMissing, 1, 100 ) );

    EXPECT_TRUE( fixture.results()->cellScalarResults( s_gridAddress, 1 ).empty() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaGridPropertyReader, InvalidGridFrameAndResult )
{
    GridReaderFixture fixture;
    fixture.setFrames( { { 0, 1, 2, 3, 4, 5, 6, 7 } } );

    auto reader = fixture.reader( std::nullopt );
    ASSERT_TRUE( reader.has_value() );
    EXPECT_FALSE( reader->beginFrame( 1 ) );

    EXPECT_FALSE( RiaGridPropertyReader::open( fixture.caseData(),
                                               fixture.caseData()->gridCount(),
                                               RiaDefines::PorosityModelType::MATRIX_MODEL,
                                               s_gridAddress,
                                               std::nullopt )
                      .has_value() );

    EXPECT_FALSE( RiaGridPropertyReader::open( fixture.caseData(),
                                               0,
                                               RiaDefines::PorosityModelType::MATRIX_MODEL,
                                               RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "NOSUCH" ),
                                               std::nullopt )
                      .has_value() );
}

//--------------------------------------------------------------------------------------------------
/// A cell list is read in list order, and the values are the same for any chunk size
//--------------------------------------------------------------------------------------------------
TEST( RiaGridPropertyReader, ReadsListedCellsInListOrder )
{
    GridReaderFixture fixture;
    fixture.setFrames( { { 0, 1, 2, HUGE_VAL, 4, 5, 6, 7 } } );

    const std::vector<RiaGridCellRef> cells = { { 0, 6 }, { 0, 3 }, { 0, 0 }, { 0, 6 } };

    auto keepMissing =
        RiaGridPropertyReader::openForCells( fixture.caseData(), cells, RiaDefines::PorosityModelType::MATRIX_MODEL, s_gridAddress, std::nullopt );
    ASSERT_TRUE( keepMissing.has_value() );
    EXPECT_EQ( 4u, keepMissing->valueCount() );
    EXPECT_EQ( ( std::vector<double>{ 6, HUGE_VAL, 0, 6 } ), fixture.readFrame( *keepMissing, 0, 100 ) );
    EXPECT_EQ( ( std::vector<double>{ 6, HUGE_VAL, 0, 6 } ), fixture.readFrame( *keepMissing, 0, 1 ) );

    auto replaceMissing =
        RiaGridPropertyReader::openForCells( fixture.caseData(), cells, RiaDefines::PorosityModelType::MATRIX_MODEL, s_gridAddress, 0.0 );
    ASSERT_TRUE( replaceMissing.has_value() );
    EXPECT_EQ( ( std::vector<double>{ 6, 0, 0, 6 } ), fixture.readFrame( *replaceMissing, 0, 3 ) );
}

//--------------------------------------------------------------------------------------------------
/// A cell list with a cell outside the grid is rejected as a whole
//--------------------------------------------------------------------------------------------------
TEST( RiaGridPropertyReader, RejectsCellsOutsideTheGrid )
{
    GridReaderFixture fixture;
    fixture.setFrames( { { 0, 1, 2, 3, 4, 5, 6, 7 } } );

    for ( const RiaGridCellRef& badCell : { RiaGridCellRef{ 0, 8 }, RiaGridCellRef{ 1, 0 } } )
    {
        EXPECT_FALSE( RiaGridPropertyReader::openForCells( fixture.caseData(),
                                                           { { 0, 1 }, badCell },
                                                           RiaDefines::PorosityModelType::MATRIX_MODEL,
                                                           s_gridAddress,
                                                           std::nullopt )
                          .has_value() );
    }

    auto empty =
        RiaGridPropertyReader::openForCells( fixture.caseData(), {}, RiaDefines::PorosityModelType::MATRIX_MODEL, s_gridAddress, std::nullopt );
    ASSERT_TRUE( empty.has_value() );
    EXPECT_EQ( 0u, empty->valueCount() );
}

//--------------------------------------------------------------------------------------------------
/// Names are listed per category, and a missing result set gives an empty list
//--------------------------------------------------------------------------------------------------
TEST( RiaGridPropertyReader, PropertyCatalogListsNames )
{
    GridReaderFixture fixture;
    fixture.setFrames( { { 0, 1, 2, 3, 4, 5, 6, 7 } } );

    EXPECT_TRUE( RiaPropertyCatalog::names( fixture.results(), RiaDefines::ResultCatType::DYNAMIC_NATIVE ).contains( "TESTGRIDPROP" ) );
    EXPECT_FALSE( RiaPropertyCatalog::names( fixture.results(), RiaDefines::ResultCatType::STATIC_NATIVE ).contains( "TESTGRIDPROP" ) );
    EXPECT_TRUE( RiaPropertyCatalog::names( nullptr, RiaDefines::ResultCatType::DYNAMIC_NATIVE ).isEmpty() );

    EXPECT_FALSE( RiaPropertyCatalog::listedCategories().empty() );
}
