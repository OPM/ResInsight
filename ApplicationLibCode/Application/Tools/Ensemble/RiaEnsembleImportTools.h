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

#pragma once

#include "Summary/RiaSummaryDefines.h"

#include <QStringList>

class RimSummaryCase;

namespace RiaEnsembleImportTools
{
struct CreateConfig
{
    RiaDefines::FileType fileType;
    bool                 ensembleOrGroup;
    bool                 allowDialogs;
    bool                 buildSummaryAddresses = true;
};
std::vector<RimSummaryCase*> createSummaryCasesFromFiles( const QStringList& fileNames, CreateConfig createConfig );

std::pair<QString, QString> findPathPattern( const QStringList& filePaths, const QString& placeholderString );

// Shorten the folder pattern of the summary files of an ensemble to the level where the grouping mode starts to identify
// the ensemble. For the FMU folder structure, 'case/realization-*/iter-3/eclipse/model' is shortened to
// 'case/realization-*/iter-3', which makes it easy to edit the iteration number. Other grouping modes, or folder patterns
// not matching the expected structure, are returned unchanged. Expects '/' as path separator.
QString defaultSearchFolderPattern( const QString& folderPattern, RiaDefines::EnsembleGroupingMode groupingMode );

QStringList createPathsFromPattern( const QString& basePath, const QString& numberRange, const QString& placeholderString );
QStringList createPathsBySearchingFileSystem_obsolete( const QString& pathPattern,
                                                       const QString& placeholderString,
                                                       const QString& enumerationString );
QStringList createPathsBySearchingFileSystem( const QString& pathPattern, const QString& extension, const QString& placeholderString );
QStringList getMatchingFiles( const QString& basePath, const QString& regexPattern );

} // namespace RiaEnsembleImportTools
