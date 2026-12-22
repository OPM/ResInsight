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

#include "RiaPropertyWriter.h"

#include "RifReaderMockModel.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"
#include "RigTypeSafeIndex.h"

#include "RimEclipseResultCase.h"

#include <cmath>
#include <memory>

namespace
{
const RigEclipseResultAddress s_address( RiaDefines::ResultCatType::GENERATED, "WRITTENPROP" );
const auto                    s_model = RiaDefines::PorosityModelType::MATRIX_MODEL;

class WriterFixture
{
public:
    WriterFixture()
        : m_resultCase( new RimEclipseResultCase )
    {
        m_caseData = new RigEclipseCaseData( m_resultCase.get() );

        cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
        mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
        mockReader->setCellCounts( cvf::Vec3st( 2, 2, 2 ) );
        mockReader->setResultInfo( 0, 3 );
        mockReader->enableWellData( false );
        mockReader->open( "", m_caseData.p() );
        m_caseData->mainGrid()->computeCachedData();

        m_resultCase->setReservoirData( m_caseData.p() );
    }

    RimEclipseCase& eclipseCase() { return *m_resultCase; }

    // resultIndices holds the result index of each of the 8 cells, or UNDEFINED_SIZE_T for inactive cells
    void setActiveCells( const std::vector<size_t>& resultIndices, size_t activeCellCount )
    {
        RigActiveCellInfo* info = m_caseData->activeCellInfo( s_model );
        for ( size_t i = 0; i < resultIndices.size(); i++ )
        {
            info->setCellResultIndex( ReservoirCellIndex( i ), ActiveCellIndex( resultIndices[i] ) );
        }
        info->setGridCount( 1 );
        info->setGridActiveCellCounts( 0, activeCellCount );
        info->computeDerivedData();
    }

