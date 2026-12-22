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

#pragma once

#include "RiuWorkflowGraphLayout.h"

#include <QGraphicsView>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QPointF>
#include <QTransform>

#include <expected>
#include <functional>
#include <optional>
#include <vector>

class QGraphicsScene;
struct RimWorkflowGraph;
struct RimWorkflowIssue;
class QGraphicsPathItem;
class QGraphicsTextItem;

namespace RiuWorkflowGraphViewItems
{
class GraphNode;
class PortItem;
} // namespace RiuWorkflowGraphViewItems

//==================================================================================================
/// Node graph of a workflow. Shows run states of a job and, in edit mode, lets the user connect
/// ports by dragging, select and delete tasks and connections, and drop tasks from the palette.
/// The view never changes the workflow itself; it emits requests handled by the editor widget.
//==================================================================================================
class RiuWorkflowGraphView : public QGraphicsView
{
    Q_OBJECT

public:
    enum class ViewportPolicy
    {
        Fit,
        Keep,
        Rescale // Keep the arrangement of the tasks, scaled with the text size, and the zoom and the task at the centre of the view
    };

    struct ItemRef
    {
        enum class Kind
        {
            None,
            Task,
            Edge,
            Condition // The run condition of `to`, a control edge from `from`
        };

        Kind    kind = Kind::None;
        QString task;
        QString from;
        QString output;
        QString to;
        QString input;

        static ItemRef forTask( const QString& taskName );
        static ItemRef forEdge( const QString& from, const QString& output, const QString& to, const QString& input );
        static ItemRef forCondition( const QString& from, const QString& to );
    };

    // Where the user has placed the tasks, the zoom and scroll position and the selection, kept
    // while another workflow is shown
    struct ViewState
    {
        QMap<QString, QPointF> positions;
        QTransform             transform;
        QPointF                center;
        bool                   fit = true;
        QString                selectedTask;
    };

    // Returns why a connection is not possible. Fields are empty for the whole input or output.
    using ConnectionValidator =
        std::function<std::expected<void, QString>( const QString& from, const QString& output, const QString& to, const QString& input )>;

    static constexpr const char* taskMimeType     = "application/x-resinsight-workflow-task";
    static constexpr const char* workflowMimeType = "application/x-resinsight-workflow-folder";

    explicit RiuWorkflowGraphView( QWidget* parent = nullptr );
    ~RiuWorkflowGraphView() override;

    void showGraph( const QJsonObject& graph, const QString& error, ViewportPolicy policy = ViewportPolicy::Fit );
    void showEditorGraph( const RimWorkflowGraph& graph, const QString& error, ViewportPolicy policy );
    void fitGraph();

    ViewState viewState();
    void      setViewState( const ViewState& state );

    void setEditable( bool editable );
    bool isEditable() const;
    void setInlineConfigValues( bool inlineValues );
    bool inlineConfigValues() const;
    void setHiddenTasks( const QStringList& taskNames );
    void setCollapsedTasks( const QStringList& taskNames );
    void setConnectionValidator( const ConnectionValidator& validator );
    void setTaskIssues( const QString& taskName, const QJsonArray& issues );
    void setEditorIssues( const QString& taskName, const std::vector<RimWorkflowIssue>& issues );

    static constexpr double minTextScale = 0.5;
    static constexpr double maxTextScale = 5.0;
    void                    setTextScale( double scale );
    double                  textScale() const;

    void                                setOrientation( RiuWorkflowGraphLayout::Orientation orientation );
    RiuWorkflowGraphLayout::Orientation orientation() const;

    void                   setPendingNodePosition( const QString& taskName, const QPointF& scenePos );
    std::optional<QPointF> taskPosition( const QString& taskName ) const;
    void                   renameNodePosition( const QString& oldName, const QString& newName );
    void                   selectTask( const QString& taskName );
    ItemRef                selectedItem() const;
    QStringList            selectedTasks() const;

