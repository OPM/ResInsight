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
    return collection && collection->sumoConnector() && collection->sumoConnector()->isGranted();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicSumoEnsembleManagementFeature::onActionTriggered( bool isChecked )
{
    if ( auto* collection = RimCloudDataSourceCollection::instance() ) collection->manageEnsemblesInDialog();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicSumoEnsembleManagementFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Manage SUMO Ensembles..." + RiaDefines::betaFeaturePostfix() );
    actionToSetup->setIcon( QIcon( ":/SummaryEnsemble.svg" ) );
    actionToSetup->setToolTip( "Requires being signed in to SUMO" );
    actionToSetup->setStatusTip( "Requires being signed in to SUMO" );
}
