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
#include "RiaPreferencesGrid.h"
#include "RiaResultNames.h"
#include "RiaTestDataDirectory.h"

#include "RifReaderMockModel.h"
#include "RifReaderSettings.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultInfo.h"
#include "RigFormationNames.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"

#include "RimEclipseResultCase.h"

#include <QDir>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Number of values, number of finite values and the sum of the finite values. Undefined values are
/// stored as HUGE_VAL.
//--------------------------------------------------------------------------------------------------
struct ValueSummary
{
    size_t valueCount  = 0;
    size_t finiteCount = 0;
    double sum         = 0.0;
};

ValueSummary summarize( const std::vector<double>& values )
{
    ValueSummary summary;
    summary.valueCount = values.size();

    for ( double value : values )
    {
        if ( !std::isfinite( value ) ) continue;

        summary.finiteCount++;
        summary.sum += value;
    }

    return summary;
}

void expectSummary( const QString& name, const std::vector<double>& values, const ValueSummary& expected, double relativeTolerance = 1.0e-8 )
{
    const ValueSummary actual = summarize( values );

    EXPECT_EQ( expected.valueCount, actual.valueCount ) << name.toStdString();
    EXPECT_EQ( expected.finiteCount, actual.finiteCount ) << name.toStdString();
    EXPECT_NEAR( expected.sum, actual.sum, relativeTolerance * std::abs( expected.sum ) ) << name.toStdString();

    if ( ::testing::Test::HasNonfatalFailure() )
    {
        std::cout << std::setprecision( 17 ) << "    " << name.toStdString() << ": { " << actual.valueCount << ", " << actual.finiteCount
                  << ", " << actual.sum << " }\n";
    }
}

RigEclipseResultAddress staticAddress( const QString& name )
{
    return RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, name );
}

RigEclipseResultAddress allanAddress( const QString& name )
{
    return RigEclipseResultAddress( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, name );
}

// openReservoirCase() creates the placeholder entries, and associates the transmissibilities of the non-neighbor
// connections with the combined result. The reader and the reader settings are set explicitly, as the default
// values are taken from the preferences of the user.
std::unique_ptr<RimEclipseResultCase> openModelForValues( const QString& relativeGridFile, bool importFaults = true )
{
    RifReaderSettings readerSettings;
    readerSettings.importFaults                        = importFaults;
    readerSettings.importNNCs                          = true;
    readerSettings.includeInactiveCellsInFaultGeometry = false;
    readerSettings.skipWellData                        = true;

    auto resultCase = std::make_unique<RimEclipseResultCase>();
    resultCase->setReaderSettings( readerSettings );
    resultCase->setCaseInfo( "values", QDir( TEST_MODEL_DIR ).absoluteFilePath( relativeGridFile ) );

    // The reader is selected from the preferences when the case is opened
    auto onlyLoadActiveCells = dynamic_cast<caf::PdmField<bool>*>( RiaPreferencesGrid::current()->findField( "onlyLoadActiveCells" ) );
    EXPECT_NE( nullptr, onlyLoadActiveCells );
    if ( !onlyLoadActiveCells ) return nullptr;

    const bool previousOnlyLoadActiveCells = onlyLoadActiveCells->value();
    const auto previousReaderOverride      = RiaPreferencesGrid::current()->gridModelReaderOverride();

    onlyLoadActiveCells->setValue( false );
    RiaPreferencesGrid::current()->setGridModelReaderOverride( RiaDefines::GridModelReader::OPM_COMMON );

    EXPECT_TRUE( resultCase->openReservoirCase() );

    onlyLoadActiveCells->setValue( previousOnlyLoadActiveCells );
    RiaPreferencesGrid::current()->setGridModelReaderOverride( previousReaderOverride );

    return resultCase;
}

// A model with faults, non-neighbor connections and a local grid
std::unique_ptr<RimEclipseResultCase> openModelWithFaults()
{
    return openModelForValues( "TEST10K_FLT_LGR_NNC/TEST10K_FLT_LGR_NNC.EGRID" );
}

