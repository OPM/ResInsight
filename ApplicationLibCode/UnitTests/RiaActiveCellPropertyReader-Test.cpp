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

#include "RiaActiveCellPropertyReader.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigTypeSafeIndex.h"

#include "RimEclipseResultCase.h"

#include <cmath>
#include <memory>

namespace
{
const double                  s_missing = -999.0;
const RigEclipseResultAddress s_address( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "TESTPROP" );

class ReaderFixture
{
public:
    ReaderFixture()
        : m_resultCase( new RimEclipseResultCase )
        , m_caseData( new RigEclipseCaseData( m_resultCase.get() ) )
    {
    }

    // resultIndices holds the result index of each reservoir cell, or UNDEFINED_SIZE_T for inactive cells
    void setActiveCells( const std::vector<size_t>& resultIndices, size_t activeCellCount )
    {
        auto info = m_caseData->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL );
        info->setReservoirCellCount( resultIndices.size() );
        for ( size_t i = 0; i < resultIndices.size(); i++ )
        {
            info->setCellResultIndex( ReservoirCellIndex( i ), ActiveCellIndex( resultIndices[i] ) );
        }
        info->setGridCount( 1 );
        info->setGridActiveCellCounts( 0, activeCellCount );
        info->computeDerivedData();
    }

    void setFrames( const std::vector<std::vector<double>>& frames )
    {
        results()->createResultEntry( s_address, true );
        *results()->modifiableCellScalarResultTimesteps( s_address ) = frames;
    }

    RigCaseCellResultsData* results() { return m_caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL ); }

    std::optional<RiaActiveCellPropertyReader> reader()
    {
        return RiaActiveCellPropertyReader::open( results(),
                                                  m_caseData->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL ),
                                                  s_address,
                                                  s_missing );
    }

    std::vector<double> readFrame( RiaActiveCellPropertyReader& reader, size_t frameIndex, size_t chunkSize )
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

const size_t s_inactive = cvf::UNDEFINED_SIZE_T;
} // namespace

//--------------------------------------------------------------------------------------------------
/// Input files store one value per reservoir cell, calculated and uploaded results one per active cell
//--------------------------------------------------------------------------------------------------
TEST( RiaActiveCellPropertyReader, AllCellAndActiveCellFramesGiveSameValues )
{
    ReaderFixture fixture;
    fixture.setActiveCells( { s_inactive, 0, s_inactive, 1, 2, s_inactive }, 3 );
    fixture.setFrames( { { 10, 11, 12, 13, 14, 15 }, { 21, 23, 24 } } );

    auto reader = fixture.reader();
    ASSERT_TRUE( reader.has_value() );
    EXPECT_EQ( 2u, reader->frameCount() );
    EXPECT_EQ( 3u, reader->valueCount() );

    EXPECT_EQ( ( std::vector<double>{ 11, 13, 14 } ), fixture.readFrame( *reader, 0, 100 ) );
    EXPECT_EQ( ( std::vector<double>{ 21, 23, 24 } ), fixture.readFrame( *reader, 1, 100 ) );
}

//--------------------------------------------------------------------------------------------------
/// The values must not depend on the chunk size, and reading must not modify the stored frame
//--------------------------------------------------------------------------------------------------
TEST( RiaActiveCellPropertyReader, ChunkedReadMatchesFullReadAndLeavesResultUnchanged )
{
    ReaderFixture fixture;
    fixture.setActiveCells( { s_inactive, 0, s_inactive, 1, 2, s_inactive }, 3 );
    const std::vector<double> allCellFrame = { 10, 11, 12, 13, 14, 15 };
    fixture.setFrames( { allCellFrame } );

    auto reader = fixture.reader();
    ASSERT_TRUE( reader.has_value() );

    const auto full = fixture.readFrame( *reader, 0, 100 );
    EXPECT_EQ( ( std::vector<double>{ 11, 13, 14 } ), full );
    EXPECT_EQ( full, fixture.readFrame( *reader, 0, 1 ) );
    EXPECT_EQ( full, fixture.readFrame( *reader, 0, 2 ) );

    EXPECT_EQ( allCellFrame, fixture.results()->cellScalarResults( s_address, 0 ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaActiveCellPropertyReader, MissingValuesAreReportedWithoutModifyingResult )
{
    ReaderFixture fixture;
    fixture.setActiveCells( { 0, 1, s_inactive, 2 }, 3 );
    fixture.setFrames( { {}, { 7, 8 } } );

    auto reader = fixture.reader();
    ASSERT_TRUE( reader.has_value() );

    EXPECT_EQ( ( std::vector<double>{ s_missing, s_missing, s_missing } ), fixture.readFrame( *reader, 0, 100 ) );
    EXPECT_EQ( ( std::vector<double>{ 7, 8, s_missing } ), fixture.readFrame( *reader, 1, 100 ) );

    EXPECT_TRUE( fixture.results()->cellScalarResults( s_address, 0 ).empty() );
    EXPECT_EQ( 2u, fixture.results()->cellScalarResults( s_address, 1 ).size() );
}

//--------------------------------------------------------------------------------------------------
/// Coarsened cells share a result index and the value is read once, to match the active cell count
//--------------------------------------------------------------------------------------------------
TEST( RiaActiveCellPropertyReader, CellsSharingResultIndexAreReadOnce )
{
    ReaderFixture fixture;
    fixture.setActiveCells( { 0, 0, 1, s_inactive }, 2 );
    fixture.setFrames( { { 5, 6 } } );

    auto reader = fixture.reader();
    ASSERT_TRUE( reader.has_value() );
    EXPECT_EQ( 2u, reader->valueCount() );

    EXPECT_EQ( ( std::vector<double>{ 5, 6 } ), fixture.readFrame( *reader, 0, 100 ) );
    EXPECT_EQ( ( std::vector<double>{ 5, 6 } ), fixture.readFrame( *reader, 0, 1 ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaActiveCellPropertyReader, InvalidFrameAndUnknownResult )
{
    ReaderFixture fixture;
    fixture.setActiveCells( { 0, 1 }, 2 );
    fixture.setFrames( { { 1, 2 } } );

    auto reader = fixture.reader();
    ASSERT_TRUE( reader.has_value() );
    EXPECT_FALSE( reader->beginFrame( 1 ) );

    auto missing = RiaActiveCellPropertyReader::open( fixture.results(),
                                                      fixture.results()->activeCellInfo(),
                                                      RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "NOSUCH" ),
                                                      s_missing );
    EXPECT_FALSE( missing.has_value() );
}
