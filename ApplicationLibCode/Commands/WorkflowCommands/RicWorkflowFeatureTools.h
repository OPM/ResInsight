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

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <vector>

class RimWorkflow;
class RimWorkflowJob;
class RiuWorkflowEditorWidget;

//==================================================================================================
/// Shared code of the workflow commands and the workflow editor toolbar
//==================================================================================================
namespace RicWorkflowFeatureTools
{
// The workflow of the selected tree item, else the workflow shown in the editor
RimWorkflow*             selectedWorkflow();
RimWorkflow*             displayedWorkflow();
RiuWorkflowEditorWidget* workflowEditor();

RimWorkflow* newWorkflow( const QString& title = "New Workflow", const QString& defaultName = "new_workflow", bool select = true );
RimWorkflow* duplicateAsEditable( RimWorkflow* workflow );
bool         saveWorkflow( RimWorkflow* workflow );
bool         saveWorkflowAs( RimWorkflow* workflow );
bool         renameWorkflow( RimWorkflow* workflow );
bool         deleteWorkflow( RimWorkflow* workflow );
bool         rescanWorkflows();

// Nested workflows
std::vector<RimWorkflow*> nestableWorkflows( const RimWorkflow* outer );
bool                      extractNestedWorkflow( RimWorkflow* outer, const QStringList& tasks, QString* addedName = nullptr );
bool                      saveBeforeNesting( const QString& innerDirectory );
RimWorkflow*              workflowInDirectory( const QString& directory );
void                      selectWorkflow( RimWorkflow* workflow );

void runJob( RimWorkflowJob* job );
void cancelJob( RimWorkflowJob* job );

void showError( const QString& title, const QString& message );
} // namespace RicWorkflowFeatureTools
