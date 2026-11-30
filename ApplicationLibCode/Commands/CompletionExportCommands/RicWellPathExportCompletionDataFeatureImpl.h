/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2017 Statoil ASA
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

#include "RigCompletionData.h"

#include "RicExportCompletionDataSettingsUi.h"

#include "cvfVector2.h"
#include "cvfVector3.h"

#include <QDateTime>
#include <QFile>

#include <memory>
#include <optional>
#include <set>
#include <vector>

class RigCell;
class RigEclipseCaseData;
class RigMainGrid;
class RimEclipseCase;
class RimFishbones;
class RimPerforationInterval;
class RimWellPath;
class RimWellPathValve;
class RimWellPathFracture;
class RimNonDarcyPerforationParameters;
class RifTextDataTableFormatter;
class RigVirtualPerforationTransmissibilities;
class SubSegmentIntersectionInfo;

//==================================================================================================
///
//==================================================================================================
using QFilePtr = std::shared_ptr<QFile>;

//==================================================================================================
///
//==================================================================================================
class RicWellPathExportCompletionDataFeatureImpl
{
public:
    static void exportCompletions( const std::vector<RimWellPath*>& wellPaths, const RicExportCompletionDataSettingsUi& exportSettings );

    static std::vector<RigCompletionData> computeStaticCompletionsForWellPath( RimWellPath* wellPath, RimEclipseCase* eclipseCase );

    static std::vector<RigCompletionData>
        computeDynamicCompletionsForWellPath( RimWellPath* wellPath, RimEclipseCase* eclipseCase, size_t timeStepIndex );

    static std::vector<RigCompletionData>
        completionDataForWellPath( RimWellPath* wellPath, RimEclipseCase* eCase, const std::optional<QDateTime>& exportDate = std::nullopt );

    // Completion data for several well paths (including their laterals), combined per cell into one connection.
    // Connections are ordered with each well path's mainbore connections first, followed by each lateral's
    // (depth-first), matching ResInsight's internal completion ordering (see
    // https://github.com/OPM/ResInsight/issues/14963).
    static std::vector<RigCompletionData> completionDataForWellPaths( const std::vector<RimWellPath*>& wellPaths,
                                                                      RimEclipseCase*                  eCase,
                                                                      const std::optional<QDateTime>&  exportDate = std::nullopt );

    static std::pair<double, cvf::Vec2i>
        wellPathUpperGridIntersectionIJ( const RimEclipseCase* gridCase, const RimWellPath* wellPath, const QString& gridName = "" );

    static std::optional<QDateTime> exportDateForTimeStep( const RimEclipseCase* eclipseCase, size_t timeStepIndex );

    // The last time step of the case at or before the export date. The first time step when no date is given,
    // or when the date is before all time steps.
    static size_t timeStepForExportDate( const RimEclipseCase* eclipseCase, const std::optional<QDateTime>& exportDate );

private:
    static void exportWellPathFractureReport( RimEclipseCase*                                   sourceCase,
                                              QFilePtr                                          exportFile,
                                              const std::vector<RicWellPathFractureReportItem>& wellPathFractureReportItems );

    static void exportWelspecsToFile( RimEclipseCase*                       gridCase,
                                      QFilePtr                              exportFile,
                                      const std::vector<RigCompletionData>& completions,
                                      bool                                  exportDataSourceAsComment );

    static void exportWelspeclToFile( RimEclipseCase*                                          gridCase,
                                      QFilePtr                                                 exportFile,
                                      const std::map<QString, std::vector<RigCompletionData>>& completions );

    // The completions of each well must already be ordered along each trajectory (main bore first, then laterals, by MD).
    // Rows are grouped by well name, and the order within a well is preserved.
    static void sortAndExportCompletionsToFile( RimEclipseCase*                                      eclipseCase,
                                                const QString&                                       exportFolder,
                                                const QString&                                       fileName,
                                                const std::vector<RigCompletionData>&                completions,
                                                const std::vector<RicWellPathFractureReportItem>&    wellPathFractureReportItems,
                                                RicExportCompletionDataSettingsUi::CompdatExportType exportType,
                                                bool                                                 exportDataSourceAsComment,
                                                bool                                                 exportWelspec );

    // A non-empty gridName exports the LGR variants of the tables (COMPDATL, WPIMULTL, COMPLMPL)
    static void exportCompdatAndWpimultTables( QFilePtr                                             exportFile,
                                               const QString&                                       gridName,
                                               std::vector<RigCompletionData>                       completions,
                                               RicExportCompletionDataSettingsUi::CompdatExportType exportType,
                                               bool                                                 exportDataSourceAsComment );

    static void exportCarfinForTemporaryLgrs( const RimEclipseCase* sourceCase, const QString& folder );
};
