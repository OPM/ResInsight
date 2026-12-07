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
#include "RiaResultNames.h"
#include "RiaTestDataDirectory.h"

#include "RifReaderEclipseOutput.h"

#include "RimEclipseResultCase.h"

#include "RigActiveCellInfo.h"
#include "RigAquiferNumberResultCalculator.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"

#include <QDir>
#include <QFile>

#include <cmath>
#include <limits>
#include <memory>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigAquiferNumberResultCalculatorTest, DecodeBitmask )
{
    using Calc = RigAquiferNumberResultCalculator;

    auto none = Calc::decode( 0.0 );
    EXPECT_EQ( 0, none.aquiferCount );
    EXPECT_EQ( 0, none.lowestAquiferNumber );

    auto first = Calc::decode( 1.0 );
    EXPECT_EQ( 1, first.aquiferCount );
    EXPECT_EQ( 1, first.lowestAquiferNumber );

    auto fifteenth = Calc::decode( 16384.0 );
    EXPECT_EQ( 1, fifteenth.aquiferCount );
    EXPECT_EQ( 15, fifteenth.lowestAquiferNumber );

    auto highest = Calc::decode( 1073741824.0 );
    EXPECT_EQ( 1, highest.aquiferCount );
    EXPECT_EQ( 31, highest.lowestAquiferNumber );

    // Connected to aquifers 1 and 3
    auto multiple = Calc::decode( 5.0 );
    EXPECT_EQ( 2, multiple.aquiferCount );
    EXPECT_EQ( 1, multiple.lowestAquiferNumber );

    // Numerical aquifer cell of aquifer 2 is written as a negative value
    auto aquiferCell = Calc::decode( -2.0 );
    EXPECT_EQ( 1, aquiferCell.aquiferCount );
    EXPECT_EQ( -2, aquiferCell.lowestAquiferNumber );

    auto highestAquiferCell = Calc::decode( -2147483648.0 );
    EXPECT_EQ( -32, highestAquiferCell.lowestAquiferNumber );
    EXPECT_EQ( 1, highestAquiferCell.aquiferCount );
    EXPECT_EQ( 31, Calc::decode( 1073741824.0 ).lowestAquiferNumber );

    EXPECT_EQ( 0, Calc::decode( std::numeric_limits<double>::infinity() ).aquiferCount );
    EXPECT_EQ( 0, Calc::decode( std::nan( "" ) ).aquiferCount );
    EXPECT_EQ( 0, Calc::decode( 1.5 ).aquiferCount );
    EXPECT_EQ( 0, Calc::decode( 1.0e12 ).aquiferCount );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigAquiferNumberResultCalculatorTest, AquiferResultsAreDerivedFromAquifern )
{
    QDir baseFolder( TEST_MODEL_DIR );
    ASSERT_TRUE( baseFolder.cd( "Case_with_10_timesteps/Real0" ) );

    QString filePath = baseFolder.absoluteFilePath( "BRUGGE_0000.EGRID" );
    ASSERT_TRUE( QFile::exists( filePath ) );

    auto                         resultCase  = std::make_unique<RimEclipseResultCase>();
    cvf::ref<RigEclipseCaseData> eclipseCase = new RigEclipseCaseData( resultCase.get() );

    cvf::ref<RifReaderEclipseOutput> reader = new RifReaderEclipseOutput;
    ASSERT_TRUE( reader->open( filePath, eclipseCase.p() ) );
    resultCase->setReservoirData( eclipseCase.p() );

    RigCaseCellResultsData* resultsData = eclipseCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_NE( resultsData, nullptr );

    const size_t activeCellCount = resultsData->activeCellInfo()->reservoirActiveCellCount();
    ASSERT_GT( activeCellCount, 8u );

    const RigEclipseResultAddress aquifernAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::aquifern() );
    resultsData->addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::aquifern(), false, activeCellCount );

    const std::vector<double> input = { 0.0, 1.0, 2.0, 4.0, 16384.0, 5.0, -2.0 };

    std::vector<double>* aquifernValues = resultsData->modifiableCellScalarResult( aquifernAddress, 0 );
    ASSERT_NE( aquifernValues, nullptr );
    std::fill( aquifernValues->begin(), aquifernValues->end(), 0.0 );
    std::copy( input.begin(), input.end(), aquifernValues->begin() );

    const RigEclipseResultAddress numberAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riAquifern() );
    const RigEclipseResultAddress countAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riAquiferCount() );
    resultsData->addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE,
                                        RiaResultNames::riAquifern(),
                                        false,
                                        0,
                                        RiaDefines::ResultDataType::INTEGER );
    resultsData->addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE,
                                        RiaResultNames::riAquiferCount(),
                                        false,
                                        0,
                                        RiaDefines::ResultDataType::INTEGER );

    ASSERT_TRUE( resultsData->ensureKnownResultLoaded( numberAddress ) );

    const auto& numbers = resultsData->cellScalarResults( numberAddress, 0 );
    const auto& counts  = resultsData->cellScalarResults( countAddress, 0 );
    ASSERT_EQ( numbers.size(), activeCellCount );
    ASSERT_EQ( counts.size(), activeCellCount );

    const std::vector<double> expectedNumbers = { 0, 1, 2, 3, 15, 1, -2 };
    const std::vector<double> expectedCounts  = { 0, 1, 1, 1, 1, 2, 1 };
    for ( size_t i = 0; i < input.size(); i++ )
    {
        EXPECT_EQ( expectedNumbers[i], numbers[i] ) << "cell " << i;
        EXPECT_EQ( expectedCounts[i], counts[i] ) << "cell " << i;
    }

    // Cells without aquifer information have number 0
    EXPECT_EQ( 0.0, numbers[input.size()] );
    EXPECT_EQ( 0.0, counts[input.size()] );

    EXPECT_TRUE( RiaResultNames::isCategoryResult( RiaResultNames::riAquifern() ) );
}