using ResultSummaries = std::vector<std::pair<std::string, ValueSummary>>;

//--------------------------------------------------------------------------------------------------
/// Loads all the results computed by ResInsight, and summarizes the values of all time steps. The
/// completion type depends on the well paths of the project, and is not included.
//--------------------------------------------------------------------------------------------------
ResultSummaries summarizeComputedResults( RigCaseCellResultsData* results )
{
    ResultSummaries summaries;

    for ( const auto& address : results->existingResults() )
    {
        if ( !results->mustBeCalculated( address ) ) continue;
        if ( address.resultName() == RiaResultNames::completionTypeResultName() ) continue;

        results->ensureKnownResultLoaded( address );

        ValueSummary summary;
        for ( const auto& values : results->cellScalarResults( address ) )
        {
            const ValueSummary timeStepSummary = summarize( values );
            summary.valueCount += timeStepSummary.valueCount;
            summary.finiteCount += timeStepSummary.finiteCount;
            summary.sum += timeStepSummary.sum;
        }

        summaries.push_back(
            { std::to_string( static_cast<int>( address.resultCatType() ) ) + "|" + address.resultName().toStdString(), summary } );
    }

    return summaries;
}

void expectComputedResults( RigCaseCellResultsData* results, const ResultSummaries& expected )
{
    const ResultSummaries actual = summarizeComputedResults( results );

    EXPECT_EQ( expected.size(), actual.size() );
    for ( size_t i = 0; i < std::min( expected.size(), actual.size() ); i++ )
    {
        EXPECT_EQ( expected[i].first, actual[i].first );
        EXPECT_EQ( expected[i].second.valueCount, actual[i].second.valueCount ) << actual[i].first;
        EXPECT_EQ( expected[i].second.finiteCount, actual[i].second.finiteCount ) << actual[i].first;
        EXPECT_NEAR( expected[i].second.sum, actual[i].second.sum, 1.0e-8 * std::abs( expected[i].second.sum ) ) << actual[i].first;
    }

    if ( ::testing::Test::HasFailure() )
    {
        std::cout << std::setprecision( 17 );
        for ( const auto& [name, summary] : actual )
        {
            std::cout << "        { \"" << name << "\", { " << summary.valueCount << ", " << summary.finiteCount << ", " << summary.sum
                      << " } },\n";
        }
    }
}

void expectCellSummary( RigCaseCellResultsData* results, const QString& name, const ValueSummary& expected )
{
    const auto address = staticAddress( name );
    ASSERT_TRUE( results->hasResultEntry( address ) ) << name.toStdString();
    ASSERT_TRUE( results->ensureKnownResultLoaded( address ) ) << name.toStdString();

    expectSummary( name, results->cellScalarResults( address, 0 ), expected );
}

void expectNncSummary( RimEclipseResultCase*          resultCase,
                       const RigEclipseResultAddress& address,
                       const ValueSummary&            expected,
                       double                         relativeTolerance = 1.0e-8 )
{
    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_TRUE( results->hasResultEntry( address ) ) << address.resultName().toStdString();
    ASSERT_TRUE( results->ensureKnownResultLoaded( address ) ) << address.resultName().toStdString();

    const std::vector<double>* nncValues = resultCase->eclipseCaseData()->mainGrid()->nncData()->staticConnectionScalarResult( address );
    ASSERT_NE( nullptr, nncValues ) << address.resultName().toStdString();

    expectSummary( "NNC " + address.resultName(), *nncValues, expected, relativeTolerance );
}

