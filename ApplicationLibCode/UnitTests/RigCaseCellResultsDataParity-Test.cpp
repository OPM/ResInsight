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
#include "RiaResultNames.h"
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

#include <algorithm>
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
/// Lines are compared in index order, as resultNames() returns the results in this order. The actual
/// order is logged to make differences easy to inspect.
//--------------------------------------------------------------------------------------------------
void expectSameResults( const RigCaseCellResultsData* results, const Lines& expected )
{
    const Lines                 actual = describeResults( results );
    const std::set<std::string> actualSet( actual.begin(), actual.end() );
    const std::set<std::string> expectedSet( expected.begin(), expected.end() );

    EXPECT_EQ( actualSet.size(), actual.size() ) << "Duplicate result entries";

    if ( actual == expected ) return;

    std::cout << "Results in index order:\n";
    for ( const auto& line : actual )
        std::cout << "    \"" << line << "\",\n";

    for ( const auto& line : expectedSet )
        EXPECT_TRUE( actualSet.count( line ) ) << "Missing: " << line;
    for ( const auto& line : actualSet )
        EXPECT_TRUE( expectedSet.count( line ) ) << "Unexpected: " << line;

    EXPECT_EQ( actualSet, expectedSet );
    if ( actualSet == expectedSet ) ADD_FAILURE() << "The index order of the result entries has changed";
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
    "6|Binary Formation Allan|0|1",
    "6|Formation Allan|0|1",
    "1|riNncCells|3|1",
    "1|TRANXYZ|0|1",
    "0|Completion Type|0|1",
    "1|FAULTDIST|0|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|MAX_PILLAR_DEVIATION|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "10|ISOLATED_FLAG|3|1",
    "10|GAP_BELOW_FLAG|3|1",
    "10|INACTIVE_NNC_FLAG|3|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "1|MOBPORV|0|1",
    "1|riTRANXbyArea|0|1",
    "1|riTRANYbyArea|0|1",
    "1|riTRANZbyArea|0|1",
    "1|riTRANXYZbyArea|0|1",
    "1|riTRANX|0|1",
    "1|riTRANY|0|1",
    "1|riTRANZ|0|1",
    "1|riTRANXYZ|0|1",
    "0|SOIL|0|1",
    "1|Completion Type|0|1",
    "0|riPORV*SOIL|0|1",
    "1|riMULTX|0|1",
    "1|riMULTY|0|1",
    "1|riMULTZ|0|1",
    "1|riMULTXYZ|0|1",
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
    "6|Binary Formation Allan|0|1",
    "6|Formation Allan|0|1",
    "1|riCELLVOLUME|0|1",
    "1|riNncCells|3|1",
    "0|Completion Type|0|1",
    "1|FAULTDIST|0|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|MAX_PILLAR_DEVIATION|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "10|ISOLATED_FLAG|3|1",
    "10|GAP_BELOW_FLAG|3|1",
    "10|INACTIVE_NNC_FLAG|3|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "1|Completion Type|0|1",
    "default=1|riCELLVOLUME",
    "timeStepsOfFirstEntry=0",
};
const Lines s_input = {
    "4|ACTNUM|3|0",
    "4|PORO|1|0",
    "4|EQLNUM|3|0",
    "4|FIPNUM|3|0",
    "6|Binary Formation Allan|0|1",
    "6|Formation Allan|0|1",
    "1|riCELLVOLUME|0|1",
    "1|riNncCells|3|1",
    "0|Completion Type|0|1",
    "1|FAULTDIST|0|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|MAX_PILLAR_DEVIATION|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "10|ISOLATED_FLAG|3|1",
    "10|GAP_BELOW_FLAG|3|1",
    "10|INACTIVE_NNC_FLAG|3|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "1|Completion Type|0|1",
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
    "6|Binary Formation Allan|0|1",
    "6|Formation Allan|0|1",
    "1|riNncCells|3|1",
    "1|TRANXYZ|0|1",
    "0|Completion Type|0|1",
    "1|FAULTDIST|0|1",
    "10|MINANGLE_TOPBASE|2|1",
    "10|MAXANGLE_TOPBASE|2|1",
    "10|MINANGLE_SIDES|2|1",
    "10|MAXANGLE_SIDES|2|1",
    "10|MINANGLE_TOPBASE_PROJ|2|1",
    "10|MAXANGLE_TOPBASE_PROJ|2|1",
    "10|MAX_PILLAR_DEVIATION|2|1",
    "10|COLLAPSED_FLAG|3|1",
    "10|FAULTED_FLAG|3|1",
    "10|NEGATIVE_THICKNESS_FLAG|3|1",
    "10|CONCAVE_PROJ_FLAG|3|1",
    "10|ISOLATED_FLAG|3|1",
    "10|GAP_BELOW_FLAG|3|1",
    "10|INACTIVE_NNC_FLAG|3|1",
    "1|INDEX_I|3|1",
    "1|INDEX_J|3|1",
    "1|INDEX_K|3|1",
    "1|MOBPORV|0|1",
    "1|riTRANXbyArea|0|1",
    "1|riTRANYbyArea|0|1",
    "1|riTRANZbyArea|0|1",
    "1|riTRANXYZbyArea|0|1",
    "1|riTRANX|0|1",
    "1|riTRANY|0|1",
    "1|riTRANZ|0|1",
    "1|riTRANXYZ|0|1",
    "0|SOIL|0|1",
    "1|Completion Type|0|1",
    "0|riPORV*SOIL|0|1",
    "1|riMULTX|0|1",
    "1|riMULTY|0|1",
    "1|riMULTZ|0|1",
    "1|riMULTXYZ|0|1",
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
    TestRegisteredCalculator() = default;

    bool isMatching( const RigCaseCellResultsData&, const RigEclipseResultAddress& addr ) const override { return addr == s_testAddress; }

    void calculate( RigCaseCellResultsData& data, const RigEclipseResultAddress& addr, size_t ) const override
    {
        data.addStaticScalarResult( addr.resultCatType(), addr.resultName(), false, 1 );
        data.modifiableCellScalarResult( addr, 0 )->assign( 3, 42.0 );
    }

    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& ) const override { return { s_testAddress }; }
};
} // namespace