    void setTaskInputValue( const QString& taskName, const QString& fieldName, const QString& value );
    void resetTaskStates();
    void setTaskState( const QString& taskName, const QString& state, const QString& error = {} );
    void setTaskItemState( const QString& taskName, const QString& item, const QString& state, const QString& error = {} );
    void setRunStatus( const QString& status );

signals:
    void nodeSelected( const QString& taskName );
    void connectRequested( const QString& from, const QString& outputField, const QString& to, const QString& inputField );
    void deleteRequested( const RiuWorkflowGraphView::ItemRef& item );
    void renameRequested( const QString& taskName );
    void addTaskRequested( const QString& taskId, const QPointF& scenePos );
    void addNestedWorkflowRequested( const QString& directory, const QPointF& scenePos );
    void collapseToggled( const QString& taskName );
    void openNestedRequested( const QString& taskName );
    void contextMenuRequested( const RiuWorkflowGraphView::ItemRef& item, const QPoint& globalPos, const QPointF& scenePos );

protected:
    void resizeEvent( QResizeEvent* event ) override;
    void mousePressEvent( QMouseEvent* event ) override;
    void mouseDoubleClickEvent( QMouseEvent* event ) override;
    void mouseMoveEvent( QMouseEvent* event ) override;
    void mouseReleaseEvent( QMouseEvent* event ) override;
    void wheelEvent( QWheelEvent* event ) override;
    void keyPressEvent( QKeyEvent* event ) override;
    void contextMenuEvent( QContextMenuEvent* event ) override;
    void dragEnterEvent( QDragEnterEvent* event ) override;
    void dragMoveEvent( QDragMoveEvent* event ) override;
    void dropEvent( QDropEvent* event ) override;

private:
    void   onSelectionChanged();
    void   updateConnectionHighlight();
    void   rememberPositions();
    void   placeLabelsAboveGraph();
    void   scalePositions( double oldTextScale );
    double boxWidthFactor() const;

    RiuWorkflowGraphViewItems::PortItem* portAt( const QPoint& viewPos ) const;
    ItemRef                              itemRefAt( const QPoint& viewPos ) const;
    void                                 startConnectionDrag( RiuWorkflowGraphViewItems::PortItem* port );
    void                                 updateConnectionDrag( const QPointF& scenePos );
    void                                 finishConnectionDrag( bool connect );

private:
    QGraphicsScene*     m_scene;
    QGraphicsTextItem*  m_runStatusLabel     = nullptr;
    QGraphicsTextItem*  m_hiddenTasksLabel   = nullptr;
    bool                m_fitOnResize        = true;
    bool                m_editable           = false;
    bool                m_inlineConfigValues = true;
    bool                m_rebuilding         = false;
    double              m_textScale          = 1.0;
    double              m_shownTextScale     = 1.0; // The text scale of the tasks in the scene
    ConnectionValidator m_validator;
    QString             m_lastSelectedTask;
    QStringList         m_hiddenTasks;
    QStringList         m_collapsedTasks;

    RiuWorkflowGraphLayout::Orientation m_orientation = RiuWorkflowGraphLayout::Orientation::Horizontal;

    QMap<QString, RiuWorkflowGraphViewItems::GraphNode*> m_taskNodes;
    QMap<QString, RiuWorkflowGraphViewItems::GraphNode*> m_configNodes;
    QMap<QString, QPointF>                               m_positions;
    QMap<QString, QPointF>                               m_pendingPositions;
    std::optional<std::pair<QTransform, QPointF>>        m_restoredViewport;

    RiuWorkflowGraphViewItems::PortItem*                m_dragPort   = nullptr;
    RiuWorkflowGraphViewItems::PortItem*                m_dragTarget = nullptr;
    QGraphicsPathItem*                                  m_dragPath   = nullptr;
    QMap<RiuWorkflowGraphViewItems::PortItem*, QString> m_dragInvalidReasons;
};
