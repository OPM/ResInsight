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

#include "RiaFileSearchTools.h"
#include "RiaPerformanceTestTools.h"

#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <cstdlib>

namespace
{
size_t envSize( const char* name, size_t defaultValue )
{
    const char* value = std::getenv( name );
    if ( !value ) return defaultValue;
    long long parsed = std::atoll( value );
    return parsed > 0 ? static_cast<size_t>( parsed ) : defaultValue;
}

//--------------------------------------------------------------------------------------------------
/// Folder structure of an ensemble. The search is the same for all ensemble grouping modes, but the folder structures
/// differ in depth and in where the wildcards are.
//--------------------------------------------------------------------------------------------------
struct EnsembleLayout
{
    // Folder of a realization relative to the root, with %1 replaced by the realization number
    QString realizationFolder;
    // Folder with the result files, relative to the realization folder. Empty if the files are in the realization folder
    QString resultSubFolder;
    // Other folders in each realization
    QStringList otherSubFolders;
    // Folder filter matching the folders with result files
    QString resultFolderFilter;
    // Number of folders matching the filter for each realization. The search also returns the folders below a folder matching the filter
    int resultFoldersPerRealization;
    // Number of folders created for each realization, including the folders above the realization
    int foldersPerRealization;
    // Number of folders created once, shared by all realizations
    int sharedFolders;
};

// FMU: realization-N/iter-0/eclipse/model/CASE-N.SMSPEC
EnsembleLayout fmuLayout()
{
    return { "realization-%1/iter-0", "eclipse/model", { "logs", "share/results", "fmuconfig/input" }, "realization-*/iter-0/eclipse/model", 1, 9, 0 };
}

// Everest: batch_0/geo_realization_N/simulation_0/CASE-N.SMSPEC
EnsembleLayout everestLayout()
{
    return { "batch_0/geo_realization_%1/simulation_0", "", { "logs" }, "batch_*/geo_realization_*/simulation_*", 2, 3, 1 };
}

// OPM Flow: run-N/CASE-N.SMSPEC
EnsembleLayout opmFlowLayout()
{
    return { "run-%1", "", { "logs" }, "run-*", 2, 2, 0 };
}

//--------------------------------------------------------------------------------------------------
/// Creates the folders of an ensemble, and the files CASE-N.{EGRID,SMSPEC,UNSMRY} in the result folders
//--------------------------------------------------------------------------------------------------
bool createSyntheticEnsemble( const QString& rootFolder, const EnsembleLayout& layout, size_t realizationCount )
{
    QDir rootDir( rootFolder );
    for ( size_t i = 0; i < realizationCount; i++ )
    {
        const QString realization = layout.realizationFolder.arg( i );

        QString resultFolder = realization;
        if ( !layout.resultSubFolder.isEmpty() ) resultFolder += "/" + layout.resultSubFolder;

        if ( !rootDir.mkpath( resultFolder ) ) return false;
        for ( const QString& subFolder : layout.otherSubFolders )
        {
            if ( !rootDir.mkpath( realization + "/" + subFolder ) ) return false;
        }

        for ( const QString& extension : { "EGRID", "SMSPEC", "UNSMRY" } )
        {
            QFile file( rootDir.absoluteFilePath( QString( "%1/CASE-%2.%3" ).arg( resultFolder ).arg( i ).arg( extension ) ) );
            if ( !file.open( QIODevice::WriteOnly ) ) return false;
        }
    }
    return true;
}

//--------------------------------------------------------------------------------------------------
/// Times the folder and file search used when importing an ensemble. The number of realizations is controlled by the
/// environment variable RESINSIGHT_PERF_FILE_SEARCH_REALIZATIONS (default 2000).
///
/// To measure an existing ensemble, for example on a network drive, set RESINSIGHT_PERF_FILE_SEARCH_DIR to the root
/// folder of the ensemble. The counts of the found folders and files are not checked in that case.
//--------------------------------------------------------------------------------------------------
void runEnsembleSearchPerformanceTest( const EnsembleLayout& layout, bool allowExternalRoot )
{
    using namespace RiaPerformanceTestTools;

    const size_t  realizationCount = envSize( "RESINSIGHT_PERF_FILE_SEARCH_REALIZATIONS", 2000 );
    const QString externalRoot     = allowExternalRoot ? qEnvironmentVariable( "RESINSIGHT_PERF_FILE_SEARCH_DIR" ) : QString();

    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    const bool    useExternalRoot = !externalRoot.isEmpty();
    const QString rootFolder      = useExternalRoot ? externalRoot : tempDir.path();
    if ( !useExternalRoot ) ASSERT_TRUE( createSyntheticEnsemble( rootFolder, layout, realizationCount ) );

    const QStringList fileFilters = { "*.EGRID", "*.SMSPEC", "*.ESMRY" };
    const int         runCount    = 3;

    // Search all folders
    QStringList  allFolders;
    const double allFoldersSeconds = bestOfSeconds( runCount,
                                                    [&]()
                                                    {
                                                        allFolders.clear();
                                                        RiaFileSearchTools::findMatchingFoldersRecursively( rootFolder, "*", allFolders );
                                                    } );

    // Search folders with the filter of the layout, where the last parts are fixed folder names or wildcards
    QStringList  resultFolders;
    const double resultFoldersSeconds =
        bestOfSeconds( runCount,
                       [&]()
                       {
                           resultFolders.clear();
                           RiaFileSearchTools::findMatchingFoldersRecursively( rootFolder, layout.resultFolderFilter, resultFolders );
                       } );

    // List files in the folders found
    QStringList  files;
    const double filesSeconds =
        bestOfSeconds( runCount, [&]() { files = RiaFileSearchTools::findFilesInFolders( resultFolders, fileFilters ); } );

    // Search with a callback, as in the recursive file search dialog
    QStringList  callbackFiles;
    const double callbackSeconds =
        bestOfSeconds( runCount,
                       [&]()
                       {
                           auto callback = []( const QString& ) { return true; };

                           QStringList folders;
                           RiaFileSearchTools::findMatchingFoldersRecursively( rootFolder, layout.resultFolderFilter, folders, callback );
                           callbackFiles = RiaFileSearchTools::findFilesInFolders( folders, fileFilters, callback );
                       } );

    if ( !useExternalRoot )
    {
        const int count = static_cast<int>( realizationCount );

        // The root folder itself is included in the folders found
        EXPECT_EQ( 1 + layout.sharedFolders + count * layout.foldersPerRealization, allFolders.size() );
        EXPECT_EQ( count * layout.resultFoldersPerRealization, resultFolders.size() );
        EXPECT_EQ( count * 2, files.size() );
        EXPECT_EQ( files, callbackFiles );
    }

    recordSeconds( "folders_all", allFoldersSeconds );
    recordSeconds( "folders_fixed_names", resultFoldersSeconds );
    recordSeconds( "files", filesSeconds );
    recordSeconds( "search_with_callback", callbackSeconds );
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// The tests only use the public RiaFileSearchTools API, so the same test file can be dropped into other builds to
/// compare results. The ensembles are created in a temporary folder.
//--------------------------------------------------------------------------------------------------
TEST( RiaFileSearchToolsPerformance, DISABLED_Perf_EnsembleFolderAndFileSearch )
{
    runEnsembleSearchPerformanceTest( fmuLayout(), true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaFileSearchToolsPerformance, DISABLED_Perf_EnsembleFolderAndFileSearchEverest )
{
    runEnsembleSearchPerformanceTest( everestLayout(), false );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaFileSearchToolsPerformance, DISABLED_Perf_EnsembleFolderAndFileSearchOpmFlow )
{
    runEnsembleSearchPerformanceTest( opmFlowLayout(), false );
}
