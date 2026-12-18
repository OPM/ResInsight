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
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
//  at <http://www.gnu.org/licenses/gpl.html> for more details.
//
/////////////////////////////////////////////////////////////////////////////////

#include "RiuWorkflowInstalledList.h"

#include "WorkflowCommands/RicWorkflowFeatureTools.h"

#include "RimProject.h"
#include "Workflow/RimWorkflow.h"
#include "Workflow/RimWorkflowCollection.h"

#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QVBoxLayout>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuWorkflowInstalledList::RiuWorkflowInstalledList( QWidget* parent )
    : QWidget( parent )
{
    auto* layout = new QVBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->setSpacing( 2 );

    auto* label = new QLabel( "Installed Workflows", this );
    label->setContentsMargins( 4, 0, 4, 0 );
    layout->addWidget( label );

    m_listWidget = new QListWidget( this );
    m_listWidget->setContextMenuPolicy( Qt::CustomContextMenu );
    m_listWidget->setToolTip(
        "Workflows of installed packages. Double-click to show a workflow; right-click to duplicate it as an editable workflow." );
    layout->addWidget( m_listWidget, 1 );

    connect( m_listWidget,
             &QListWidget::itemDoubleClicked,
             this,
             [this]( QListWidgetItem* item )
             {
                 if ( auto* workflow = workflowOf( item ) ) emit workflowActivated( workflow );
             } );
    connect( m_listWidget, &QListWidget::customContextMenuRequested, this, &RiuWorkflowInstalledList::showContextMenu );

    reload();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuWorkflowInstalledList::reload()
{
    m_listWidget->clear();
    m_workflows.clear();

    RimProject* project = RimProject::current();
    if ( !project || !project->workflowCollection() ) return;

    for ( RimWorkflow* workflow : project->workflowCollection()->installedWorkflows() )
    {
        auto* item = new QListWidgetItem( QIcon( ":/codicons/type-hierarchy-sub.svg" ), workflow->displayName(), m_listWidget );
        item->setData( Qt::UserRole, static_cast<int>( m_workflows.size() ) );
        item->setToolTip( workflow->registeredId() );
        m_workflows.push_back( workflow );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflow* RiuWorkflowInstalledList::workflowOf( const QListWidgetItem* item ) const
{
    if ( !item ) return nullptr;

    const size_t index = item->data( Qt::UserRole ).toInt();
    return index < m_workflows.size() ? m_workflows[index].p() : nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuWorkflowInstalledList::showContextMenu( const QPoint& pos )
{
    RimWorkflow* workflow = workflowOf( m_listWidget->itemAt( pos ) );
    if ( !workflow ) return;

    QMenu menu( this );
    menu.addAction( "Show", [this, workflow]() { emit workflowActivated( workflow ); } );
    menu.addAction( QIcon( ":/Copy.svg" ),
                    "Duplicate as Editable...",
                    [workflow]() { RicWorkflowFeatureTools::duplicateAsEditable( workflow ); } );
    menu.exec( m_listWidget->viewport()->mapToGlobal( pos ) );
}
