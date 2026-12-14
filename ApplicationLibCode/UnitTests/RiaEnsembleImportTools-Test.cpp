#include "gtest/gtest.h"

#include "Tools/Ensemble/RiaEnsembleImportTools.h"
#include "Tools/RiaFileSearchTools.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

namespace internal
{
QString placeholderText()
{
    return "$(INDEX)";
}

void createEmptyFile( const QString& filePath )
{
    QDir().mkpath( QFileInfo( filePath ).absolutePath() );

    QFile file( filePath );
    if ( file.open( QIODevice::WriteOnly ) ) file.close();
}
} // namespace internal

TEST( RimPathPatternFileSetTest, OneVaryingNumberRealizations )
{
    QStringList filePaths = { "drogon-varying-grid-geometry/realization-0/iter-0/eclipse/model/DROGON-0.EGRID",
                              "drogon-varying-grid-geometry/realization-1/iter-0/eclipse/model/DROGON-1.EGRID",
                              "drogon-varying-grid-geometry/realization-2/iter-0/eclipse/model/DROGON-2.EGRID",
                              "drogon-varying-grid-geometry/realization-3/iter-0/eclipse/model/DROGON-3.EGRID",
                              "drogon-varying-grid-geometry/realization-13/iter-0/eclipse/model/DROGON-13.EGRID" };

    const auto& [basePath, numberRange] = RiaEnsembleImportTools::findPathPattern( filePaths, internal::placeholderText() );
    EXPECT_STREQ( basePath.toStdString().data(),
                  "drogon-varying-grid-geometry/realization-$(INDEX)/iter-0/eclipse/model/DROGON-$(INDEX).EGRID" );
    EXPECT_STREQ( numberRange.toStdString().data(), "0-3, 13" );

    const auto paths = RiaEnsembleImportTools::createPathsFromPattern( basePath, numberRange, internal::placeholderText() );
    EXPECT_EQ( paths.size(), 5 );
    if ( paths.size() != filePaths.size() ) return;
    for ( auto i = 0; i < paths.size(); i++ )
    {
        EXPECT_STREQ( paths[i].toStdString().data(), filePaths[i].toStdString().data() );
    }
}

TEST( RimPathPatternFileSetTest, FolderNameContainingDot )
{
    QStringList filePaths = { "/scratch/fmu/user/drogon.2024/realization-0/iter-0/eclipse/model/DROGON-0.ESMRY",
                              "/scratch/fmu/user/drogon.2024/realization-1/iter-0/eclipse/model/DROGON-1.ESMRY",
                              "/scratch/fmu/user/drogon.2024/realization-2/iter-0/eclipse/model/DROGON-2.ESMRY" };

    const auto& [pattern, numberRange] = RiaEnsembleImportTools::findPathPattern( filePaths, internal::placeholderText() );
    EXPECT_STREQ( pattern.toStdString().data(),
                  "/scratch/fmu/user/drogon.2024/realization-$(INDEX)/iter-0/eclipse/model/DROGON-$(INDEX).ESMRY" );
    EXPECT_STREQ( numberRange.toStdString().data(), "0-2" );

    const auto paths = RiaEnsembleImportTools::createPathsFromPattern( pattern, numberRange, internal::placeholderText() );
    EXPECT_EQ( paths.size(), filePaths.size() );
    if ( paths.size() != filePaths.size() ) return;
    for ( auto i = 0; i < paths.size(); i++ )
    {
        EXPECT_STREQ( paths[i].toStdString().data(), filePaths[i].toStdString().data() );
    }
}

TEST( RimPathPatternFileSetTest, SearchFileSystemFolderNameContainingDot )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    const QString rootFolder = QDir::fromNativeSeparators( tempDir.path() ) + "/drogon.2024";

    for ( int realizationNumber = 0; realizationNumber < 3; realizationNumber++ )
    {
        const QString filePath =
            QString( "%1/realization-%2/iter-0/eclipse/model/DROGON-%2.SMSPEC" ).arg( rootFolder ).arg( realizationNumber );
        internal::createEmptyFile( filePath );
    }

    const QString pathPattern = rootFolder + "/realization-*/iter-0/eclipse/model/DROGON-*";

    const auto paths = RiaEnsembleImportTools::createPathsBySearchingFileSystem( pathPattern, ".SMSPEC", "*" );
    EXPECT_EQ( paths.size(), 3 );
}

