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

#include "RiaDefines.h"
#include "RiaTestDataDirectory.h"

#include "RifReaderMockModel.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultCalculator.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"
#include "RigMainGrid.h"

#include "RimEclipseInputCase.h"
#include "RimEclipseResultCase.h"

#include <QDir>

#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace
{
using Lines = std::vector<std::string>;

//--------------------------------------------------------------------------------------------------
/// One line per result entry in index order: "category|name|data type|mustBeCalculated". The two
/// values depending on the index order are added at the end: the default result, and the number of
/// time steps of the first entry, which is what is copied to the members of a grid case group.
//--------------------------------------------------------------------------------------------------
Lines describeResults( const RigCaseCellResultsData* results )
{
    Lines lines;

    const auto addresses = results->existingResults();
    for ( const auto& addr : addresses )
    {
        lines.push_back( std::to_string( static_cast<int>( addr.resultCatType() ) ) + "|" + addr.resultName().toStdString() + "|" +
                         std::to_string( static_cast<int>( addr.dataType() ) ) + "|" + ( results->mustBeCalculated( addr ) ? "1" : "0" ) );
    }

    const auto defaultAddr = results->defaultResult();
    lines.push_back( "default=" + std::to_string( static_cast<int>( defaultAddr.resultCatType() ) ) + "|" +
                     defaultAddr.resultName().toStdString() );

    const size_t timeStepsOfFirst = addresses.empty() ? 0 : results->timeStepInfos( addresses.front() ).size();
    lines.push_back( "timeStepsOfFirstEntry=" + std::to_string( timeStepsOfFirst ) );

    return lines;
}

//--------------------------------------------------------------------------------------------------
/// Lines are compared as a set. The index order is logged to make differences easy to inspect.
//--------------------------------------------------------------------------------------------------
void expectSameResults( const RigCaseCellResultsData* results, const Lines& expected )
{
    const Lines                 actual = describeResults( results );
    const std::set<std::string> actualSet( actual.begin(), actual.end() );
    const std::set<std::string> expectedSet( expected.begin(), expected.end() );

    EXPECT_EQ( actualSet.size(), actual.size() ) << "Duplicate result entries";

    if ( actualSet != expectedSet )
    {
        std::cout << "Results in index order:\n";
        for ( const auto& line : actual )
            std::cout << "    \"" << line << "\",\n";
    }

    for ( const auto& line : expectedSet )
        EXPECT_TRUE( actualSet.count( line ) ) << "Missing: " << line;
    for ( const auto& line : actualSet )
        EXPECT_TRUE( expectedSet.count( line ) ) << "Unexpected: " << line;
}

std::unique_ptr<RimEclipseResultCase> openModel( const QString& relativeGridFile )
{
    auto resultCase = std::make_unique<RimEclipseResultCase>();
    resultCase->setCaseInfo( "parity", QDir( TEST_MODEL_DIR ).absoluteFilePath( relativeGridFile ) );
    EXPECT_TRUE( resultCase->openEclipseGridFile() ) << relativeGridFile.toStdString();
    return resultCase;
}

// A case without INIT and restart files
std::unique_ptr<RimEclipseResultCase> createMockModel()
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
    return resultCase;
}