RigFormationNames createFormationNames( int firstFormationLayerCount )
{
    RigFormationNames formationNames;
    formationNames.appendFormationRangeHeight( "Upper", firstFormationLayerCount );
    formationNames.appendFormationRangeHeight( "Middle", 10 );
    formationNames.appendFormationRangeHeight( "Lower", 100 );

    return formationNames;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// The values are recorded from the implementation in RigCaseCellResultsData, before the results were
/// moved to calculators
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, TransmissibilityValuesForCells )
{
    auto resultCase = openModelWithFaults();
    ASSERT_NE( nullptr, resultCase );
    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    expectCellSummary( results, RiaResultNames::riTranXResultName(), { 11125, 11125, 5122.9112588501112 } );
    expectCellSummary( results, RiaResultNames::riTranYResultName(), { 11125, 11125, 82.99697674167254 } );
    expectCellSummary( results, RiaResultNames::riTranZResultName(), { 11125, 11125, 25769.000424726168 } );

    expectCellSummary( results, RiaResultNames::riMultXResultName(), { 11125, 11125, 9538.8547713032003 } );
    expectCellSummary( results, RiaResultNames::riMultYResultName(), { 11125, 11125, 9564.5997099965844 } );
    expectCellSummary( results, RiaResultNames::riMultZResultName(), { 11125, 11125, 9739.0221921702141 } );

    expectCellSummary( results, RiaResultNames::riAreaNormTranXResultName(), { 11125, 10931, 78.209063256293589 } );
    expectCellSummary( results, RiaResultNames::riAreaNormTranYResultName(), { 11125, 10731, 0.54488948293214434 } );
    expectCellSummary( results, RiaResultNames::riAreaNormTranZResultName(), { 11125, 11125, 3.4377489468360278 } );
}

TEST( RigFaceResultCalculators, TransmissibilityValuesForNncs )
{
    auto resultCase = openModelWithFaults();
    ASSERT_NE( nullptr, resultCase );

    expectNncSummary( resultCase.get(), staticAddress( RiaResultNames::combinedRiTranResultName() ), { 3345, 2493, 5.2008085396262667 } );

    // The multiplier is the transmissibility divided by riTRAN. A small riTRAN amplifies the rounding differences
    // between compilers, and a larger tolerance is required.
    const double riMultRelativeTolerance = 1.0e-5;
    expectNncSummary( resultCase.get(),
                      staticAddress( RiaResultNames::combinedRiMultResultName() ),
                      { 3345, 2493, 1541.4273646578647 },
                      riMultRelativeTolerance );

    expectNncSummary( resultCase.get(),
                      staticAddress( RiaResultNames::combinedRiAreaNormTranResultName() ),
                      { 3345, 3345, 0.034797233787808517 } );
}

//--------------------------------------------------------------------------------------------------
/// A result with values is not recomputed when it is requested again. When it is recomputed, the results
/// computed from it are cleared.
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, TransmissibilityIsComputedOnce )
{
    const auto riTranAddress = staticAddress( RiaResultNames::riTranXResultName() );
    const auto riMultAddress = staticAddress( RiaResultNames::riMultXResultName() );

    auto resultCase = openModelWithFaults();
    ASSERT_NE( nullptr, resultCase );
    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    ASSERT_TRUE( results->ensureKnownResultLoaded( riMultAddress ) );
    ASSERT_TRUE( results->isResultLoaded( riTranAddress ) );
    const double computedValue = results->cellScalarResults( riTranAddress, 0 )[0];

    // Mark the result, to see that it is not recomputed
    results->modifiableCellScalarResult( riTranAddress, 0 )->at( 0 ) = -1.0;
    ASSERT_TRUE( results->ensureKnownResultLoaded( riTranAddress ) );
    EXPECT_EQ( -1.0, results->cellScalarResults( riTranAddress, 0 )[0] );
    EXPECT_TRUE( results->isResultLoaded( riMultAddress ) );

    results->clearScalarResult( riTranAddress );
    ASSERT_TRUE( results->ensureKnownResultLoaded( riTranAddress ) );
    EXPECT_EQ( computedValue, results->cellScalarResults( riTranAddress, 0 )[0] );
    EXPECT_FALSE( results->isResultLoaded( riMultAddress ) );
}