TEST( RigCaseCellResultsDataParity, TestRegisteredCalculatorIsComputed )
{
    RigEclipseResultCalculatorRegistration registration( "TestRegisteredCalculator", std::make_unique<TestRegisteredCalculator>() );

    auto resultCase = createMockModel();
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    ASSERT_TRUE( results->mustBeCalculated( s_testAddress ) );

    results->ensureKnownResultLoaded( s_testAddress );
    ASSERT_EQ( 3u, results->cellScalarResults( s_testAddress, 0 ).size() );
    EXPECT_EQ( 42.0, results->cellScalarResults( s_testAddress, 0 )[0] );
}

//--------------------------------------------------------------------------------------------------
/// An existing entry without values is not a usable input, so the calculation is skipped
//--------------------------------------------------------------------------------------------------
namespace
{
const RigEclipseResultAddress s_emptyInputAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TEST_EMPTY_INPUT" );
const RigEclipseResultAddress s_dependentAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TEST_DEPENDENT" );
bool                          s_dependentCalculated = false;

class TestDependentCalculator : public RigEclipseResultCalculator
{
public:
    bool isMatching( const RigCaseCellResultsData&, const RigEclipseResultAddress& addr ) const override
    {
        return addr == s_dependentAddress;
    }

    void calculate( RigCaseCellResultsData&, const RigEclipseResultAddress&, size_t ) const override { s_dependentCalculated = true; }

    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& ) const override { return { s_dependentAddress }; }