const Lines s_brugge = {
    "0|PRESSURE|1|0",
    "0|SWAT|1|0",
    "1|DEPTH|1|0",
    "1|DX|1|0",
    "1|DY|1|0",
    "1|DZ|1|0",
    "1|EQLNUM|3|0",
    "1|FIPNUM|3|0",
    "1|MINPVV|1|0",
    "1|MULTPV|1|0",
    "1|MULTX|1|0",
    "1|MULTY|1|0",
    "1|MULTZ|1|0",
    "1|NTG|1|0",
    "1|PERMX|1|0",
    "1|PERMY|1|0",
    "1|PERMZ|1|0",
    "1|PORO|1|0",
    "1|PORV|1|0",
    "1|PVTNUM|3|0",
    "1|SATNUM|3|0",
    "1|TOPS|1|0",
    "1|TRANX|1|0",
    "1|TRANY|1|0",
    "1|TRANZ|1|0",
    "1|ACTNUM|3|0",
    "1|BOTTOM|0|0",
    "1|riCELLVOLUME|0|1",
    "0|SOIL|0|1",
    "0|Completion Type|0|0",
    "1|Completion Type|0|0",
    "6|Binary Formation Allan|0|0",
    "6|Formation Allan|0|0",
    "1|TRANXYZ|0|0",
    "1|riTRANX|0|0",
    "1|riTRANY|0|0",
    "1|riTRANZ|0|0",
    "1|riTRANXYZ|0|0",
    "1|riMULTX|0|0",
    "1|riMULTY|0|0",
    "1|riMULTZ|0|0",
    "1|riMULTXYZ|0|0",
    "1|riTRANXbyArea|0|0",
    "1|riTRANYbyArea|0|0",
    "1|riTRANZbyArea|0|0",
    "1|riTRANXYZbyArea|0|0",
    "1|MOBPORV|0|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "0|riPORV*SOIL|0|1",
    "1|FAULTDIST|0|1",
    "1|riNncCells|3|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "default=0|SOIL",
    "timeStepsOfFirstEntry=11",
};
const Lines s_dualPorosityMatrix = {
    "0|FIPGAS|1|0",   "0|FIPOIL|1|0",   "0|FIPWAT|1|0",       "0|GAS_PRES|1|0", "0|PRESMIN|1|0",
    "0|PRESSURE|1|0", "0|RS|1|0",       "0|RV|1|0",           "0|SFIPGAS|1|0",  "0|SFIPOIL|1|0",
    "0|SFIPWAT|1|0",  "0|SGAS|1|0",     "0|SGCR|1|0",         "0|SGINIT|1|0",   "0|SOGCR|1|0",
    "0|SOMAX|1|0",    "0|SOWCR|1|0",    "0|SPDGAS|1|0",       "0|SPDOIL|1|0",   "0|SPDWATER|1|0",
    "0|SWAT|1|0",     "0|SWCR|1|0",     "0|SWINIT|1|0",       "0|WAT_PRES|1|0", "1|BTOBALFV|1|0",
    "1|DEPTH|1|0",    "1|DX|1|0",       "1|DY|1|0",           "1|DZ|1|0",       "1|DZMTRXV|1|0",
    "1|ENDNUM|3|0",   "1|EQLNUM|3|0",   "1|FIPNUM|3|0",       "1|KRG|1|0",      "1|KRGR|1|0",
    "1|KRNUMMF|3|0",  "1|KRO|1|0",      "1|KRORG|1|0",        "1|KRORW|1|0",    "1|KRW|1|0",
    "1|KRWR|1|0",     "1|MINPVV|1|0",   "1|MULTPV|1|0",       "1|MULTX|1|0",    "1|MULTY|1|0",
    "1|MULTZ|1|0",    "1|NTG|1|0",      "1|PCG|1|0",          "1|PCW|1|0",      "1|PERMX|1|0",
    "1|PERMY|1|0",    "1|PERMZ|1|0",    "1|PORO|1|0",         "1|PORV|1|0",     "1|PVTNUM|3|0",
    "1|ROCKNUM|3|0",  "1|SATNUM|3|0",   "1|SGCR|1|0",         "1|SGL|1|0",      "1|SGLPC|1|0",
    "1|SGU|1|0",      "1|SIGMAGDV|1|0", "1|SIGMAV|1|0",       "1|SOGCR|1|0",    "1|SOWCR|1|0",
    "1|SWATINIT|1|0", "1|SWCR|1|0",     "1|SWL|1|0",          "1|SWLPC|1|0",    "1|SWU|1|0",
    "1|TOPS|1|0",     "1|TRANNNC|1|0",  "1|TRANX|1|0",        "1|TRANY|1|0",    "1|TRANZ|1|0",
    "1|ACTNUM|3|0",   "1|BOTTOM|0|0",   "1|riCELLVOLUME|0|1", "default=0|SGAS", "timeStepsOfFirstEntry=8",
};
const Lines s_dualPorosityFracture = {
    "0|FIPGAS|1|0",
    "0|FIPOIL|1|0",
    "0|FIPWAT|1|0",
    "0|GAS_PRES|1|0",
    "0|PRESMIN|1|0",
    "0|PRESSURE|1|0",
    "0|RS|1|0",
    "0|RV|1|0",
    "0|SFIPGAS|1|0",
    "0|SFIPOIL|1|0",
    "0|SFIPWAT|1|0",
    "0|SGAS|1|0",
    "0|SGCR|1|0",
    "0|SGINIT|1|0",
    "0|SOGCR|1|0",
    "0|SOMAX|1|0",
    "0|SOWCR|1|0",
    "0|SPDGAS|1|0",
    "0|SPDOIL|1|0",
    "0|SPDWATER|1|0",
    "0|SWAT|1|0",
    "0|SWCR|1|0",
    "0|SWINIT|1|0",
    "0|WAT_PRES|1|0",
    "1|BTOBALFV|1|0",
    "1|DEPTH|1|0",
    "1|DX|1|0",
    "1|DY|1|0",
    "1|DZ|1|0",
    "1|DZMTRXV|1|0",
    "1|ENDNUM|3|0",
    "1|EQLNUM|3|0",
    "1|FIPNUM|3|0",
    "1|KRG|1|0",
    "1|KRGR|1|0",
    "1|KRNUMMF|3|0",
    "1|KRO|1|0",
    "1|KRORG|1|0",
    "1|KRORW|1|0",
    "1|KRW|1|0",
    "1|KRWR|1|0",
    "1|MINPVV|1|0",
    "1|MULTPV|1|0",
    "1|MULTX|1|0",
    "1|MULTY|1|0",
    "1|MULTZ|1|0",
    "1|NTG|1|0",
    "1|PCG|1|0",
    "1|PCW|1|0",
    "1|PERMX|1|0",
    "1|PERMY|1|0",
    "1|PERMZ|1|0",
    "1|PORO|1|0",
    "1|PORV|1|0",
    "1|PVTNUM|3|0",
    "1|ROCKNUM|3|0",
    "1|SATNUM|3|0",
    "1|SGCR|1|0",
    "1|SGL|1|0",
    "1|SGLPC|1|0",
    "1|SGU|1|0",
    "1|SIGMAGDV|1|0",
    "1|SIGMAV|1|0",
    "1|SOGCR|1|0",
    "1|SOWCR|1|0",
    "1|SWATINIT|1|0",
    "1|SWCR|1|0",
    "1|SWL|1|0",
    "1|SWLPC|1|0",
    "1|SWU|1|0",
    "1|TOPS|1|0",
    "1|TRANNNC|1|0",
    "1|TRANX|1|0",
    "1|TRANY|1|0",
    "1|TRANZ|1|0",
    "1|ACTNUM|3|0",
    "1|BOTTOM|0|0",
    "default=0|SGAS",
    "timeStepsOfFirstEntry=8",
};
const Lines s_mock = {
    "0|Completion Type|0|0",
    "1|Completion Type|0|0",
    "6|Binary Formation Allan|0|0",
    "6|Formation Allan|0|0",
    "1|riCELLVOLUME|0|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "1|FAULTDIST|0|1",
    "1|riNncCells|3|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "default=1|riCELLVOLUME",
    "timeStepsOfFirstEntry=0",
};
const Lines s_input = {
    "4|ACTNUM|3|0",
    "4|PORO|1|0",
    "4|EQLNUM|3|0",
    "4|FIPNUM|3|0",
    "0|Completion Type|0|0",
    "1|Completion Type|0|0",
    "6|Binary Formation Allan|0|0",
    "6|Formation Allan|0|0",
    "1|riCELLVOLUME|0|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "1|FAULTDIST|0|1",
    "1|riNncCells|3|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "default=4|ACTNUM",
    "timeStepsOfFirstEntry=0",
};
const Lines s_gridCaseGroupMember = {
    "0|PRESSURE|1|0",
    "0|SWAT|1|0",
    "1|DEPTH|1|0",
    "1|DX|1|0",
    "1|DY|1|0",
    "1|DZ|1|0",
    "1|EQLNUM|3|0",
    "1|FIPNUM|3|0",
    "1|MINPVV|1|0",
    "1|MULTPV|1|0",
    "1|MULTX|1|0",
    "1|MULTY|1|0",
    "1|MULTZ|1|0",
    "1|NTG|1|0",
    "1|PERMX|1|0",
    "1|PERMY|1|0",
    "1|PERMZ|1|0",
    "1|PORO|1|0",
    "1|PORV|1|0",
    "1|PVTNUM|3|0",
    "1|SATNUM|3|0",
    "1|TOPS|1|0",
    "1|TRANX|1|0",
    "1|TRANY|1|0",
    "1|TRANZ|1|0",
    "1|ACTNUM|3|0",
    "1|BOTTOM|0|0",
    "1|riCELLVOLUME|0|1",
    "0|SOIL|0|1",
    "0|Completion Type|0|0",
    "1|Completion Type|0|0",
    "6|Binary Formation Allan|0|0",
    "6|Formation Allan|0|0",
    "1|TRANXYZ|0|0",
    "1|riTRANX|0|0",
    "1|riTRANY|0|0",
    "1|riTRANZ|0|0",
    "1|riTRANXYZ|0|0",
    "1|riMULTX|0|0",
    "1|riMULTY|0|0",
    "1|riMULTZ|0|0",
    "1|riMULTXYZ|0|0",
    "1|riTRANXbyArea|0|0",
    "1|riTRANYbyArea|0|0",
    "1|riTRANZbyArea|0|0",
    "1|riTRANXYZbyArea|0|0",
    "1|MOBPORV|0|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "0|riPORV*SOIL|0|1",
    "1|FAULTDIST|0|1",
    "1|riNncCells|3|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "default=0|SOIL",
    "timeStepsOfFirstEntry=11",
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// The tests document which derived results get a placeholder entry, which of them are flagged as
/// computed by ResInsight, and the values depending on the index order of the entries. They make it
/// possible to check a refactoring of createPlaceholderResultEntries() for parity.
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, Brugge )
{
    auto resultCase = openModel( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    results->createPlaceholderResultEntries();
    const Lines before = describeResults( results );

    // Must be idempotent
    results->createPlaceholderResultEntries();
    EXPECT_EQ( before, describeResults( results ) );

    expectSameResults( results, s_brugge );
}

TEST( RigCaseCellResultsDataParity, DualPorosity )
{
    auto resultCase = openModel( "dualporo-testcase/DUALPORO-WELL-COMPLETION-DEFAULT.EGRID" );

    expectSameResults( resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL ), s_dualPorosityMatrix );
    expectSameResults( resultCase->results( RiaDefines::PorosityModelType::FRACTURE_MODEL ), s_dualPorosityFracture );
}

