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

#include "RicExportFeatureImpl.h"
#include "RicExportGridQCReportUi.h"

#include "RimEclipseCase.h"
#include "RimEclipseCellColors.h"

#include "Riu3DMainWindowTools.h"
#include "RiuFileDialogTools.h"

#include "cafPdmUiPropertyViewDialog.h"
#include "cafSelectionManager.h"

#include <QAction>
#include <QFileInfo>
#include <QMessageBox>

CAF_CMD_SOURCE_INIT( RicExportGridQCReportFeature, "RicExportGridQCReportFeature" );

namespace
{
const QString exportDialogName = "GRID_QC_REPORT_EXPORT";
const QString featureTitle     = "Export Grid Quality Report";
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
}
