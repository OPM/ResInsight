/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RicExportGridQCReportFeature.h"

#include "RiaApplication.h"
#include "RiaLogging.h"
#include "RiaResultNames.h"

#include "RicExportFeatureImpl.h"
#include "RicExportGridQCReportUi.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigGridQualityResultCalculator.h"
#include "RigMainGrid.h"

#include "RimEclipseCase.h"
#include "RimEclipseCellColors.h"

#include "Riu3DMainWindowTools.h"
#include "RiuFileDialogTools.h"

#include "cafPdmUiPropertyViewDialog.h"
#include "cafSelectionManager.h"

#include <QAction>
#include <QFileInfo>
#include <QMessageBox>
#include <QStringList>

CAF_CMD_SOURCE_INIT( RicExportGridQCReportFeature, "RicExportGridQCReportFeature" );

namespace
{
const QString exportDialogName = "GRID_QC_REPORT_EXPORT";
const QString featureTitle     = "Export Grid Quality Report";

QString formatNumber( size_t number )
{
    return QString( "%1" ).arg( number, 9, 10, ' ' );
}

void appendReport( QStringList& report, RigGridQualityResultCalculator::ResultEntry& result, const QString& description, bool includeDetails )
{
    report << "";
    report << description + " (" + QString::number( result.size() ) + "):";
    report << "------------------------------------------------------------------";
    if ( includeDetails )
    {
        for ( const auto& cell : result )
        {
            QString line = QString::number( std::get<0>( cell ) ) + ", " + QString::number( std::get<1>( cell ) );
            auto    k    = std::get<2>( cell );
            if ( k > 0 ) line += ", " + QString::number( k );

            report << line;
        }
    }
    else
    {
        report << "Details not included.";
    }
    report << "------------------------------------------------------------------";
    report << "";
}

} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportFeature::onActionTriggered( bool isChecked )
{
    auto results = dynamic_cast<RimEclipseCellColors*>( caf::SelectionManager::instance()->selectedItem() );
    if ( results == nullptr ) return;

    exportGridQCReport( results->eclipseCase() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setIcon( QIcon( ":/qualitycontrol.svg" ) );
    actionToSetup->setText( featureTitle + "..." );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportFeature::exportGridQCReport( RimEclipseCase* eCase )
{
    if ( eCase == nullptr ) return;

    QString name = eCase->uiName();
    name         = name.replace( " ", "_" );

    RiaApplication* app         = RiaApplication::instance();
    QString         defaultDir  = app->lastUsedDialogDirectoryWithFallbackToProjectFolder( exportDialogName );
    QString         defaultFile = defaultDir + "/" + name + "_gridquality.txt";

    auto filename =
        RiuFileDialogTools::getSaveFileName( Riu3DMainWindowTools::mainWindowWidget(), featureTitle, defaultFile, "Grid Quality Report (*.txt)" );
    if ( filename.isEmpty() ) return;

    app->setLastUsedDialogDirectory( exportDialogName, QFileInfo( filename ).absolutePath() );

    RicExportGridQCReportUi exportSettings;
    exportSettings.setExportFileName( filename );

    caf::PdmUiPropertyViewDialog propertyDialog( Riu3DMainWindowTools::mainWindowWidget(), &exportSettings, featureTitle, "" );
    RicExportFeatureImpl::configureForExport( propertyDialog.dialogButtonBox() );

    if ( propertyDialog.exec() != QDialog::Accepted ) return;

    doExport( &exportSettings, eCase );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportFeature::doExport( RicExportGridQCReportUi* exportSettings, RimEclipseCase* eCase )
{
    if ( exportSettings == nullptr || eCase == nullptr ) return;

    auto [includeSideAngleMax, sideAngleMax]          = exportSettings->includeCellsMaxSideAngleAbove();
    auto [includeSideAngleMin, sideAngleMin]          = exportSettings->includeCellsMinSideAngleBelow();
    auto [includeTopAngleMax, topAngleMax]            = exportSettings->includeCellsMaxTopAngleAbove();
    auto [includeTopAngleMin, topAngleMin]            = exportSettings->includeCellsMinTopAngleBelow();
    auto [includePillarDeviation, maxPillarDeviation] = exportSettings->includeCellsPillarDeviationAbove();

    auto results = eCase->eclipseCaseData()->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    if ( results == nullptr )
    {
        RiaLogging::error( "No results found for selected case!" );
        return;
    }

    if ( results->activeCellInfo() == nullptr )
    {
        RiaLogging::error( "No active cell information found for selected case!" );
        return;
    }

    auto resultMap =
        RigGridQualityResultCalculator::cellStatistics( results, sideAngleMax, sideAngleMin, topAngleMax, topAngleMin, maxPillarDeviation );

    QStringList report;

    report << "------------------------------------------------------------------";
    report << "RESINSIGHT GRID QUALITY REPORT";
    report << "";
    report << "Exported from ResInsight version: " + QString( RiaApplication::getVersionStringApp( false ) );
    report << "Report generated on: " + QDateTime::currentDateTime().toString( Qt::TextDate );
    report << "";
    report << "Grid File: " + eCase->gridFileName();
    report << "------------------------------------------------------------------";
    report << "Total number of cells        : " + formatNumber( eCase->eclipseCaseData()->mainGrid()->totalCellCount() );
    report << "Total number of active cells : " + formatNumber( results->activeCellInfo()->reservoirActiveCellCount() );
    report << "------------------------------------------------------------------";
    report << "";
    report << "";
    report << "Number of cells with the following issues:";
    report << "------------------------------------------------------------------";
    report << "Collapsed           : " + formatNumber( resultMap[RiaResultNames::qcCollapsed()].size() );
    report << "Negative thickness  : " + formatNumber( resultMap[RiaResultNames::qcNegativeThickness()].size() );
    report << "Isolated            : " + formatNumber( resultMap[RiaResultNames::qcIsolated()].size() );
    report << "Has gap below       : " + formatNumber( resultMap[RiaResultNames::qcGapBelow()].size() );
    report << "Concave (projected) : " + formatNumber( resultMap[RiaResultNames::qcConcaveProj()].size() );
    report << "Faulted             : " + formatNumber( resultMap[RiaResultNames::qcFaulted()].size() );
    report << "";
    report << "";
    report << "Angle limits used in report:";
    report << "------------------------------------------------------------------";
    report << "Minimum side angle             : " + QString::number( sideAngleMin ) + " degrees";
    report << "Maximum side angle             : " + QString::number( sideAngleMax ) + " degrees";
    report << "Minimum top/base angle         : " + QString::number( topAngleMin ) + " degrees";
    report << "Maximum top/base angle         : " + QString::number( topAngleMax ) + " degrees";
    report << "Maximum pillar deviation       : " + QString::number( maxPillarDeviation ) + " degrees";
    report << "";
    report << "";
    report << "Number of cells outside specified angle limits:";
    report << "------------------------------------------------------------------";
    report << "Minimum side angle             : " + formatNumber( resultMap[RiaResultNames::qcMinangleSides()].size() );
    report << "Maximum side angle             : " + formatNumber( resultMap[RiaResultNames::qcMaxangleSides()].size() );
    report << "Minimum top/base angle         : " + formatNumber( resultMap[RiaResultNames::qcMinangleTopbase()].size() );
    report << "Maximum top/base angle         : " + formatNumber( resultMap[RiaResultNames::qcMaxangleTopbase()].size() );
    report << "Minimum top/base angle (proj.) : " + formatNumber( resultMap[RiaResultNames::qcMinangleTopbaseProj()].size() );
    report << "Maximum top/base angle (proj.) : " + formatNumber( resultMap[RiaResultNames::qcMaxangleTopbaseProj()].size() );
    report << "";
    report << "";
    report << "Number of cell columns outside specified angle limits:";
    report << "------------------------------------------------------------------";
    report << "Maximum pillar deviation : " + formatNumber( resultMap[RiaResultNames::qcMaxPillarDeviation()].size() );
    report << "";
    report << "";
    report << "------------------------------------------------------------------";
    report << "REPORT DETAILS";
    report << "------------------------------------------------------------------";

    report << "";

    appendReport( report, resultMap[RiaResultNames::qcCollapsed()], "Collapsed cells", exportSettings->includeCollapsedCells() );
    appendReport( report,
                  resultMap[RiaResultNames::qcNegativeThickness()],
                  "Cells with negative thickness",
                  exportSettings->includeCellsWithNegativeThickness() );
    appendReport( report, resultMap[RiaResultNames::qcIsolated()], "Isolated cells", exportSettings->includeIsolatedCells() );
    appendReport( report, resultMap[RiaResultNames::qcGapBelow()], "Cells with gap below", exportSettings->includeCellsWithGap() );
    appendReport( report, resultMap[RiaResultNames::qcConcaveProj()], "Concave cells (projected)", exportSettings->includeConcaveCells() );
    appendReport( report, resultMap[RiaResultNames::qcFaulted()], "Faulted cells", exportSettings->includeFaultedCells() );

    appendReport( report,
                  resultMap[RiaResultNames::qcMinangleSides()],
                  "Cells with minimum side angle below " + QString::number( sideAngleMin ) + " degrees",
                  includeSideAngleMin );
    appendReport( report,
                  resultMap[RiaResultNames::qcMaxangleSides()],
                  "Cells with maximum side angle above " + QString::number( sideAngleMax ) + " degrees",
                  includeSideAngleMax );
    appendReport( report,
                  resultMap[RiaResultNames::qcMinangleTopbase()],
                  "Cells with minimum top or base angle below " + QString::number( topAngleMin ) + " degrees",
                  includeTopAngleMin );
    appendReport( report,
                  resultMap[RiaResultNames::qcMaxangleTopbaseProj()],
                  "Cells with minimum top or base angle below " + QString::number( topAngleMin ) + " degrees (projected to XY plane)",
                  includeTopAngleMin );
    appendReport( report,
                  resultMap[RiaResultNames::qcMaxangleTopbase()],
                  "Cells with maximum top or base angle above " + QString::number( topAngleMax ) + " degrees",
                  includeTopAngleMax );
    appendReport( report,
                  resultMap[RiaResultNames::qcMaxangleTopbaseProj()],
                  "Cells with maximum top or base angle above " + QString::number( topAngleMax ) + " degrees (projected to XY plane)",
                  includeTopAngleMax );

    appendReport( report,
                  resultMap[RiaResultNames::qcMaxPillarDeviation()],
                  "Cell columns with maximum pillar deviation above " + QString::number( maxPillarDeviation ) + " degrees",
                  includePillarDeviation );

    // Open file for writing
    QFile file( exportSettings->exportFileName() );
    if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) )
    {
        RiaLogging::error( "Error opening file for writing - " + exportSettings->exportFileName().toStdString() );
        return;
    }

    // Write list to file
    QTextStream out( &file );
    for ( const QString& item : report )
    {
        out << item << '\n'; // newline after each item
    }
    file.close();

    RiaLogging::info( "Grid Quality Report exported to: " + exportSettings->exportFileName().toStdString() );
}