TEST( RigCaseCellResultsDataParity, NoInitOrRestart )
{
    auto resultCase = createMockModel();
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    results->createPlaceholderResultEntries();

    expectSameResults( results, s_mock );
}

TEST( RigCaseCellResultsDataParity, InputCase )
{
    auto inputCase = std::make_unique<RimEclipseInputCase>();
    ASSERT_TRUE( inputCase->openDataFileSet( { QDir( TEST_MODEL_DIR ).absoluteFilePath( "reek/reek_box_grid_w_props.grdecl" ) } ) );

    expectSameResults( inputCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL ), s_input );
}

//--------------------------------------------------------------------------------------------------
/// Members of a grid case group get the result entries, including the mustBeCalculated flag, from the main case
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, GridCaseGroupMember )
{
    auto mainCase = openModel( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    auto member   = createMockModel();

    RigCaseCellResultsData::copyResultsMetaDataFromMainCase( mainCase->eclipseCaseData(),
                                                             RiaDefines::PorosityModelType::MATRIX_MODEL,
                                                             { member.get() } );

    expectSameResults( member->results( RiaDefines::PorosityModelType::MATRIX_MODEL ), s_gridCaseGroupMember );
}

//--------------------------------------------------------------------------------------------------
/// A calculator registered in the registry gets a placeholder entry and is computed on load, without
/// changes in RigCaseCellResultsData
//--------------------------------------------------------------------------------------------------
namespace
{
const RigEclipseResultAddress s_testAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TEST_REGISTERED" );

class TestRegisteredCalculator : public RigEclipseResultCalculator
{
public:
    using RigEclipseResultCalculator::RigEclipseResultCalculator;

    bool isMatching( const RigEclipseResultAddress& addr ) const override { return addr == s_testAddress; }

    void calculate( const RigEclipseResultAddress& addr, size_t ) override
    {
        m_resultsData->addStaticScalarResult( addr.resultCatType(), addr.resultName(), false, 1 );
        m_resultsData->modifiableCellScalarResult( addr, 0 )->assign( 3, 42.0 );
    }

    std::vector<RigEclipseResultAddress> providedResults() const override { return { s_testAddress }; }
};
} // namespace

TEST( RigCaseCellResultsDataParity, TestRegisteredCalculatorIsComputed )
{
    RigEclipseResultCalculatorRegistration registration( "TestRegisteredCalculator",
                                                         []( RigCaseCellResultsData& data )
                                                         { return std::make_unique<TestRegisteredCalculator>( data ); } );

    auto resultCase = createMockModel();
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    ASSERT_TRUE( results->mustBeCalculated( s_testAddress ) );

    results->ensureKnownResultLoaded( s_testAddress );
    ASSERT_EQ( 3u, results->cellScalarResults( s_testAddress, 0 ).size() );
    EXPECT_EQ( 42.0, results->cellScalarResults( s_testAddress, 0 )[0] );
}