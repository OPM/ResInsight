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
#include "RiaGuiApplication.h"
#include "RiaLogging.h"
#include "RiaResultNames.h"

#include "RicExportFeatureImpl.h"
#include "RicExportGridQCReportUi.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigGridQualityResultCalculator.h"
#include "RigMainGrid.h"

#include "RimDialogData.h"
#include "RimEclipseCase.h"
#include "RimProject.h"

#include "Riu3DMainWindowTools.h"
#include "RiuFileDialogTools.h"
#include "RiuMainWindow.h"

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
const QString featureTitle     = "Grid Quality Report";
const QString splitter         = "-----------------------------------------------------------------------------------------";

QString formatNumber( size_t number )
{
    return QString( "%1" ).arg( number, 9, 10, QChar( ' ' ) );
}

QString degrees( double angleValue )
{
    return QString::number( angleValue ) + " degrees";
}

void appendReport( QStringList& report, RigGridQualityResultCalculator::ResultEntry& result, const QString& description, bool includeDetails )
{
    report << "";
    report << description + " (" + QString::number( result.size() ) + "):";
    report << splitter;
    if ( includeDetails )
    {
        for ( const auto& cell : result )
        {
            QString line = QString::number( std::get<0>( cell ) ) + " " + QString::number( std::get<1>( cell ) );
            auto    k    = std::get<2>( cell );
            // skip k if 0, it is just a column (I,J) index
            if ( k > 0 ) line += " " + QString::number( k );

            report << line;
        }
    }
    else
    {
        report << "Details not included.";
    }
    report << splitter;
    report << "";
}

