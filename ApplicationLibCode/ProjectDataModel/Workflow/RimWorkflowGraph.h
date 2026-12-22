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

#include "RimWorkflowConfigField.h"
#include "RimWorkflowDefinition.h"

#include <QMap>

struct RimWorkflowPort;

struct RimWorkflowGraphPort
{
    QString                            name;
    QString                            typeName;
    QString                            iconResource;
    QString                            description;
    bool                               required      = false;
    bool                               configurable  = false;
    bool                               configured    = false;
    bool                               covered       = false;
    bool                               wired         = false;
    bool                               firstOf       = false;
    bool                               mapOver       = false;
    bool                               workflowInput = false; // Unconnected object that comes from the workflow input
    RimWorkflowDefinitionEdge::Collect collect       = RimWorkflowDefinitionEdge::Collect::None;
};

struct RimWorkflowGraphEdge
{
    QString                            from;
    QString                            to;
    QString                            input;
    QString                            output;
    RimWorkflowDefinitionEdge::Collect collect = RimWorkflowDefinitionEdge::Collect::None;
    QString                            label;
    bool                               flattened = false;
    bool                               control   = false;
};

struct RimWorkflowGraphTask
{
    RimWorkflowTaskConfig             config;
    QString                           displayName;
    QString                           taskName;
    QStringList                       inputs;
    QStringList                       outputs;
    QMap<QString, QString>            inputTypes;
    QMap<QString, QString>            outputTypes;
    QMap<QString, QString>            inputIcons;
    QMap<QString, QString>            outputIcons;
    std::vector<RimWorkflowGraphPort> inputPorts;
    std::vector<RimWorkflowGraphPort> outputPorts;
    std::optional<RimWorkflowTaskMap> map;
    QString                           mapType;
    std::optional<QString>            nestedFile;
    std::optional<bool>               knownType;
    bool                              acceptsInput = false;
    bool                              wholeInput   = false;
    bool                              isResult     = false;
    bool                              isSwitch     = false;
    QJsonArray                        branches;
    std::optional<QString>            when;
    QString                           whenLabel;
    std::vector<RimWorkflowIssue>     issues;
    void                              setPortMetadata( const std::vector<RimWorkflowPort>& in, const std::vector<RimWorkflowPort>& out );
};

// A derived snapshot. Described tasks lack the editing metadata of definition-backed tasks.
struct RimWorkflowGraph
{
    enum class Source
    {
        Empty,
        Definition,
        Describe
    };
    Source                            source = Source::Empty;
    QString                           name;
    QString                           displayName;
    QString                           description;
    QString                           resultTask;
    std::optional<bool>               editable;
    std::vector<RimWorkflowGraphTask> tasks;
    std::vector<RimWorkflowGraphEdge> edges;
    std::vector<RimWorkflowIssue>     issues;

    static RimWorkflowGraph
        fromDefinition( const RimWorkflowDefinition& definition, bool editMode, const std::vector<RimWorkflowIssue>& extraIssues = {} );
    static RimWorkflowGraph            fromDescribe( const QJsonObject& describe );
    static RimWorkflowGraph            fromJson( const QJsonObject& json );
    QJsonObject                        toJson() const;
    void                               markNested( const QMap<QString, QJsonObject>& entries, const QJsonObject& describe );
    std::vector<RimWorkflowTaskConfig> taskConfigs() const;
};

std::vector<RimWorkflowIssue> workflowIssuesFromJson( const QJsonArray& issues );
