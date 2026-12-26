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
#include "RimWorkflowCollection.h"

#include "RimWorkflowFiles.h"
#include "RimWorkflowInstalledCollection.h"
#include "RimWorkflowTaskCatalog.h"

#include "RiaLogging.h"
#include "RiaPreferencesSystem.h"

#include "cafCmdFeatureMenuBuilder.h"
#include "cafPdmUiTreeOrdering.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>

#include <algorithm>
#include <functional>
#include <set>

CAF_PDM_SOURCE_INIT( RimWorkflowCollection, "WorkflowCollection" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowCollection::RimWorkflowCollection()
{
    CAF_PDM_InitObject( "Workflows", ":/Folder.png" );
    CAF_PDM_InitFieldNoDefault( &m_items, "Workflows", "" );

    CAF_PDM_InitFieldNoDefault( &m_installed, "Installed", "" );
    m_installed = new RimWorkflowInstalledCollection;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowCollection::~RimWorkflowCollection() = default;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowCollection::discoveryDirectory()
{
    return QDir::homePath() + "/.taskmaestro/workflows";
}

//--------------------------------------------------------------------------------------------------
/// Reload the task catalog, the workflow folders and the installed workflows. Workflows that
/// have never been saved are kept. This runs the Python helper, so it is not done in the
/// constructor: projects are also created in console mode and by code generation.
//--------------------------------------------------------------------------------------------------
void RimWorkflowCollection::rescanWorkflows()
{
    for ( RimWorkflow* workflow : items() )
    {
        if ( workflow->source() != RimWorkflow::Source::Unsaved ) deleteItem( workflow );
    }
    m_installed->deleteAllItems();

    if ( !RiaPreferencesSystem::current()->isFeatureEnabled( "workflows" ) ) return;

    RimWorkflowTaskCatalog::invalidate();
    const RimWorkflowTaskCatalog& catalog = RimWorkflowTaskCatalog::instance();
    if ( !catalog.isValid() ) RiaLogging::warning( QString( "Workflow task catalog: %1" ).arg( catalog.loadError() ).toStdString() );
    for ( const QString& pluginError : catalog.pluginErrors() )
        RiaLogging::warning( QString( "Workflow plugin: %1" ).arg( pluginError ).toStdString() );

    QDir dir( discoveryDirectory() );
    if ( dir.exists() )
    {
        const QFileInfoList entries = dir.entryInfoList( QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name );
        for ( const QFileInfo& entry : entries )
        {
            if ( !QFileInfo( entry.absoluteFilePath() + "/workflow.yaml" ).isFile() ) continue;

            auto* workflow = new RimWorkflow;
            workflow->setWorkflowDirectory( entry.absoluteFilePath() );
            workflow->loadFromDirectory();
            addItem( workflow );
        }
    }

    for ( const QJsonValue& entry : catalog.registeredWorkflows() )
    {
        auto* workflow = new RimWorkflow;
        workflow->loadFromRegistered( entry.toObject() );
        m_installed->addItem( workflow );
    }

    uiCapability()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowCollection::hasUnsavedChanges() const
{
    for ( RimWorkflow* workflow : items() )
    {
        if ( workflow->isEditable() && workflow->isDirty() ) return true;
    }
    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflow*> RimWorkflowCollection::allWorkflows() const
{
    std::vector<RimWorkflow*> workflows = items();
    for ( RimWorkflow* workflow : m_installed->items() )
        workflows.push_back( workflow );
    return workflows;
}

//--------------------------------------------------------------------------------------------------
/// The workflows registered by installed packages. They are listed in the workflow editor.
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflow*> RimWorkflowCollection::installedWorkflows() const
{
    return m_installed->items();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflow* RimWorkflowCollection::findWorkflowByDirectory( const QString& directory ) const
{
    // The same folder can be given by a symlink and by its target
    const QString wanted = RimWorkflowFiles::canonicalDirectory( directory );
    for ( RimWorkflow* workflow : items() )
    {
        if ( workflow->workflowDirectory().isEmpty() ) continue;
        if ( RimWorkflowFiles::canonicalDirectory( workflow->workflowDirectory() ) == wanted ) return workflow;
    }
    return nullptr;
}

//--------------------------------------------------------------------------------------------------
/// Load a workflow folder written outside the collection, e.g. by extracting a nested workflow.
/// Returns the workflow already showing the folder, if any.
//--------------------------------------------------------------------------------------------------
RimWorkflow* RimWorkflowCollection::addWorkflowFromDirectory( const QString& directory )
{
    if ( RimWorkflow* existing = findWorkflowByDirectory( directory ) ) return existing;

    auto* workflow = new RimWorkflow;
    workflow->setWorkflowDirectory( QDir( directory ).absolutePath() );
    workflow->loadFromDirectory();
    addItem( workflow );
    uiCapability()->updateConnectedEditors();
    return workflow;
}

//--------------------------------------------------------------------------------------------------
/// Give the nested tasks running `innerWorkflow` the ports of its saved version. `firstSave` tells
/// that its folder had no workflow before the save.
//--------------------------------------------------------------------------------------------------
void RimWorkflowCollection::refreshNestedTaskTypes( const RimWorkflow* innerWorkflow, bool firstSave )
{
    if ( !innerWorkflow || innerWorkflow->workflowDirectory().isEmpty() ) return;
    for ( RimWorkflow* workflow : items() )
    {
        if ( workflow != innerWorkflow ) workflow->refreshNestedTaskTypes( innerWorkflow->workflowDirectory(), firstSave );
    }
}

//--------------------------------------------------------------------------------------------------
/// The workflows that nested tasks of `outerWorkflow` run, at any depth, with changes that are not in
/// the files a run reads. A workflow comes after the workflows it runs.
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflow*> RimWorkflowCollection::unsavedInnerWorkflows( const RimWorkflow* outerWorkflow ) const
{
    std::vector<RimWorkflow*>    unsaved;
    std::set<const RimWorkflow*> visited;

    std::function<void( const RimWorkflow* )> visit = [&]( const RimWorkflow* outer )
    {
        if ( !outer || !visited.insert( outer ).second ) return;
        for ( const auto& node : outer->definition().nodes )
        {
            const QString directory = outer->innerWorkflowDirectory( node.name );
            if ( directory.isEmpty() ) continue;
            RimWorkflow* inner = findWorkflowByDirectory( directory );
            if ( !inner ) continue;
            visit( inner );

            // Values only matter when the nested task reads the input.yaml that a save writes
            const QFileInfo input( node.nested->workflowInput );
            const bool      usesValues = input.fileName() == "input.yaml" && input.path() == QFileInfo( node.nested->workflow ).path();
            const bool      changed    = inner->isDirty() || ( usesValues && inner->hasUnsavedInputValues() );
            if ( inner == outerWorkflow || !inner->isEditable() || !changed ) continue;
            if ( std::ranges::find( unsaved, inner ) == unsaved.end() ) unsaved.push_back( inner );
        }
    };
    visit( outerWorkflow );
    return unsaved;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowCollection::appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const
{
    menuBuilder << "RicNewWorkflowFeature";
    menuBuilder << "RicRescanWorkflowsFeature";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowCollection::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName )
{
    for ( RimWorkflow* workflow : items() )
        uiTreeOrdering.add( workflow );
    uiTreeOrdering.skipRemainingChildren( true );
}
