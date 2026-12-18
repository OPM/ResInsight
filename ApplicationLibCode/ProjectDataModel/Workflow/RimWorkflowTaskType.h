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

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

// Read-only descriptor backed by the original helper record to retain plugin-specific metadata.
class RimWorkflowTaskType
{
public:
    RimWorkflowTaskType() = default;
    explicit RimWorkflowTaskType( const QJsonObject& descriptor );

    bool operator==( const RimWorkflowTaskType& other ) const = default;

    bool                isEmpty() const;
    QString             id() const;
    QString             name( const QString& fallback = {} ) const;
    QString             displayName() const;
    QString             explicitDisplayName() const;
    QString             pythonType() const;
    QString             description() const;
    QJsonObject         inputSchema() const;
    QJsonObject         outputSchema() const;
    RimWorkflowTaskType withSchemas( const QJsonObject& input, const QJsonObject& output ) const;
    bool                isSwitch() const;
    QJsonArray          switchBranches() const;
    QJsonObject         json() const;

    static const QString branchField;

    static QString resolveDisplayName( const QString& displayName, const QString& identifier );

private:
    QString nameOrId() const;

private:
    QJsonObject m_descriptor;
};