    std::vector<Dependency> dependencies( const RigCaseCellResultsData&, const RigEclipseResultAddress& ) const override
    {
        return { { s_emptyInputAddress, true } };
    }
};
} // namespace

TEST( RigCaseCellResultsDataParity, CalculationIsSkippedWhenRequiredInputHasNoValues )
{
    RigEclipseResultCalculatorRegistration registration( "TestDependentCalculator", std::make_unique<TestDependentCalculator>() );

    auto resultCase = createMockModel();
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createResultEntry( s_emptyInputAddress, false );
    results->createPlaceholderResultEntries();

    s_dependentCalculated = false;
    results->ensureKnownResultLoaded( s_dependentAddress );

    EXPECT_FALSE( s_dependentCalculated );
}

//--------------------------------------------------------------------------------------------------
/// The oil volume result is behind a feature flag, so a test calculator is used as the result computed
/// from the cell volumes
//--------------------------------------------------------------------------------------------------
namespace
{
const RigEclipseResultAddress s_volumeDependentAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TEST_VOLUME_DEPENDENT" );

class TestVolumeDependentCalculator : public RigEclipseResultCalculator
{
public:
    bool isMatching( const RigCaseCellResultsData&, const RigEclipseResultAddress& addr ) const override
    {
        return addr == s_volumeDependentAddress;
    }

    void calculate( RigCaseCellResultsData& data, const RigEclipseResultAddress& addr, size_t ) const override
    {
        data.modifiableCellScalarResult( addr, 0 )->assign( 3, 1.0 );
    }

    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& ) const override
    {
        return { s_volumeDependentAddress };
    }

    std::vector<Dependency> dependencies( const RigCaseCellResultsData&, const RigEclipseResultAddress& ) const override
    {
        return { { RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() ), true } };
    }
};
} // namespace

TEST( RigCaseCellResultsDataParity, RecomputingCellVolumesClearsDependentResults )
{
    RigEclipseResultCalculatorRegistration registration( "TestVolumeDependentCalculator", std::make_unique<TestVolumeDependentCalculator>() );

    const RigEclipseResultAddress cellVolumeAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() );

    auto resultCase = createMockModel();
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    results->ensureKnownResultLoaded( s_volumeDependentAddress );
    ASSERT_TRUE( results->isResultLoaded( cellVolumeAddress ) );
    ASSERT_TRUE( results->isResultLoaded( s_volumeDependentAddress ) );

    // Simulate a change of the grid geometry by modifying the computed values
    results->modifiableCellScalarResult( cellVolumeAddress, 0 )->at( 0 ) = -1.0;

    results->computeCellVolumes();

    EXPECT_GT( results->cellScalarResults( cellVolumeAddress, 0 )[0], 0.0 );
    EXPECT_FALSE( results->isResultLoaded( s_volumeDependentAddress ) );

    results->ensureKnownResultLoaded( s_volumeDependentAddress );
    EXPECT_TRUE( results->isResultLoaded( s_volumeDependentAddress ) );
}

TEST( RigCaseCellResultsDataParity, RecomputingPorvSoilClearsPorvSoilSgas )
{
    const RigEclipseResultAddress porvSoilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoil() );
    const RigEclipseResultAddress porvSoilSgasAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoilSgas() );

    auto resultCase = openModel( "dualporo-testcase/DUALPORO-WELL-COMPLETION-DEFAULT.EGRID" );
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    ASSERT_TRUE( results->hasResultEntry( porvSoilSgasAddress ) );

    results->ensureKnownResultLoaded( porvSoilSgasAddress );
    ASSERT_TRUE( results->isResultLoaded( porvSoilAddress ) );
    ASSERT_TRUE( results->isResultLoaded( porvSoilSgasAddress ) );

    results->clearScalarResult( porvSoilAddress );
    results->ensureKnownResultLoaded( porvSoilAddress );

    EXPECT_TRUE( results->isResultLoaded( porvSoilAddress ) );
    EXPECT_FALSE( results->isResultLoaded( porvSoilSgasAddress ) );

    results->ensureKnownResultLoaded( porvSoilSgasAddress );
    EXPECT_TRUE( results->isResultLoaded( porvSoilSgasAddress ) );
}

