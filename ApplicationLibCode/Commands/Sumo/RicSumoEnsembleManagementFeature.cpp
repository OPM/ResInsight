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
#include "RicSumoEnsembleManagementFeature.h"

#include "RiaDefines.h"

#include "Cloud/RimCloudDataSourceCollection.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicSumoEnsembleManagementFeature, "RicSumoEnsembleManagementFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicSumoEnsembleManagementFeature::isCommandEnabled() const
{
    auto* collection = RimCloudDataSourceCollection::instance();
    return collection && collection->sumoConnector();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicSumoEnsembleManagementFeature::onActionTriggered( bool isChecked )
{
    auto* collection = RimCloudDataSourceCollection::instance();
    if ( !collection || !collection->sumoConnector() ) return;

    // Sign in first when needed. The dialog has nothing to show without a token.
    if ( !collection->sumoConnector()->isGranted() ) collection->sumoConnector()->requestTokenWithCancelButton();
    if ( !collection->sumoConnector()->isGranted() ) return;

    // Starts the cloud API server if it is not running, and opens the dialog once it answers.
    RimCloudDataSourceCollection::manageEnsemblesWhenServerResponds();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicSumoEnsembleManagementFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Manage SUMO Ensembles..." + RiaDefines::betaFeaturePostfix() );
    actionToSetup->setIcon( QIcon( ":/SummaryEnsemble.svg" ) );
    actionToSetup->setToolTip( "Signs in to SUMO and starts the cloud API server when needed" );
    actionToSetup->setStatusTip( "Signs in to SUMO and starts the cloud API server when needed" );
}
