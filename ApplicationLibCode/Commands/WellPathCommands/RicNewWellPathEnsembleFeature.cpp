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

#include "RicNewWellPathEnsembleFeature.h"

#include "RiaColorTables.h"

#include "RimProject.h"
#include "RimReservoirGridEnsemble.h"
#include "RimWellPathCollection.h"
#include "RimWellPathEnsemble.h"
#include "RimWellPathGeometryDef.h"

#include "Riu3DMainWindowTools.h"

#include "cafSelectionManager.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicNewWellPathEnsembleFeature, "RicNewWellPathEnsembleFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicNewWellPathEnsembleFeature::isCommandEnabled() const
{
    return caf::SelectionManager::instance()->selectedItemOfType<RimWellPathCollection>() != nullptr ||
           caf::SelectionManager::instance()->selectedItemOfType<RimReservoirGridEnsemble>() != nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicNewWellPathEnsembleFeature::onActionTriggered( bool isChecked )
{
    auto wellPathCollection = RimWellPathCollection::instance();
    if ( !wellPathCollection ) return;

    auto wellPath = new RimWellPathEnsemble();
    if ( auto gridEnsemble = caf::SelectionManager::instance()->selectedItemOfType<RimReservoirGridEnsemble>() )
    {
        wellPath->setGridEnsemble( gridEnsemble );
    }
    wellPath->setDefaults();

    const size_t modelledWellPathCount = wellPathCollection->modelledWellPathCount();
    wellPath->setName( "Well-" + QString::number( modelledWellPathCount + 1 ) );
    wellPath->setWellPathColor( RiaColorTables::editableWellPathsPaletteColors().cycledColor3f( modelledWellPathCount ) );

    wellPathCollection->addWellPaths( { wellPath } );
    wellPathCollection->uiCapability()->updateConnectedEditors();

    wellPath->geometryDefinition()->enableTargetPointPicking( true );

    RimProject::current()->scheduleCreateDisplayModelAndRedrawAllViews();

    Riu3DMainWindowTools::selectAsCurrentItem( wellPath->geometryDefinition() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicNewWellPathEnsembleFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Create Well Path Ensemble" );
    actionToSetup->setIcon( QIcon( ":/EditableWell.png" ) );
}