//--------------------------------------------------------------------------------------------------
/// Data for one time step can be released to reduce memory usage. A result computed for all time steps
/// can not be reloaded from file, and is recomputed.
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, AllTimeStepsResultIsRecomputedAfterTimeStepIsReleased )
{
    const RigEclipseResultAddress porvSoilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoil() );
    const size_t                  releasedTimeStep = 1;

    auto resultCase = openModel( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    results->ensureKnownResultLoaded( porvSoilAddress );
    const std::vector<double> expectedValues = results->cellScalarResults( porvSoilAddress, releasedTimeStep );
    ASSERT_FALSE( expectedValues.empty() );

    results->freeAllocatedResultsData( {}, releasedTimeStep );
    ASSERT_TRUE( results->cellScalarResults( porvSoilAddress, releasedTimeStep ).empty() );

    results->ensureKnownResultLoaded( porvSoilAddress );

    for ( const auto& values : results->cellScalarResults( porvSoilAddress ) )
        EXPECT_FALSE( values.empty() );
    EXPECT_EQ( expectedValues, results->cellScalarResults( porvSoilAddress, releasedTimeStep ) );
}

//--------------------------------------------------------------------------------------------------
/// A member of a grid case group gets the entry and the mustBeCalculated flag from the main case, and
/// computes a static result when it is requested for a single time step
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, GridCaseGroupMemberComputesStaticResult )
{
    const RigEclipseResultAddress mobilePoreVolumeAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::mobilePoreVolumeName() );

    auto mainCase = openModel( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    mainCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL )->createPlaceholderResultEntries();

    auto member = std::make_unique<RimEclipseResultCase>();
    member->setCaseInfo( "member", QDir( TEST_MODEL_DIR ).absoluteFilePath( "Case_with_10_timesteps/Real10/BRUGGE_0010.EGRID" ) );
    ASSERT_TRUE( member->openAndReadActiveCellData( mainCase->eclipseCaseData() ) );

    RigCaseCellResultsData::copyResultsMetaDataFromMainCase( mainCase->eclipseCaseData(),
                                                             RiaDefines::PorosityModelType::MATRIX_MODEL,
                                                             { member.get() } );

    auto memberResults = member->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_TRUE( memberResults->mustBeCalculated( mobilePoreVolumeAddress ) );

    const size_t resultIndex = memberResults->findOrLoadKnownScalarResultForTimeStep( mobilePoreVolumeAddress, 0 );
    ASSERT_NE( cvf::UNDEFINED_SIZE_T, resultIndex );

    const auto& values = memberResults->cellScalarResults( mobilePoreVolumeAddress, 0 );
    ASSERT_FALSE( values.empty() );
    EXPECT_GT( *std::max_element( values.begin(), values.end() ), 0.0 );
}