//--------------------------------------------------------------------------------------------------
/// The faults are computed by the fault distance calculator when the grid is opened without fault
/// import. The results using the connection geometry of the faults are then cleared.
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, TransmissibilityIsRecomputedWhenFaultsAreComputed )
{
    const auto riTranAddress         = staticAddress( RiaResultNames::riTranXResultName() );
    const auto riMultAddress         = staticAddress( RiaResultNames::riMultXResultName() );
    const auto riAreaNormTranAddress = staticAddress( RiaResultNames::riAreaNormTranXResultName() );

    const bool importFaults = false;
    auto       resultCase   = openModelForValues( "TEST10K_FLT_LGR_NNC/TEST10K_FLT_LGR_NNC.EGRID", importFaults );
    ASSERT_NE( nullptr, resultCase );
    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    // The values with faults, see TransmissibilityValuesForCells
    const double riTranSumWithFaults = 5122.9112588501112;

    for ( const auto& address : { riTranAddress, riMultAddress, riAreaNormTranAddress } )
    {
        ASSERT_TRUE( results->ensureKnownResultLoaded( address ) );
        ASSERT_TRUE( results->isResultLoaded( address ) );
    }
    EXPECT_GT( std::abs( summarize( results->cellScalarResults( riTranAddress, 0 ) ).sum - riTranSumWithFaults ), 1.0 );

    ASSERT_TRUE( results->ensureKnownResultLoaded( staticAddress( RiaResultNames::faultDistanceName() ) ) );

    for ( const auto& address : { riTranAddress, riMultAddress, riAreaNormTranAddress } )
    {
        EXPECT_FALSE( results->isResultLoaded( address ) ) << address.resultName().toStdString();
    }

    expectCellSummary( results, RiaResultNames::riTranXResultName(), { 11125, 11125, riTranSumWithFaults } );
}

//--------------------------------------------------------------------------------------------------
/// The combined results have no values of their own, the values of the components are loaded
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, CombinedResultLoadsComponents )
{
    auto resultCase = openModelWithFaults();
    ASSERT_NE( nullptr, resultCase );
    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->freeAllocatedResultsData( {}, std::nullopt );

    const auto combinedAddress = staticAddress( RiaResultNames::combinedTransmissibilityResultName() );
    ASSERT_TRUE( results->hasResultEntry( combinedAddress ) );
    ASSERT_TRUE( results->ensureKnownResultLoaded( combinedAddress ) );

    EXPECT_FALSE( results->isResultLoaded( combinedAddress ) );
    EXPECT_TRUE( results->isResultLoaded( staticAddress( "TRANX" ) ) );
    EXPECT_TRUE( results->isResultLoaded( staticAddress( "TRANY" ) ) );
    EXPECT_TRUE( results->isResultLoaded( staticAddress( "TRANZ" ) ) );
}

//--------------------------------------------------------------------------------------------------
/// A combined result gets an entry when all the components have an entry
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, CombinedResultRequiresAllComponents )
{
    auto resultCase = std::make_unique<RimEclipseResultCase>();
    auto caseData   = new RigEclipseCaseData( resultCase.get() );

    cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
    mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
    mockReader->setCellCounts( cvf::Vec3st( 2, 2, 2 ) );
    mockReader->setResultInfo( 0, 0 );
    mockReader->enableWellData( false );
    mockReader->open( "", caseData );
    caseData->mainGrid()->computeCachedData();
    resultCase->setReservoirData( caseData );

    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    const RigEclipseResultAddress waterFluxAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::combinedWaterFluxResultName() );
    const RigEclipseResultAddress oilFluxAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::combinedOilFluxResultName() );
    const auto                    multAddress = staticAddress( RiaResultNames::combinedMultResultName() );

    for ( const QString name : { "FLRWATI+", "FLRWATJ+", "FLRWATK+", "FLROILI+", "FLROILJ+" } )
    {
        results->createResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, name ), false );
    }

    for ( const QString name : { "MULTX", "MULTX-", "MULTY", "MULTY-", "MULTZ", "MULTZ-" } )
    {
        results->createResultEntry( staticAddress( name ), false );
    }

    results->createPlaceholderResultEntries();

    EXPECT_TRUE( results->hasResultEntry( waterFluxAddress ) );
    EXPECT_FALSE( results->hasResultEntry( oilFluxAddress ) );
    EXPECT_TRUE( results->hasResultEntry( multAddress ) );

    EXPECT_TRUE( results->ensureKnownResultLoaded( waterFluxAddress ) );
    EXPECT_TRUE( results->ensureKnownResultLoaded( multAddress ) );
}

