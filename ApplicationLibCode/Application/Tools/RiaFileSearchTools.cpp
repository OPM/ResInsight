/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025     Equinor ASA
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

#include "RiaFileSearchTools.h"

#include "RiaFilePathTools.h"

#include <QDir>
#include <QFileInfo>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RiaFileSearchTools::findFilesInFolders( const QStringList&                           folders,
                                                    const QStringList&                           fileFilters,
                                                    const std::function<bool( const QString& )>& callback )
{
    QStringList allFiles;

    auto listFolder = [&fileFilters]( const QString& folder )
    {
        QDir        qdir( folder );
        QStringList files = qdir.entryList( fileFilters, QDir::Files );
        for ( QString& file : files )
        {
            file = qdir.absoluteFilePath( file );
        }
        return files;
    };

    for ( const auto& folder : folders )
    {
        if ( callback && !callback( QDir( folder ).absolutePath() ) ) return allFiles;
        allFiles.append( listFolder( folder ) );
    }
    return allFiles;
}

namespace
{
//--------------------------------------------------------------------------------------------------
/// A filter part without wildcards names a single folder. Check it directly instead of listing and matching all
/// entries in the parent folder, which is expensive for folders with many entries and on network drives. Folder
/// names are matched case insensitive, so if there is no folder with the exact name, fall back to listing the parent.
//--------------------------------------------------------------------------------------------------
QFileInfoList findSubFolders( const QString& parentDir, const QString& filterPart )
{
    const bool isLiteralName = !filterPart.isEmpty() && !filterPart.startsWith( '.' ) && !filterPart.contains( '*' ) &&
                               !filterPart.contains( '?' ) && !filterPart.contains( '[' );
    if ( isLiteralName )
    {
        const QFileInfo folderInfo( QDir( parentDir ).absoluteFilePath( filterPart ) );
        if ( folderInfo.isDir() ) return QFileInfoList{ folderInfo };
    }

    QDir qdir( parentDir, filterPart, QDir::NoSort, QDir::Dirs | QDir::NoDotAndDotDot );
    return qdir.entryInfoList();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void findMatchingFoldersRecursivelyImpl( const QString&                               currentDir,
                                         const QString&                               folderFilter,
                                         QStringList&                                 matchingFolders,
                                         const std::function<bool( const QString& )>& callback,
                                         QStringList&                                 canonicalAncestors )
{
    if ( callback && !callback( currentDir ) )
    {
        return;
    }

    QStringList pathFilterPartList;
    if ( folderFilter.isEmpty() )
    {
        pathFilterPartList.push_back( "*" );
    }
    else
    {
        pathFilterPartList = folderFilter.split( RiaFilePathTools::separator() );
    }

    const QFileInfoList subDirs = findSubFolders( currentDir, pathFilterPartList[0] );

    if ( pathFilterPartList.size() == 1 && pathFilterPartList[0] == "*" )
    {
        matchingFolders.push_back( currentDir );
    }

    for ( const QFileInfo& subDirInfo : subDirs )
    {
        const QString fullPath = subDirInfo.absoluteFilePath();

        // Resolving the canonical path is expensive, especially on network drives. Only do it for links, as the
        // canonical path of a regular folder can be derived from the canonical path of its parent.
        QString canonicalPath;
        if ( subDirInfo.isSymLink() || subDirInfo.isJunction() || canonicalAncestors.isEmpty() || canonicalAncestors.last().isEmpty() )
        {
            canonicalPath = subDirInfo.canonicalFilePath();
        }
        else
        {
            canonicalPath = QDir::cleanPath( canonicalAncestors.last() + "/" + subDirInfo.fileName() );
        }

        // Skip symbolic links pointing to a folder already in the current search path
        if ( !canonicalPath.isEmpty() && canonicalAncestors.contains( canonicalPath ) ) continue;

        QString nextPathFilter;

        if ( pathFilterPartList.size() == 1 && pathFilterPartList[0] == "*" )
        {
            nextPathFilter = "*";
        }
        else
        {
            auto nextFilterList = pathFilterPartList;
            nextFilterList.removeFirst();
            nextPathFilter = nextFilterList.join( RiaFilePathTools::separator() );
        }

        canonicalAncestors.push_back( canonicalPath );
        findMatchingFoldersRecursivelyImpl( fullPath, nextPathFilter, matchingFolders, callback, canonicalAncestors );
        canonicalAncestors.pop_back();
    }
}

} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaFileSearchTools::findMatchingFoldersRecursively( const QString&                               currentDir,
                                                         const QString&                               folderFilter,
                                                         QStringList&                                 matchingFolders,
                                                         const std::function<bool( const QString& )>& callback )
{
    QStringList canonicalAncestors;
    canonicalAncestors.push_back( QFileInfo( currentDir ).canonicalFilePath() );
    findMatchingFoldersRecursivelyImpl( currentDir, folderFilter, matchingFolders, callback, canonicalAncestors );
}