//--------------------------------------------------------------------------------------------------
/// A result computed one time step at a time loads its inputs for the requested time step only, to
/// limit the memory usage when processing one time step at a time
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, SingleTimeStepResultLoadsInputsForOneTimeStep )
{
    const RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() );
    const RigEclipseResultAddress swatAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() );
    const size_t                  requestedTimeStep = 2;

    auto resultCase = openModel( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();
    results->freeAllocatedResultsData( {}, std::nullopt );

    ASSERT_TRUE( results->mustBeCalculated( soilAddress ) );
    ASSERT_FALSE( results->mustBeCalculated( swatAddress ) );

    ASSERT_NE( cvf::UNDEFINED_SIZE_T, results->findOrLoadKnownScalarResultForTimeStep( soilAddress, requestedTimeStep ) );

    for ( const auto& address : { soilAddress, swatAddress } )
    {
        const auto& valuesAllTimeSteps = results->cellScalarResults( address );
        ASSERT_GT( valuesAllTimeSteps.size(), requestedTimeStep );

        for ( size_t timeStep = 0; timeStep < valuesAllTimeSteps.size(); timeStep++ )
        {
            EXPECT_EQ( timeStep != requestedTimeStep, valuesAllTimeSteps[timeStep].empty() )
                << address.resultName().toStdString() << " time step " << timeStep;
        }
    }

    // The model has no gas phase, SOIL = 1 - SWAT
    const auto& soilValues = results->cellScalarResults( soilAddress, requestedTimeStep );
    const auto& swatValues = results->cellScalarResults( swatAddress, requestedTimeStep );
    ASSERT_EQ( swatValues.size(), soilValues.size() );
    for ( size_t i = 0; i < soilValues.size(); i += 1000 )
    {
        EXPECT_DOUBLE_EQ( 1.0 - swatValues[i], soilValues[i] );
    }

    // A case in an ensemble can have fewer time steps than the case defining the time step axis
    const size_t timeStepCount = results->maxTimeStepCount();
    EXPECT_EQ( cvf::UNDEFINED_SIZE_T, results->findOrLoadKnownScalarResultForTimeStep( soilAddress, timeStepCount ) );
}

//--------------------------------------------------------------------------------------------------
/// The time steps without values are computed when all time steps are requested, and the time steps
/// with values are kept
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, SingleTimeStepResultIsRecomputedAfterTimeStepIsReleased )
{
    const RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() );
    const size_t                  releasedTimeStep = 1;

    auto resultCase = openModel( "Case_with_10_timesteps/Real0/BRUGGE_0000.EGRID" );
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    ASSERT_TRUE( results->ensureKnownResultLoaded( soilAddress ) );
    const std::vector<std::vector<double>> expectedValues = results->cellScalarResults( soilAddress );
    ASSERT_EQ( results->maxTimeStepCount(), expectedValues.size() );
    for ( const auto& values : expectedValues )
        ASSERT_FALSE( values.empty() );

    results->freeAllocatedResultsData( {}, releasedTimeStep );
    ASSERT_TRUE( results->cellScalarResults( soilAddress, releasedTimeStep ).empty() );

    // Mark a time step with values, to see that it is not recomputed
    results->modifiableCellScalarResult( soilAddress, 0 )->at( 0 ) = -1.0;

    ASSERT_TRUE( results->ensureKnownResultLoaded( soilAddress ) );

    EXPECT_EQ( expectedValues[releasedTimeStep], results->cellScalarResults( soilAddress, releasedTimeStep ) );
    EXPECT_EQ( -1.0, results->cellScalarResults( soilAddress, 0 )[0] );
}

//--------------------------------------------------------------------------------------------------
/// The completion type entries are flagged as computed by ResInsight. The completion type for each
/// time step has no values when the case has no time steps, see issue #14127 for the static variant.
//--------------------------------------------------------------------------------------------------
TEST( RigCaseCellResultsDataParity, CompletionTypeForEachTimeStepHasNoValuesWithoutTimeSteps )
{
    const RigEclipseResultAddress staticAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::completionTypeResultName() );
    const RigEclipseResultAddress dynamicAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::completionTypeResultName() );

    auto resultCase = createMockModel();
    auto results    = resultCase->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    results->createPlaceholderResultEntries();

    ASSERT_TRUE( results->mustBeCalculated( staticAddress ) );
    ASSERT_TRUE( results->mustBeCalculated( dynamicAddress ) );

    ASSERT_EQ( 0u, results->maxTimeStepCount() );
    results->ensureKnownResultLoaded( dynamicAddress );
    EXPECT_TRUE( results->cellScalarResults( dynamicAddress ).empty() );
    EXPECT_EQ( cvf::UNDEFINED_SIZE_T, results->findOrLoadKnownScalarResultForTimeStep( dynamicAddress, 0 ) );
}