    const std::vector<std::vector<double>>& frames()
    {
        return *m_resultCase->results( s_model )->modifiableCellScalarResultTimesteps( s_address );
    }

private:
    std::unique_ptr<RimEclipseResultCase> m_resultCase;
    cvf::ref<RigEclipseCaseData>          m_caseData;
};
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaPropertyWriter, RegisteringAResultAddsFramesOnlyOnce )
{
    WriterFixture fixture;

    ASSERT_TRUE( RiaPropertyWriter::registerResult( fixture.eclipseCase(), s_model, s_address, 3 ) );
    ASSERT_EQ( 3u, fixture.frames().size() );

    fixture.eclipseCase().results( s_model )->modifiableCellScalarResultTimesteps( s_address )->at( 1 ) = { 1.0, 2.0 };

    ASSERT_TRUE( RiaPropertyWriter::registerResult( fixture.eclipseCase(), s_model, s_address, 3 ) );
    EXPECT_EQ( 3u, fixture.frames().size() );
    EXPECT_EQ( 2u, fixture.frames()[1].size() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaPropertyWriter, ActiveCellsAreWrittenInOrderAndSurplusValuesAreIgnored )
{
    WriterFixture fixture;
    ASSERT_TRUE( RiaPropertyWriter::registerResult( fixture.eclipseCase(), s_model, s_address, 1 ) );

    auto writer = RiaPropertyWriter::openActiveCells( fixture.eclipseCase(), s_model, s_address, HUGE_VAL );
    ASSERT_TRUE( writer.has_value() );
    ASSERT_EQ( 8u, writer->valueCount() );

    ASSERT_TRUE( writer->beginFrame( 1 ) );
    const std::vector<double> first = { 1.0, 2.0, 3.0 };
    EXPECT_EQ( 3u, writer->write( first.data(), first.size() ) );

    // The remaining part of the frame is accepted, and the rest is ignored
    const std::vector<double> second = { 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0 };
    EXPECT_EQ( 5u, writer->write( second.data(), second.size() ) );

    const std::vector<double>& frame = fixture.frames()[1];
    ASSERT_EQ( 8u, frame.size() );
    EXPECT_EQ( 1.0, frame.front() );
    EXPECT_EQ( 8.0, frame.back() );

    // A new frame starts from the first cell, and cells without a value keep the fill value
    ASSERT_TRUE( writer->beginFrame( 2 ) );
    EXPECT_EQ( 1u, writer->write( first.data(), 1 ) );
    EXPECT_EQ( 1.0, fixture.frames()[2].front() );
    EXPECT_EQ( HUGE_VAL, fixture.frames()[2].back() );

    writer->finish();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaPropertyWriter, GridValuesGrowFramesAndCanBeMadeStatic )
{
    WriterFixture fixture;
    ASSERT_TRUE( RiaPropertyWriter::registerResult( fixture.eclipseCase(), s_model, s_address, 1 ) );

    EXPECT_FALSE( RiaPropertyWriter::openGrid( fixture.eclipseCase(), 7, s_model, s_address, 0.0 ).has_value() );

    auto writer = RiaPropertyWriter::openGrid( fixture.eclipseCase(), 0, s_model, s_address, 0.0 );
    ASSERT_TRUE( writer.has_value() );
    ASSERT_EQ( 8u, writer->valueCount() );

    ASSERT_TRUE( writer->beginFrame( 0 ) );
    const std::vector<double> values = { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 };
    EXPECT_EQ( 8u, writer->write( values.data(), values.size() ) );
    EXPECT_EQ( values, fixture.frames()[0] );

    // Only the first frame holds data
    writer->makeStaticIfOnlyFirstFrameHasData();
    EXPECT_EQ( 1u, fixture.frames().size() );

    // A frame after the existing ones is added
    ASSERT_TRUE( writer->beginFrame( 4 ) );
    EXPECT_EQ( 5u, fixture.frames().size() );
}

//--------------------------------------------------------------------------------------------------
/// The first frame defines the layout of all frames. A result written for all cells of a grid keeps
/// that layout when it is later written for the active cells.
//--------------------------------------------------------------------------------------------------
TEST( RiaPropertyWriter, GridAndActiveCellWritesKeepOneLayoutForAllFrames )
{
    const size_t inactive = cvf::UNDEFINED_SIZE_T;
    const double fill     = -1.0;

    // Cells 1 and 2 are coarsened, and share a result index
    const std::vector<size_t> resultIndices = { inactive, 0, 0, 1, 2, inactive, 3, 4 };
    const std::vector<double> gridValues    = { 1, 2, 3, 4, 5, 6, 7, 8 };
    const std::vector<double> activeValues  = { 10, 20, 30, 40, 50 };
    const std::vector<double> scattered     = { fill, 10, 10, 20, 30, fill, 40, 50 };

    for ( bool isGridWrittenFirst : { true, false } )
    {
        WriterFixture fixture;
        fixture.setActiveCells( resultIndices, activeValues.size() );
        ASSERT_TRUE( RiaPropertyWriter::registerResult( fixture.eclipseCase(), s_model, s_address, 1 ) );

        auto gridWriter   = RiaPropertyWriter::openGrid( fixture.eclipseCase(), 0, s_model, s_address, fill );
        auto activeWriter = RiaPropertyWriter::openActiveCells( fixture.eclipseCase(), s_model, s_address, fill );
        ASSERT_TRUE( gridWriter.has_value() && activeWriter.has_value() );

        auto writeGridFrame = [&]()
        {
            ASSERT_TRUE( gridWriter->beginFrame( 1 ) );
            EXPECT_EQ( gridValues.size(), gridWriter->write( gridValues.data(), gridValues.size() ) );
        };
        auto writeActiveFrame = [&]()
        {
            ASSERT_TRUE( activeWriter->beginFrame( 2 ) );
            EXPECT_EQ( activeValues.size(), activeWriter->write( activeValues.data(), activeValues.size() ) );
        };

        if ( isGridWrittenFirst )
        {
            writeGridFrame();
            writeActiveFrame();
        }
        else
        {
            writeActiveFrame();
            writeGridFrame();
        }

        EXPECT_EQ( gridValues.size(), fixture.frames()[0].size() );
        EXPECT_EQ( gridValues, fixture.frames()[1] );
        EXPECT_EQ( scattered, fixture.frames()[2] );
    }
}
