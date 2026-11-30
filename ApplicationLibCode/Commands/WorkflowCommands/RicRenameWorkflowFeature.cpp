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

#include "RicRenameWorkflowFeature.h"

#include "RicWorkflowFeatureTools.h"
#include "Workflow/RimWorkflow.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicRenameWorkflowFeature, "RicRenameWorkflowFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicRenameWorkflowFeature::isCommandEnabled() const
{
    auto* workflow = RicWorkflowFeatureTools::selectedWorkflow();
    return workflow && workflow->isEditable() && !workflow->isLocked() && !workflow->parentWorkflow();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicRenameWorkflowFeature::onActionTriggered( bool isChecked )
{
    RicWorkflowFeatureTools::renameWorkflow( RicWorkflowFeatureTools::selectedWorkflow() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicRenameWorkflowFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Rename Workflow..." );
    actionToSetup->setIcon( QIcon( ":/edit.svg" ) );
}