TEST( RimPathPatternFileSetTest, OneVaryingNumberMultipleLocations )
{
    QStringList filePaths = { "file_1/path-02/real-1.txt", "file_2/path-02/real-2.txt", "file_3/path-02/real-3.txt", "file_13/path-02/real-13.txt" };
    const auto& [basePath, numberRange] = RiaEnsembleImportTools::findPathPattern( filePaths, internal::placeholderText() );
    EXPECT_STREQ( basePath.toStdString().data(), "file_$(INDEX)/path-02/real-$(INDEX).txt" );
    EXPECT_STREQ( numberRange.toStdString().data(), "1-3, 13" );

    const auto paths = RiaEnsembleImportTools::createPathsFromPattern( basePath, numberRange, internal::placeholderText() );
    EXPECT_EQ( paths.size(), 4 );
    EXPECT_STREQ( paths[0].toStdString().data(), "file_1/path-02/real-1.txt" );
    EXPECT_STREQ( paths[1].toStdString().data(), "file_2/path-02/real-2.txt" );
    EXPECT_STREQ( paths[2].toStdString().data(), "file_3/path-02/real-3.txt" );
    EXPECT_STREQ( paths[3].toStdString().data(), "file_13/path-02/real-13.txt" );
}

TEST( RimPathPatternFileSetTest, OneVaryingNumber )
{
    QStringList filePaths = { "file_001.txt", "file_002.txt", "file_003.txt" };
    auto        result    = RiaEnsembleImportTools::findPathPattern( filePaths, internal::placeholderText() );
    EXPECT_STREQ( result.first.toStdString().data(), "file_$(INDEX)$(INDEX)$(INDEX).txt" );
    EXPECT_STREQ( result.second.toStdString().data(), "1-3" );
}

TEST( RimPathPatternFileSetTest, ZeroPaddedNumbersRoundTrip )
{
    QStringList filePaths = { "Case/Real0/BRUGGE_0000.EGRID",
                              "Case/Real10/BRUGGE_0010.EGRID",
                              "Case/Real30/BRUGGE_0030.EGRID",
                              "Case/Real40/BRUGGE_0040.EGRID" };

    const auto& [pattern, numberRange] = RiaEnsembleImportTools::findPathPattern( filePaths, "*" );
    EXPECT_STREQ( pattern.toStdString().data(), "Case/Real*/BRUGGE_****.EGRID" );
    EXPECT_STREQ( numberRange.toStdString().data(), "0, 10, 30, 40" );

    const auto paths = RiaEnsembleImportTools::createPathsFromPattern( pattern, numberRange, "*" );
    ASSERT_EQ( paths.size(), filePaths.size() );
    for ( auto i = 0; i < paths.size(); i++ )
    {
        EXPECT_STREQ( paths[i].toStdString().data(), filePaths[i].toStdString().data() );
    }
}

TEST( RimPathPatternFileSetTest, ZeroPaddedPatternMatchesFileSystem )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    const QString rootFolder = QDir::fromNativeSeparators( tempDir.path() );
    for ( int realizationNumber : { 1, 2, 12 } )
    {
        internal::createEmptyFile(
            QString( "%1/realization-%2/CASE_%3.EGRID" ).arg( rootFolder ).arg( realizationNumber ).arg( realizationNumber, 3, 10, QChar( '0' ) ) );
    }

    const auto paths = RiaEnsembleImportTools::createPathsBySearchingFileSystem( rootFolder + "/realization-*/CASE_***", ".EGRID", "*" );
    EXPECT_EQ( paths.size(), 3 );
}

TEST( RimPathPatternFileSetTest, EmptyInput )
{
    QStringList filePaths;
    auto        result = RiaEnsembleImportTools::findPathPattern( filePaths, internal::placeholderText() );
    EXPECT_TRUE( result.first.isEmpty() );
    EXPECT_TRUE( result.second.isEmpty() );
}