//--------------------------------------------------------------------------------------------------
/// A request for one time step of a combined flux result loads the components for that time step only
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, CombinedFluxLoadsComponentsForOneTimeStep )
{
    const size_t timeStepCount     = 3;
    const size_t requestedTimeStep = 1;

    auto resultCase = std::make_unique<RimEclipseResultCase>();
    auto caseData   = new RigEclipseCaseData( resultCase.get() );

    cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
    mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
    mockReader->setCellCounts( cvf::Vec3st( 2, 2, 2 ) );
    mockReader->setResultInfo( 1, timeStepCount );
    mockReader->enableWellData( false );
    mockReader->open( "", caseData );
    caseData->mainGrid()->computeCachedData();
    resultCase->setReservoirData( caseData );

    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->setReaderInterface( mockReader.p() );

    const RigEclipseResultAddress mockResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "Dynamic_Result_0" );
    ASSERT_EQ( timeStepCount, results->timeStepInfos( mockResultAddress ).size() );

    std::vector<RigEclipseResultAddress> componentAddresses;
    for ( const QString name : { "FLRWATI+", "FLRWATJ+", "FLRWATK+" } )
    {
        const RigEclipseResultAddress address( RiaDefines::ResultCatType::DYNAMIC_NATIVE, name );
        results->createResultEntry( address, false );
        results->setTimeStepInfos( address, results->timeStepInfos( mockResultAddress ) );
        componentAddresses.push_back( address );
    }

    results->createPlaceholderResultEntries();

    const RigEclipseResultAddress waterFluxAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::combinedWaterFluxResultName() );
    ASSERT_TRUE( results->hasResultEntry( waterFluxAddress ) );
    ASSERT_NE( cvf::UNDEFINED_SIZE_T, results->findOrLoadKnownScalarResultForTimeStep( waterFluxAddress, requestedTimeStep ) );

    for ( const auto& address : componentAddresses )
    {
        const auto& valuesAllTimeSteps = results->cellScalarResults( address );
        ASSERT_EQ( timeStepCount, valuesAllTimeSteps.size() ) << address.resultName().toStdString();

        for ( size_t timeStep = 0; timeStep < timeStepCount; timeStep++ )
        {
            EXPECT_EQ( timeStep != requestedTimeStep, valuesAllTimeSteps[timeStep].empty() )
                << address.resultName().toStdString() << " time step " << timeStep;
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// The Allan results are computed from the active formation names, and are recomputed when the
/// formation names change
//--------------------------------------------------------------------------------------------------
TEST( RigFaceResultCalculators, AllanValues )
{
    const auto allanResultAddress  = allanAddress( RiaResultNames::formationAllanResultName() );
    const auto binaryResultAddress = allanAddress( RiaResultNames::formationBinaryAllanResultName() );

    auto resultCase = openModelWithFaults();
    ASSERT_NE( nullptr, resultCase );
    auto results = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    // No values without formation names
    EXPECT_TRUE( results->ensureKnownResultLoaded( binaryResultAddress ) );
    EXPECT_FALSE( results->isResultLoaded( binaryResultAddress ) );

    {
        const RigFormationNames formationNames = createFormationNames( 5 );
        results->setActiveFormationNames( &formationNames );

        ASSERT_TRUE( results->ensureKnownResultLoaded( binaryResultAddress ) );
        expectSummary( "Binary Allan", results->cellScalarResults( binaryResultAddress, 0 ), { 316224, 316224, 0.0 } );
        expectSummary( "Allan", results->cellScalarResults( allanResultAddress, 0 ), { 316224, 316224, 430416.0 } );

        expectNncSummary( resultCase.get(), binaryResultAddress, { 3345, 3345, 293.0 } );
        expectNncSummary( resultCase.get(), allanResultAddress, { 3345, 3345, 6604.0 } );
    }

    {
        const RigFormationNames formationNames = createFormationNames( 15 );
        results->setActiveFormationNames( &formationNames );

        // Both results are recomputed when one of them is requested
        ASSERT_TRUE( results->ensureKnownResultLoaded( binaryResultAddress ) );

        const RigNNCData* nncData = resultCase->eclipseCaseData()->mainGrid()->nncData();
        ASSERT_NE( nullptr, nncData->staticConnectionScalarResult( allanResultAddress ) );
        expectSummary( "NNC Allan", *nncData->staticConnectionScalarResult( allanResultAddress ), { 3345, 3345, 5428.0 } );
        expectSummary( "Allan", results->cellScalarResults( allanResultAddress, 0 ), { 316224, 316224, 254736.0 } );
    }

    // No values for the cells or for the non-neighbor connections when the formation names are removed
    {
        results->setActiveFormationNames( nullptr );

        EXPECT_TRUE( results->ensureKnownResultLoaded( binaryResultAddress ) );
        EXPECT_FALSE( results->isResultLoaded( binaryResultAddress ) );
        EXPECT_FALSE( results->isResultLoaded( allanResultAddress ) );

        const RigNNCData* nncData = resultCase->eclipseCaseData()->mainGrid()->nncData();
        EXPECT_EQ( nullptr, nncData->staticConnectionScalarResult( binaryResultAddress ) );
        EXPECT_EQ( nullptr, nncData->staticConnectionScalarResult( allanResultAddress ) );
    }
}

//--------------------------------------------------------------------------------------------------
/// The values of all the results computed by ResInsight, recorded before the calculators were changed
/// to access the result values through the calculator base class
//--------------------------------------------------------------------------------------------------
TEST( DISABLED_RigResultCalculatorValues, ModelWithFaults )
{
    auto resultCase = openModelWithFaults();
    ASSERT_NE( nullptr, resultCase );

    expectComputedResults( resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL ),
                           {
                               { "1|riCELLVOLUME", { 11125, 10962, 218452415.52118686 } },
                               { "6|Binary Formation Allan", { 0, 0, 0 } },
                               { "6|Formation Allan", { 0, 0, 0 } },
                               { "1|riNncCells", { 11125, 11125, 1715 } },
                               { "1|TRANXYZ", { 0, 0, 0 } },
                               { "1|FAULTDIST", { 11125, 11125, 3115730.8692506715 } },
                               { "10|MINANGLE_TOPBASE", { 11125, 11125, 991113.75989932881 } },
                               { "10|MAXANGLE_TOPBASE", { 11125, 11125, 1011334.6046728614 } },
                               { "10|MINANGLE_SIDES", { 11125, 11125, 715320.84625121742 } },
                               { "10|MAXANGLE_SIDES", { 11125, 11125, 1286993.2167373013 } },
                               { "10|MINANGLE_TOPBASE_PROJ", { 11125, 11125, 991170.1989927945 } },
                               { "10|MAXANGLE_TOPBASE_PROJ", { 11125, 11125, 1011376.5453687001 } },
                               { "10|COLLAPSED_FLAG", { 11125, 11125, 1 } },
                               { "10|FAULTED_FLAG", { 11125, 11125, 7958 } },
                               { "10|NEGATIVE_THICKNESS_FLAG", { 11125, 11125, 0 } },
                               { "10|CONCAVE_PROJ_FLAG", { 11125, 11125, 0 } },
                               { "1|INDEX_I", { 11125, 11125, 284899 } },
                               { "1|INDEX_J", { 11125, 11125, 473399 } },
                               { "1|INDEX_K", { 11125, 11125, 271851 } },
                               { "1|MOBPORV", { 11125, 11125, 16921751.696793146 } },
                               { "0|riPORV*SOIL", { 100125, 100125, 22224738.084819011 } },
                               { "0|riPORV*SGAS", { 100125, 100125, 74991874.839809805 } },
                               { "0|riPORV*(SOIL+SGAS)", { 100125, 100125, 97216612.924628794 } },
                               { "1|riTRANXbyArea", { 11125, 10931, 78.209063256293589 } },
                               { "1|riTRANYbyArea", { 11125, 10731, 0.54488948293214434 } },
                               { "1|riTRANZbyArea", { 11125, 11125, 3.4377489468360278 } },
                               { "1|riTRANXYZbyArea", { 0, 0, 0 } },
                               { "1|riTRANX", { 11125, 11125, 5122.9112588501112 } },
                               { "1|riTRANY", { 11125, 11125, 82.99697674167254 } },
                               { "1|riTRANZ", { 11125, 11125, 25769.000424726168 } },
                               { "1|riTRANXYZ", { 0, 0, 0 } },
                               { "1|riMULTX", { 11125, 11125, 9538.8547713032003 } },
                               { "1|riMULTY", { 11125, 11125, 9564.5997099965844 } },
                               { "1|riMULTZ", { 11125, 11125, 9739.0221921702141 } },
                               { "1|riMULTXYZ", { 0, 0, 0 } },
                           } );
}

TEST( DISABLED_RigResultCalculatorValues, ModelWithTimeSteps )
{
    auto resultCase = openModelForValues( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    ASSERT_NE( nullptr, resultCase );

    expectComputedResults( resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL ),
                           {
                               { "1|riCELLVOLUME", { 43374, 43374, 163130455031.23117 } },
                               { "6|Binary Formation Allan", { 0, 0, 0 } },
                               { "6|Formation Allan", { 0, 0, 0 } },
                               { "1|riNncCells", { 43374, 43374, 156 } },
                               { "1|TRANXYZ", { 0, 0, 0 } },
                               { "1|FAULTDIST", { 43374, 43374, 331520043.13071644 } },
                               { "10|MINANGLE_TOPBASE", { 43374, 43374, 3494660.4253870896 } },
                               { "10|MAXANGLE_TOPBASE", { 43374, 43374, 4324257.1943849353 } },
                               { "10|MINANGLE_SIDES", { 43374, 43374, 2242540.0548566189 } },
                               { "10|MAXANGLE_SIDES", { 43374, 43374, 5564791.8160901731 } },
                               { "10|MINANGLE_TOPBASE_PROJ", { 43374, 43374, 3492627.5671185264 } },
                               { "10|MAXANGLE_TOPBASE_PROJ", { 43374, 43374, 4326605.5327241747 } },
                               { "10|COLLAPSED_FLAG", { 43374, 43374, 0 } },
                               { "10|FAULTED_FLAG", { 43374, 43374, 3188 } },
                               { "10|NEGATIVE_THICKNESS_FLAG", { 43374, 43374, 0 } },
                               { "10|CONCAVE_PROJ_FLAG", { 43374, 43374, 105 } },
                               { "1|INDEX_I", { 43374, 43374, 2974208 } },
                               { "1|INDEX_J", { 43374, 43374, 1271972 } },
                               { "1|INDEX_K", { 43374, 43374, 219784 } },
                               { "1|MOBPORV", { 43374, 43374, 5289840264.1707764 } },
                               { "1|riTRANXbyArea", { 43374, 43259, 33.939343317861457 } },
                               { "1|riTRANYbyArea", { 43374, 43112, 33.081811162127565 } },
                               { "1|riTRANZbyArea", { 43374, 43374, 17.072755529121128 } },
                               { "1|riTRANXYZbyArea", { 0, 0, 0 } },
                               { "1|riTRANX", { 43374, 43374, 455352.80739710463 } },
                               { "1|riTRANY", { 43374, 43374, 495087.08238819632 } },
                               { "1|riTRANZ", { 43374, 43374, 2717441.5276017007 } },
                               { "1|riTRANXYZ", { 0, 0, 0 } },
                               { "0|SOIL", { 477114, 477114, 66464.457742869854 } },
                               { "0|riPORV*SOIL", { 477114, 477114, 8309803497.0230436 } },
                               { "1|riMULTX", { 43374, 43374, 42246.99853967267 } },
                               { "1|riMULTY", { 43374, 43374, 41457.001568640779 } },
                               { "1|riMULTZ", { 43374, 43374, 37929.996692161279 } },
                               { "1|riMULTXYZ", { 0, 0, 0 } },
                           } );
}
