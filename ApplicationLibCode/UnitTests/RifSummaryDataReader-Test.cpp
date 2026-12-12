#include "gtest/gtest.h"

#include "RiaPerformanceTestTools.h"
#include "RiaTestDataDirectory.h"

#include "RifOpmCommonSummary.h"
#include "RifReaderEclipseSummary.h"

#include <QFile>
#include <QString>
#include <QTemporaryDir>

#include <algorithm>
#include <limits>

namespace
{
const int    iterationCount = 3;
const size_t maxVectorCount = 500;

//--------------------------------------------------------------------------------------------------
/// The summary case is copied to a temporary folder, to read SMSPEC and UNSMRY without the ESMRY file in the test data folder
//--------------------------------------------------------------------------------------------------
QString copySummaryCase( const QTemporaryDir& tempDir )
{
    const QString sourceFolder = QString( "%1/h5-file/" ).arg( TEST_DATA_DIR );
    const QString baseName     = "NORNE_ATW2013_RFTPLT_V2";

    for ( const QString extension : { ".SMSPEC", ".UNSMRY" } )
    {
        if ( !QFile::copy( sourceFolder + baseName + extension, tempDir.filePath( baseName + extension ) ) ) return {};
    }

    return tempDir.filePath( baseName + ".SMSPEC" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t readVectors( RifSummaryReaderInterface& reader )
{
    reader.createAddressesIfRequired();

    size_t totalValuesRead = 0;
    size_t vectorCount     = 0;
    for ( const auto& address : reader.allResultAddresses() )
    {
        auto [isOk, values] = reader.values( address );
        totalValuesRead += values.size();

        if ( ++vectorCount >= maxVectorCount ) break;
    }

    return totalValuesRead;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RifSummaryDataTest, DISABLED_Perf_OpmCommonAllData )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );
    const QString filename = copySummaryCase( tempDir );
    ASSERT_FALSE( filename.isEmpty() );

    double openSeconds = std::numeric_limits<double>::infinity();
    double readSeconds = std::numeric_limits<double>::infinity();

    for ( int iteration = 0; iteration < iterationCount; iteration++ )
    {
        RifOpmCommonEclipseSummary reader;
        reader.useEnhancedSummaryFiles( false );
        reader.createEnhancedSummaryFiles( false );

        bool isOpen = false;
        openSeconds =
            std::min( openSeconds, RiaPerformanceTestTools::measureSeconds( [&]() { isOpen = reader.open( filename, true, nullptr ); } ) );
        ASSERT_TRUE( isOpen );

        size_t totalValuesRead = 0;
        readSeconds = std::min( readSeconds, RiaPerformanceTestTools::measureSeconds( [&]() { totalValuesRead = readVectors( reader ); } ) );
        ASSERT_GT( totalValuesRead, maxVectorCount );
    }

    RiaPerformanceTestTools::recordSeconds( "open", openSeconds );
    RiaPerformanceTestTools::recordSeconds( "read_vectors", readSeconds );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RifSummaryDataTest, DISABLED_Perf_ResdataAllData )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );
    const QString filename = copySummaryCase( tempDir );
    ASSERT_FALSE( filename.isEmpty() );

    double openSeconds = std::numeric_limits<double>::infinity();
    double readSeconds = std::numeric_limits<double>::infinity();

    for ( int iteration = 0; iteration < iterationCount; iteration++ )
    {
        RifReaderEclipseSummary reader;

        bool isOpen = false;
        openSeconds = std::min( openSeconds, RiaPerformanceTestTools::measureSeconds( [&]() { isOpen = reader.open( filename, nullptr ); } ) );
        ASSERT_TRUE( isOpen );

        size_t totalValuesRead = 0;
        readSeconds = std::min( readSeconds, RiaPerformanceTestTools::measureSeconds( [&]() { totalValuesRead = readVectors( reader ); } ) );
        ASSERT_GT( totalValuesRead, maxVectorCount );
    }

    RiaPerformanceTestTools::recordSeconds( "open", openSeconds );
    RiaPerformanceTestTools::recordSeconds( "read_vectors", readSeconds );
}
