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

#include "cafPdmPointer.h"

#include <QWidget>

#include <vector>

class QListWidget;
class QListWidgetItem;
class QPoint;
class RimWorkflow;

//==================================================================================================
/// The workflows registered by installed packages. A double-click shows the workflow in the
/// editor, the context menu makes an editable copy.
//==================================================================================================
class RiuWorkflowInstalledList : public QWidget
{
    Q_OBJECT

public:
    explicit RiuWorkflowInstalledList( QWidget* parent = nullptr );

    void reload();

signals:
    void workflowActivated( RimWorkflow* workflow );

private:
    RimWorkflow* workflowOf( const QListWidgetItem* item ) const;
    void         showContextMenu( const QPoint& pos );

private:
    QListWidget*                              m_listWidget;
    std::vector<caf::PdmPointer<RimWorkflow>> m_workflows;
};