TEST( RimPathPatternFileSetTest, NoVaryingNumbers )
{
    QStringList filePaths = { "file_123.txt", "file_123.txt" };
    auto        result    = RiaEnsembleImportTools::findPathPattern( filePaths, internal::placeholderText() );
    EXPECT_TRUE( result.first.isEmpty() );
    EXPECT_TRUE( result.second.isEmpty() );
}

TEST( RimPathPatternFileSetTest, DefaultSearchFolderPatternAllGroupingModes )
{
    using Mode = RiaDefines::EnsembleGroupingMode;

    const QString fmuFolder = "X:/Data/drogon/realization-*/iter-3/eclipse/model";

    EXPECT_EQ( QString( "X:/Data/drogon/realization-*/iter-3" ),
               RiaEnsembleImportTools::defaultSearchFolderPattern( fmuFolder, Mode::FMU_FOLDER_STRUCTURE ) );
    EXPECT_EQ( QString( "X:/Data/drogon/realization-2/iter-3" ),
               RiaEnsembleImportTools::defaultSearchFolderPattern( "X:/Data/drogon/realization-2/iter-3/eclipse/model",
                                                                   Mode::FMU_FOLDER_STRUCTURE ) );

    // Already at iteration level, or no realization folder: unchanged
    EXPECT_EQ( QString( "X:/Data/drogon/realization-*/iter-3" ),
               RiaEnsembleImportTools::defaultSearchFolderPattern( "X:/Data/drogon/realization-*/iter-3", Mode::FMU_FOLDER_STRUCTURE ) );
    EXPECT_EQ( QString( "X:/Data/drogon/realization-*" ),
               RiaEnsembleImportTools::defaultSearchFolderPattern( "X:/Data/drogon/realization-*", Mode::FMU_FOLDER_STRUCTURE ) );
    EXPECT_EQ( QString( "X:/Data/batch_*/sim" ),
               RiaEnsembleImportTools::defaultSearchFolderPattern( "X:/Data/batch_*/sim", Mode::FMU_FOLDER_STRUCTURE ) );

    // Other grouping modes keep the full folder
    EXPECT_EQ( fmuFolder, RiaEnsembleImportTools::defaultSearchFolderPattern( fmuFolder, Mode::EVEREST_FOLDER_STRUCTURE ) );
    EXPECT_EQ( fmuFolder, RiaEnsembleImportTools::defaultSearchFolderPattern( fmuFolder, Mode::NONE ) );
    EXPECT_EQ( QString( "X:/Data/case/run-*" ),
               RiaEnsembleImportTools::defaultSearchFolderPattern( "X:/Data/case/run-*", Mode::RESINSIGHT_OPMFLOW_STRUCTURE ) );
}

TEST( RimPathPatternFileSetTest, ShortenedFmuFolderPatternFindsSameFolders )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    const QString rootFolder = QDir::fromNativeSeparators( tempDir.path() );
    for ( int realizationNumber : { 0, 1, 2 } )
    {
        internal::createEmptyFile(
            QString( "%1/realization-%2/iter-3/eclipse/model/CASE-%2.SMSPEC" ).arg( rootFolder ).arg( realizationNumber ) );
    }

    const auto searchFolders = [&rootFolder]( const QString& folderPattern )
    {
        QStringList folders;
        RiaFileSearchTools::findMatchingFoldersRecursively( rootFolder, folderPattern, folders );
        return RiaFileSearchTools::findFilesInFolders( folders, { "*.SMSPEC" } );
    };

    const QString fullFolder = "realization-*/iter-3/eclipse/model";
    const QString shortened =
        RiaEnsembleImportTools::defaultSearchFolderPattern( fullFolder, RiaDefines::EnsembleGroupingMode::FMU_FOLDER_STRUCTURE );
    EXPECT_EQ( QString( "realization-*/iter-3" ), shortened );

    EXPECT_EQ( 3, searchFolders( fullFolder ).size() );
    EXPECT_EQ( searchFolders( fullFolder ), searchFolders( shortened ) );
}
