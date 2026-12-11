/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RifEclipseInputFileTools.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "RimEclipseResultCase.h"

#include <QString>
#include <QTemporaryDir>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

namespace
{
size_t envSize( const char* name, size_t defaultValue )
{
    const char* value = std::getenv( name );
    if ( !value ) return defaultValue;
    long long parsed = std::atoll( value );
    return parsed > 0 ? static_cast<size_t>( parsed ) : defaultValue;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// Times import of a large synthetic grid into a RigMainGrid and reports memory use.
///
/// Only uses APIs available on both dev and feature branches, so the same test file can be dropped
/// into either to compare results. Grid size is controlled by environment variables:
///   RESINSIGHT_PERF_GRID_NI, RESINSIGHT_PERF_GRID_NJ, RESINSIGHT_PERF_GRID_NK (default 350 x 350 x 80)
///
/// Disabled by default. Run with --gtest_also_run_disabled_tests --gtest_filter=RigMainGridImportPerformance.*
//--------------------------------------------------------------------------------------------------
TEST( RigMainGridImportPerformance, DISABLED_Perf_SyntheticGridImportTimeAndMemory )
{
    using namespace RiaPerformanceTestTools;

    const size_t ni = envSize( "RESINSIGHT_PERF_GRID_NI", 350 );
    const size_t nj = envSize( "RESINSIGHT_PERF_GRID_NJ", 350 );
    const size_t nk = envSize( "RESINSIGHT_PERF_GRID_NK", 80 );

    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );
    const QString filePath = tempDir.filePath( "synthetic_grid.grdecl" );

    writeSyntheticGrdecl( filePath.toStdString(), ni, nj, nk );

    std::unique_ptr<RimEclipseResultCase> resultCase( new RimEclipseResultCase );
    cvf::ref<RigEclipseCaseData>          caseData = new RigEclipseCaseData( resultCase.get() );

    const size_t memBefore = currentResidentBytes();

    double importSeconds = 0.0;
    double cacheSeconds  = 0.0;
    size_t peakImport    = 0;
    size_t peakCache     = 0;
    size_t memAfterCache = 0;

    {
        PeakMemorySampler sampler;
        QString           errorMessages;
        bool              ok = false;

        importSeconds =
            measureSeconds( [&]() { ok = RifEclipseInputFileTools::openGridFile( filePath, caseData.p(), false, &errorMessages ); } );
        peakImport = sampler.stop();
        ASSERT_TRUE( ok ) << errorMessages.toStdString();
    }

    RigMainGrid* mainGrid = caseData->mainGrid();
    ASSERT_NE( mainGrid, nullptr );

    {
        PeakMemorySampler sampler;
        cacheSeconds  = measureSeconds( [&]() { mainGrid->computeCachedData(); } );
        peakCache     = sampler.stop();
        memAfterCache = currentResidentBytes();
    }

    EXPECT_EQ( ni, mainGrid->cellCountI() );
    EXPECT_EQ( nj, mainGrid->cellCountJ() );
    EXPECT_EQ( nk, mainGrid->cellCountK() );

    std::cout << "[PERF] Grid size : " << ni << " x " << nj << " x " << nk << " = " << ni * nj * nk << " cells" << std::endl;

    // Memory is reported as the increase from before the import, to be independent of what the process has allocated earlier
    recordSeconds( "open_grid_file", importSeconds );
    recordSeconds( "compute_cached_data", cacheSeconds );
    recordMebibytes( "import_peak_memory_increase", increase( peakImport, memBefore ) );
    recordMebibytes( "cache_peak_memory_increase", increase( peakCache, memBefore ) );
    recordMebibytes( "retained_memory_increase", increase( memAfterCache, memBefore ) );
}

//--------------------------------------------------------------------------------------------------
/// Times RigMainGrid::removeDuplicateNodes() on a large synthetic grid and reports memory use.
/// Grid size is controlled by the same environment variables as the import test.
///
/// Disabled by default. Run with --gtest_also_run_disabled_tests --gtest_filter=RigMainGridImportPerformance.*
//--------------------------------------------------------------------------------------------------
TEST( RigMainGridImportPerformance, DISABLED_Perf_SyntheticGridRemoveDuplicateNodes )
{
    using namespace RiaPerformanceTestTools;

    const size_t ni = envSize( "RESINSIGHT_PERF_GRID_NI", 350 );
    const size_t nj = envSize( "RESINSIGHT_PERF_GRID_NJ", 350 );
    const size_t nk = envSize( "RESINSIGHT_PERF_GRID_NK", 80 );

    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );
    const QString filePath = tempDir.filePath( "synthetic_grid.grdecl" );
    writeSyntheticGrdecl( filePath.toStdString(), ni, nj, nk );

    std::unique_ptr<RimEclipseResultCase> resultCase( new RimEclipseResultCase );
    cvf::ref<RigEclipseCaseData>          caseData = new RigEclipseCaseData( resultCase.get() );

    QString errorMessages;
    ASSERT_TRUE( RifEclipseInputFileTools::openGridFile( filePath, caseData.p(), false, &errorMessages ) ) << errorMessages.toStdString();

    RigMainGrid* mainGrid = caseData->mainGrid();
    ASSERT_NE( mainGrid, nullptr );

    const size_t memBefore   = currentResidentBytes();
    const size_t nodesBefore = mainGrid->nodes().size();

    PeakMemorySampler sampler;
    size_t            removed        = 0;
    const double      removalSeconds = measureSeconds( [&]() { removed = mainGrid->removeDuplicateNodes(); } );
    const size_t      peak           = sampler.stop();

    // A regular grid without faults has (ni + 1) x (nj + 1) x (nk + 1) unique nodes
    EXPECT_EQ( ( ni + 1 ) * ( nj + 1 ) * ( nk + 1 ), mainGrid->nodes().size() );

    std::cout << "[PERF] Grid size : " << ni << " x " << nj << " x " << nk << " = " << ni * nj * nk << " cells\n"
              << "[PERF] Nodes     : " << nodesBefore << " -> " << mainGrid->nodes().size() << " (" << removed << " removed)" << std::endl;

    recordSeconds( "remove_duplicate_nodes", removalSeconds );
    recordMebibytes( "peak_memory_increase", increase( peak, memBefore ) );
}
