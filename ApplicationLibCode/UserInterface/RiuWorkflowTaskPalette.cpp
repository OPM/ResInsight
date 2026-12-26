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

#include "RiuWorkflowTaskPalette.h"

#include "RiuWorkflowGraphView.h"

#include "Workflow/RimWorkflowPortCompatibility.h"
#include "Workflow/RimWorkflowTaskCatalog.h"

#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
constexpr int taskIdRole            = Qt::UserRole + 1;
constexpr int searchTextRole        = Qt::UserRole + 2;
constexpr int workflowDirectoryRole = Qt::UserRole + 3;
constexpr int createWorkflowRole    = Qt::UserRole + 4;

//==================================================================================================
/// Puts the task id under the workflow task mime type when a task is dragged, and the folder under
/// the workflow folder mime type when a workflow is dragged
//==================================================================================================
class TaskModel : public QStandardItemModel
{
public:
    using QStandardItemModel::QStandardItemModel;

    QStringList mimeTypes() const override { return { RiuWorkflowGraphView::taskMimeType, RiuWorkflowGraphView::workflowMimeType }; }

    QMimeData* mimeData( const QModelIndexList& indexes ) const override
    {
        for ( const QModelIndex& index : indexes )
        {
            const QString directory = index.data( workflowDirectoryRole ).toString();
            if ( !directory.isEmpty() )
            {
                auto* data = new QMimeData;
                data->setData( RiuWorkflowGraphView::workflowMimeType, directory.toUtf8() );
                data->setText( directory );
                return data;
            }

            const QString taskId = index.data( taskIdRole ).toString();
            if ( taskId.isEmpty() ) continue;

            auto* data = new QMimeData;
            data->setData( RiuWorkflowGraphView::taskMimeType, taskId.toUtf8() );
            data->setText( taskId );
            return data;
        }
        return nullptr;
    }
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString portSummary( const std::vector<RimWorkflowPort>& ports )
{
    QStringList lines;
    for ( const auto& port : ports )
    {
        QString line = QString( "  %1: %2" ).arg( port.isWhole() ? "(whole)" : port.name, port.typeName );
        if ( !port.required ) line += " (optional)";
        lines << line;
    }
    return lines.isEmpty() ? "  (none)" : lines.join( "\n" );
}

//--------------------------------------------------------------------------------------------------
/// "resinsight.surface.load_regular_surface" is in the group path "resinsight" / "surface"
//--------------------------------------------------------------------------------------------------
QStringList groupPath( const QString& taskId )
{
    const int         dot  = taskId.lastIndexOf( '.' );
    const QStringList path = taskId.left( std::max( 0, dot ) ).split( '.', Qt::SkipEmptyParts );
    return path.isEmpty() ? QStringList{ "Other" } : path;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuWorkflowTaskPalette::RiuWorkflowTaskPalette( QWidget* parent )
    : QWidget( parent )
    , m_filter( new QLineEdit( this ) )
    , m_treeView( new QTreeView( this ) )
    , m_model( new TaskModel( this ) )
    , m_proxyModel( new QSortFilterProxyModel( this ) )
{
    m_filter->setPlaceholderText( "Filter tasks" );
    m_filter->setClearButtonEnabled( true );

    m_proxyModel->setSourceModel( m_model );
    m_proxyModel->setFilterRole( searchTextRole );
    m_proxyModel->setFilterCaseSensitivity( Qt::CaseInsensitive );
    m_proxyModel->setRecursiveFilteringEnabled( true );

    m_treeView->setModel( m_proxyModel );
    m_treeView->setHeaderHidden( true );
    m_treeView->setDragEnabled( true );
    m_treeView->setDragDropMode( QAbstractItemView::DragOnly );
    m_treeView->setEditTriggers( QAbstractItemView::NoEditTriggers );
    m_treeView->setSelectionMode( QAbstractItemView::SingleSelection );

    auto* layout = new QVBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addWidget( new QLabel( "Tasks", this ) );
    layout->addWidget( m_filter );
    layout->addWidget( m_treeView );

    connect( m_filter,
             &QLineEdit::textChanged,
             this,
             [this]( const QString& text )
             {
                 m_proxyModel->setFilterFixedString( text );
                 if ( !text.isEmpty() ) m_treeView->expandAll();
             } );
    connect( m_treeView, &QTreeView::doubleClicked, this, &RiuWorkflowTaskPalette::onDoubleClicked );

    reload();
}

//--------------------------------------------------------------------------------------------------
/// Fill the tree from the task catalog
//--------------------------------------------------------------------------------------------------
void RiuWorkflowTaskPalette::reload()
{
    m_model->clear();
    addWorkflowGroup();

    const RimWorkflowTaskCatalog& catalog = RimWorkflowTaskCatalog::instance();
    if ( !catalog.isValid() )
    {
        auto* item = new QStandardItem( "Task catalog not available" );
        item->setToolTip( catalog.loadError() );
        item->setEnabled( false );
        item->setDragEnabled( false );
        m_model->appendRow( item );
        return;
    }

    QMap<QString, QStandardItem*> groups;
    for ( const auto& task : catalog.tasks() )
    {
        const QString taskId = task.id();
        if ( taskId.isEmpty() ) continue;

        QStandardItem* parent = nullptr;
        QString        path;
        for ( const QString& segment : groupPath( taskId ) )
        {
            path = path.isEmpty() ? segment : path + "." + segment;
            if ( !groups.contains( path ) )
            {
                auto* groupItem = new QStandardItem( QIcon( ":/codicons/folder-library.svg" ), segment );
                groupItem->setData( path, searchTextRole );
                groupItem->setDragEnabled( false );
                groupItem->setSelectable( false );
                if ( parent )
                    parent->appendRow( groupItem );
                else
                    m_model->appendRow( groupItem );
                groups.insert( path, groupItem );
            }
            parent = groups.value( path );
        }

        const QString name        = task.name( taskId.mid( taskId.lastIndexOf( '.' ) + 1 ) );
        const QString displayName = task.displayName();
        const QString description = task.description();

        auto* item = new QStandardItem( QIcon( ":/codicons/symbol-method.svg" ), displayName );
        item->setData( taskId, taskIdRole );
        item->setData( QStringList{ taskId, name, displayName, description }.join( "\n" ), searchTextRole );
        item->setToolTip( QString( "<b>%1</b> (%2)<p>%3</p><pre>Inputs:\n%4\nOutputs:\n%5</pre>" )
                              .arg( displayName.toHtmlEscaped(),
                                    taskId.toHtmlEscaped(),
                                    description.toHtmlEscaped(),
                                    portSummary( RimWorkflowPortCompatibility::inputPorts( task ) ).toHtmlEscaped(),
                                    portSummary( RimWorkflowPortCompatibility::outputPorts( task ) ).toHtmlEscaped() ) );
        item->setDragEnabled( true );
        if ( parent ) parent->appendRow( item );
    }

    m_treeView->expandAll();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuWorkflowTaskPalette::onDoubleClicked( const QModelIndex& index )
{
    if ( index.data( createWorkflowRole ).toBool() )
    {
        emit createNestedWorkflowActivated();
        return;
    }
    const QString directory = index.data( workflowDirectoryRole ).toString();
    if ( !directory.isEmpty() )
    {
        emit workflowActivated( directory );
        return;
    }
    const QString taskId = index.data( taskIdRole ).toString();
    if ( !taskId.isEmpty() ) emit taskActivated( taskId );
}

//--------------------------------------------------------------------------------------------------
/// The workflows that can be added as nested tasks to the shown workflow. Only an editable workflow
/// gets the "Workflows" group.
//--------------------------------------------------------------------------------------------------
void RiuWorkflowTaskPalette::setWorkflows( const std::vector<WorkflowEntry>& workflows, bool editable )
{
    if ( workflows == m_workflows && editable == m_workflowsEditable ) return;
    m_workflows         = workflows;
    m_workflowsEditable = editable;

    for ( int row = 0; row < m_model->rowCount(); ++row )
    {
        if ( m_model->item( row )->data( createWorkflowRole ).isValid() )
        {
            m_model->removeRow( row );
            break;
        }
    }
    addWorkflowGroup();
    m_treeView->expandAll();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuWorkflowTaskPalette::addWorkflowGroup()
{
    if ( !m_workflowsEditable ) return;

    auto* group = new QStandardItem( QIcon( ":/codicons/folder-library.svg" ), "Workflows" );
    group->setData( false, createWorkflowRole );
    group->setData( "workflows nested", searchTextRole );
    group->setDragEnabled( false );
    group->setSelectable( false );
    group->setToolTip( "YAML workflows to run as nested tasks. Drag one onto the graph, or double-click it." );

    auto* create = new QStandardItem( QIcon( ":/Plus.png" ), "Create Nested Workflow..." );
    create->setData( true, createWorkflowRole );
    create->setData( "create new nested workflow", searchTextRole );
    create->setDragEnabled( false );
    create->setToolTip( "Create an empty workflow and add a task running it" );
    group->appendRow( create );

    for ( const auto& workflow : m_workflows )
    {
        auto* item = new QStandardItem( QIcon( ":/codicons/type-hierarchy-sub.svg" ), workflow.name );
        item->setData( workflow.directory, workflowDirectoryRole );
        item->setData( QStringList{ workflow.name, workflow.directory, "workflow nested" }.join( "\n" ), searchTextRole );
        item->setToolTip( workflow.toolTip );
        item->setDragEnabled( true );
        group->appendRow( item );
    }
    m_model->insertRow( 0, group );
}
