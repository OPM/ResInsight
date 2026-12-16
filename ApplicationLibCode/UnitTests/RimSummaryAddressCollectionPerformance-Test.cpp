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

#include "RiaPerformanceTestTools.h"

#include "RifEclipseSummaryAddress.h"

#include "RimSummaryAddressBase.h"
#include "RimSummaryAddressCollection.h"

#include <QString>

#include <algorithm>
#include <limits>
#include <memory>
#include <set>
#include <string>

namespace
{
constexpr size_t addressCount = 5000;

//--------------------------------------------------------------------------------------------------
/// Creates 5000 unique addresses with a distribution similar to a large simulation: mostly well vectors, and the
/// rest spread over field, group, region, segment, block and connection vectors. All names are synthetic.
//--------------------------------------------------------------------------------------------------
std::set<RifEclipseSummaryAddress> createAddresses()
{
    std::set<RifEclipseSummaryAddress> addresses;

    auto vectorName = []( const char* prefix, int index ) { return std::string( prefix ) + std::to_string( index ); };
    auto itemName   = []( const char* prefix, int index ) { return std::string( prefix ) + "-" + std::to_string( index ); };

    for ( int v = 0; v < 40; v++ )
        addresses.insert( RifEclipseSummaryAddress::fieldAddress( vectorName( "FVEC", v ) ) );

    for ( int v = 0; v < 10; v++ )
        addresses.insert( RifEclipseSummaryAddress::miscAddress( vectorName( "MVEC", v ) ) );

    for ( int w = 0; w < 25; w++ )
        for ( int v = 0; v < 100; v++ )
            addresses.insert( RifEclipseSummaryAddress::wellAddress( vectorName( "WVEC", v ), itemName( "WELL", w ) ) );

    for ( int g = 0; g < 5; g++ )
        for ( int v = 0; v < 60; v++ )
            addresses.insert( RifEclipseSummaryAddress::groupAddress( vectorName( "GVEC", v ), itemName( "GROUP", g ) ) );

    for ( int r = 1; r <= 20; r++ )
        for ( int v = 0; v < 30; v++ )
            addresses.insert( RifEclipseSummaryAddress::regionAddress( vectorName( "RVEC", v ), r ) );

    for ( int w = 0; w < 5; w++ )
        for ( int s = 1; s <= 10; s++ )
            for ( int v = 0; v < 15; v++ )
                addresses.insert( RifEclipseSummaryAddress::wellSegmentAddress( vectorName( "SVEC", v ), itemName( "WELL", w ), s ) );

    for ( int b = 1; b <= 100; b++ )
        for ( int v = 0; v < 4; v++ )
            addresses.insert( RifEclipseSummaryAddress::blockAddress( vectorName( "BVEC", v ), b, 1, 1 ) );

    for ( int w = 0; w < 4; w++ )
        for ( int c = 1; c <= 10; c++ )
            for ( int v = 0; v < 10; v++ )
                addresses.insert( RifEclipseSummaryAddress::wellConnectionAddress( vectorName( "CVEC", v ), itemName( "WELL", w ), c, 1, 1 ) );

    return addresses;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// Creates and deletes the complete data structure used for the summary data vector tree of a summary case, with 5000
/// summary addresses. Time is reported both as wall clock time and CPU time (all threads), as the creation of the
/// addresses runs in parallel. Memory is the increase of resident memory after creation, and the part that is still
/// held after deletion.
///
/// Run with
///   ResInsight-tests --gtest_also_run_disabled_tests --gtest_filter=*RimSummaryAddressCollectionPerformance*
//--------------------------------------------------------------------------------------------------
TEST( RimSummaryAddressCollectionPerformance, DISABLED_Perf_CreateAndDeleteDataVectorTree )
{
    constexpr int runCount = 3;

    const auto addresses = createAddresses();
    ASSERT_EQ( addressCount, addresses.size() );

    // Initialize static data used when PDM objects are created, to avoid including it in the first measurement
    {
        std::set<RifEclipseSummaryAddress> smallSet = { RifEclipseSummaryAddress::fieldAddress( "FVEC0" ) };

        RimSummaryAddressCollection warmUp;
        warmUp.updateFolderStructure( smallSet, 1 );
        warmUp.deleteChildren();
    }

    double createSeconds    = std::numeric_limits<double>::infinity();
    double createCpuSeconds = std::numeric_limits<double>::infinity();
    double deleteSeconds    = std::numeric_limits<double>::infinity();
    double deleteCpuSeconds = std::numeric_limits<double>::infinity();

    size_t memoryAfterCreate = 0;
    size_t memoryAfterDelete = 0;

    for ( int run = 0; run < runCount; run++ )
    {
        auto collection = std::make_unique<RimSummaryAddressCollection>();

        const size_t memoryBefore = RiaPerformanceTestTools::currentResidentBytes();

        const double cpuBeforeCreate = RiaPerformanceTestTools::processCpuSeconds();
        const auto   startCreate     = RiaPerformanceTestTools::Clock::now();
        collection->updateFolderStructure( addresses, 1 );
        const double wallCreate = RiaPerformanceTestTools::secondsSince( startCreate );
        const double cpuCreate  = RiaPerformanceTestTools::processCpuSeconds() - cpuBeforeCreate;

        if ( run == 0 )
            memoryAfterCreate = RiaPerformanceTestTools::increase( RiaPerformanceTestTools::currentResidentBytes(), memoryBefore );

        EXPECT_EQ( addressCount, collection->descendantsOfType<RimSummaryAddressBase>().size() );

        const double cpuBeforeDelete = RiaPerformanceTestTools::processCpuSeconds();
        const auto   startDelete     = RiaPerformanceTestTools::Clock::now();
        collection->deleteChildren();
        const double wallDelete = RiaPerformanceTestTools::secondsSince( startDelete );
        const double cpuDelete  = RiaPerformanceTestTools::processCpuSeconds() - cpuBeforeDelete;

        if ( run == 0 )
            memoryAfterDelete = RiaPerformanceTestTools::increase( RiaPerformanceTestTools::currentResidentBytes(), memoryBefore );

        EXPECT_TRUE( collection->isEmpty() );

        createSeconds    = std::min( createSeconds, wallCreate );
        createCpuSeconds = std::min( createCpuSeconds, cpuCreate );
        deleteSeconds    = std::min( deleteSeconds, wallDelete );
        deleteCpuSeconds = std::min( deleteCpuSeconds, cpuDelete );
    }

    RiaPerformanceTestTools::recordSeconds( "create", createSeconds );
    RiaPerformanceTestTools::recordSeconds( "create_cpu", createCpuSeconds );
    RiaPerformanceTestTools::recordSeconds( "delete", deleteSeconds );
    RiaPerformanceTestTools::recordSeconds( "delete_cpu", deleteCpuSeconds );
    RiaPerformanceTestTools::recordMebibytes( "memory_after_create", memoryAfterCreate );
    RiaPerformanceTestTools::recordMebibytes( "memory_after_delete", memoryAfterDelete );
}