void appendReport( QStringList& report, QStringList& result, const QString& description, bool includeDetails )
{
    report << "";
    report << description + " (" + QString::number( result.size() ) + "):";
    report << splitter;
    if ( includeDetails )
    {
        for ( const auto& line : result )
        {
            report << line;
        }
    }
    else
    {
        report << "Details not included.";
    }
    report << splitter;
    report << "";
}

} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportFeature::onActionTriggered( bool isChecked )
{
    auto eCase = dynamic_cast<RimEclipseCase*>( caf::SelectionManager::instance()->selectedItem() );
    if ( eCase == nullptr ) return;

    exportGridQCReport( eCase );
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

    auto exportSettings = RimProject::current()->dialogData()->createExportGridQCReportUi();

    RiaApplication* app = RiaApplication::instance();

    if ( exportSettings->exportFileName().isEmpty() )
    {
        QString name = eCase->uiName();
        name         = name.replace( " ", "_" );

        QString defaultDir  = app->lastUsedDialogDirectoryWithFallbackToProjectFolder( exportDialogName );
        QString defaultFile = defaultDir + "/" + name + "_gridquality.txt";
        exportSettings->setExportFileName( defaultFile );
    }

    caf::PdmUiPropertyViewDialog propertyDialog( Riu3DMainWindowTools::mainWindowWidget(), exportSettings, featureTitle, "" );
    // RicExportFeatureImpl::configureForExport( propertyDialog.dialogButtonBox() );
    if ( propertyDialog.exec() != QDialog::Accepted ) return;

    app->setLastUsedDialogDirectory( exportDialogName, QFileInfo( exportSettings->exportFileName() ).absolutePath() );

    doExport( exportSettings, eCase );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportFeature::doExport( RicExportGridQCReportUi* exportSettings, RimEclipseCase* eCase )
{
    auto [report, details] = generateReport( exportSettings, eCase );
    if ( report.count() == 0 )
    {
        RiaLogging::error( "Empty report generated, skipping output to file." );
        return;
    }

    if ( exportSettings->exportToFile() && !exportSettings->exportFileName().isEmpty() )
    {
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
            out << item << '\n';
        }

        for ( const QString& item : details )
        {
            out << item << '\n';
        }

        out << splitter;
        out << "\nEND OF REPORT\n";

        file.close();

        RiaLogging::info( "Grid Quality Report exported to: " + exportSettings->exportFileName().toStdString() );
    }

    if ( exportSettings->showInDockView() )
    {
        RiaGuiApplication::instance()->getOrCreateAndShowMainWindow()->showTextReportWindow( report, details );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<QStringList, QStringList> RicExportGridQCReportFeature::generateReport( RicExportGridQCReportUi* exportSettings, RimEclipseCase* eCase )
{
    if ( exportSettings == nullptr || eCase == nullptr || eCase->eclipseCaseData() == nullptr ) return {};

    auto [includeSideAngleMax, sideAngleMax]          = exportSettings->includeCellsMaxSideAngleAbove();
    auto [includeSideAngleMin, sideAngleMin]          = exportSettings->includeCellsMinSideAngleBelow();
    auto [includeTopAngleMax, topAngleMax]            = exportSettings->includeCellsMaxTopAngleAbove();
    auto [includeTopAngleMin, topAngleMin]            = exportSettings->includeCellsMinTopAngleBelow();
    auto [includePillarDeviation, maxPillarDeviation] = exportSettings->includeCellsPillarDeviationAbove();

    auto results = eCase->eclipseCaseData()->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    if ( results == nullptr )
    {
        RiaLogging::error( "No results found for selected case!" );
        return {};
    }

    if ( results->activeCellInfo() == nullptr )
    {
        RiaLogging::error( "No active cell information found for selected case!" );
        return {};
    }

    auto resultMap =
        RigGridQualityResultCalculator::cellStatistics( results, sideAngleMax, sideAngleMin, topAngleMax, topAngleMin, maxPillarDeviation );

    auto nncList          = RigGridQualityResultCalculator::inactiveNncCellStatistics( results );
    auto nncNoOverlapList = RigGridQualityResultCalculator::noCommonAreaNNCStatistics( results );

    QStringList report;
    QStringList details;

    report << splitter;
    report << "RESINSIGHT GRID QUALITY REPORT";
    report << "";
    report << "Exported from ResInsight version: " + QString( RiaApplication::getVersionStringApp( false ) );
    report << "Report generated on: " + QDateTime::currentDateTime().toString( Qt::TextDate );
    report << "";
    report << "Grid File: " + eCase->gridFileName();
    report << splitter;
    report << "Total number of cells        : " + formatNumber( eCase->eclipseCaseData()->mainGrid()->totalCellCount() );
    report << "Total number of active cells : " + formatNumber( results->activeCellInfo()->reservoirActiveCellCount() );
    report << splitter;
    report << "";
    report << "";
    report << "Number of active cells with the following issues:";
    report << splitter;
    report << "Collapsed           : " + formatNumber( resultMap[RiaResultNames::qcCollapsed()].size() );
    report << "Negative thickness  : " + formatNumber( resultMap[RiaResultNames::qcNegativeThickness()].size() );
    report << "Isolated            : " + formatNumber( resultMap[RiaResultNames::qcIsolated()].size() );
    report << "Has gap below       : " + formatNumber( resultMap[RiaResultNames::qcGapBelow()].size() );
    report << "Concave (projected) : " + formatNumber( resultMap[RiaResultNames::qcConcaveProj()].size() );
    report << "Faulted             : " + formatNumber( resultMap[RiaResultNames::qcFaulted()].size() );
    report << "Has NNC             : " + formatNumber( resultMap[RiaResultNames::riNncCells()].size() );
    report << "";
    report << "";
    report << "Number of NNCs with the following issues:";
    report << splitter;
    report << "Connection to inactive cell           : " + formatNumber( resultMap[RiaResultNames::qcInactiveNnc()].size() );
    report << "Connection between two inactive cells : " + formatNumber( nncList.count() );
    report << "No common area                        : " + formatNumber( nncNoOverlapList.count() );
    report << "";
    report << "";
    report << "Number of active cells outside specified angle limits:";
    report << splitter;
    report << "Minimum side corner angle             : " + formatNumber( resultMap[RiaResultNames::qcMinangleSides()].size() );
    report << "Maximum side corner angle             : " + formatNumber( resultMap[RiaResultNames::qcMaxangleSides()].size() );
    report << "Minimum top/base corner angle         : " + formatNumber( resultMap[RiaResultNames::qcMinangleTopbase()].size() );
    report << "Maximum top/base corner angle         : " + formatNumber( resultMap[RiaResultNames::qcMaxangleTopbase()].size() );
    report << "Minimum top/base corner angle (proj.) : " + formatNumber( resultMap[RiaResultNames::qcMinangleTopbaseProj()].size() );
    report << "Maximum top/base corner angle (proj.) : " + formatNumber( resultMap[RiaResultNames::qcMaxangleTopbaseProj()].size() );
    report << "";
    report << "";
    report << "Number of cell columns outside specified angle limits:";
    report << splitter;
    report << "Maximum pillar deviation : " + formatNumber( resultMap[RiaResultNames::qcMaxPillarDeviation()].size() );
    report << "";
    report << "";
    report << "Angle limits used in report:";
    report << splitter;
    report << "Minimum side corner angle     : " + degrees( sideAngleMin );
    report << "Maximum side corner angle     : " + degrees( sideAngleMax );
    report << "Minimum top/base corner angle : " + degrees( topAngleMin );
    report << "Maximum top/base corner angle : " + degrees( topAngleMax );
    report << "Maximum pillar deviation      : " + degrees( maxPillarDeviation );
    report << "";
    report << "";

    details << splitter;
    details << "REPORT DETAILS";
    details << splitter;

    details << "";

    appendReport( details, resultMap[RiaResultNames::qcCollapsed()], "Collapsed cells", exportSettings->includeCollapsedCells() );
    appendReport( details,
                  resultMap[RiaResultNames::qcNegativeThickness()],
                  "Cells with negative thickness",
                  exportSettings->includeCellsWithNegativeThickness() );
    appendReport( details, resultMap[RiaResultNames::qcIsolated()], "Isolated cells", exportSettings->includeIsolatedCells() );
    appendReport( details, resultMap[RiaResultNames::qcGapBelow()], "Cells with gap below", exportSettings->includeCellsWithGap() );
    appendReport( details, resultMap[RiaResultNames::qcConcaveProj()], "Concave cells (projected)", exportSettings->includeConcaveCells() );
    appendReport( details, resultMap[RiaResultNames::qcFaulted()], "Faulted cells", exportSettings->includeFaultedCells() );
    appendReport( details, resultMap[RiaResultNames::riNncCells()], "Cells with NNC", exportSettings->includeCellsWithNnc() );
    appendReport( details, resultMap[RiaResultNames::qcInactiveNnc()], "Cells with inactive NNC", exportSettings->includeCellsWithInactiveNnc() );

    appendReport( details,
                  resultMap[RiaResultNames::qcMinangleSides()],
                  "Cells with minimum side corner angle below " + degrees( sideAngleMin ),
                  includeSideAngleMin );
    appendReport( details,
                  resultMap[RiaResultNames::qcMaxangleSides()],
                  "Cells with maximum side corner angle above " + degrees( sideAngleMax ),
                  includeSideAngleMax );
    appendReport( details,
                  resultMap[RiaResultNames::qcMinangleTopbase()],
                  "Cells with minimum top or base corner angle below " + degrees( topAngleMin ),
                  includeTopAngleMin );
    appendReport( details,
                  resultMap[RiaResultNames::qcMinangleTopbaseProj()],
                  "Cells with minimum top or base corner angle below " + degrees( topAngleMin ) + " (projected to XY plane)",
                  includeTopAngleMin );
    appendReport( details,
                  resultMap[RiaResultNames::qcMaxangleTopbase()],
                  "Cells with maximum top or base corner angle above " + degrees( topAngleMax ),
                  includeTopAngleMax );
    appendReport( details,
                  resultMap[RiaResultNames::qcMaxangleTopbaseProj()],
                  "Cells with maximum top or base corner angle above " + degrees( topAngleMax ) + " (projected to XY plane)",
                  includeTopAngleMax );
    appendReport( details,
                  resultMap[RiaResultNames::qcMaxPillarDeviation()],
                  "Cell columns (I,J) with maximum pillar deviation above " + degrees( maxPillarDeviation ),
                  includePillarDeviation );
    appendReport( details, nncList, "NNCs connecting two inactive cells", exportSettings->includeCellsWithInactiveNnc() );
    appendReport( details, nncNoOverlapList, "NNCs with no common area", exportSettings->includeNoOverlapNnc() );

    return { report, details };
}
