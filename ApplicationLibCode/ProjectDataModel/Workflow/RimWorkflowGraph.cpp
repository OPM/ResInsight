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

#include "RimWorkflowGraph.h"

#include "RimWorkflowDefinitionInternal.h"
#include "RimWorkflowPortCompatibility.h"

namespace
{
QJsonObject stringsToJson( const QMap<QString, QString>& values )
{
    QJsonObject json;
    for ( auto it = values.begin(); it != values.end(); ++it )
        json[it.key()] = it.value();
    return json;
}

QMap<QString, QString> stringsFromJson( const QJsonObject& json )
{
    QMap<QString, QString> values;
    for ( auto it = json.begin(); it != json.end(); ++it )
        values.insert( it.key(), it.value().toString() );
    return values;
}

QJsonArray portsToJson( const std::vector<RimWorkflowGraphPort>& ports, bool input )
{
    QJsonArray result;
    for ( const auto& port : ports )
    {
        QJsonObject json{ { "name", port.name },
                          { "type", port.typeName },
                          { "icon", port.iconResource },
                          { "description", port.description },
                          { "wired", port.wired } };
        if ( input )
        {
            json["required"]     = port.required;
            json["configurable"] = port.configurable;
            json["configured"]   = port.configured;
            json["covered"]      = port.covered;
            if ( port.collect != RimWorkflowDefinitionEdge::Collect::None )
                json["collect"] = RimWorkflowDefinitionInternal::collectName( port.collect );
            if ( port.firstOf ) json["first_of"] = true;
            if ( port.mapOver ) json["map_over"] = true;
            if ( port.workflowInput ) json["workflow_input"] = true;
        }
        result.append( json );
    }
    return result;
}

std::vector<RimWorkflowGraphPort> portsFromJson( const QJsonArray& ports )
{
    std::vector<RimWorkflowGraphPort> result;
    for ( const auto& value : ports )
    {
        const auto json    = value.toObject();
        auto&      port    = result.emplace_back();
        port.name          = json.value( "name" ).toString();
        port.typeName      = json.value( "type" ).toString();
        port.iconResource  = json.value( "icon" ).toString();
        port.description   = json.value( "description" ).toString();
        port.required      = json.value( "required" ).toBool();
        port.configurable  = json.value( "configurable" ).toBool();
        port.configured    = json.value( "configured" ).toBool();
        port.covered       = json.value( "covered" ).toBool();
        port.wired         = json.value( "wired" ).toBool();
        port.firstOf       = json.value( "first_of" ).toBool();
        port.mapOver       = json.value( "map_over" ).toBool();
        port.workflowInput = json.value( "workflow_input" ).toBool();
        port.collect       = RimWorkflowDefinitionInternal::collectFromName( json.value( "collect" ).toString() );
    }
    return result;
}

QJsonArray workflowIssuesToJson( const std::vector<RimWorkflowIssue>& issues )
{
    QJsonArray result;
    for ( const auto& issue : issues )
        result.append( RimWorkflowDefinitionInternal::issueToJson( issue ) );
    return result;
}
} // namespace

std::vector<RimWorkflowIssue> workflowIssuesFromJson( const QJsonArray& array )
{
    std::vector<RimWorkflowIssue> issues;
    for ( const auto& value : array )
    {
        const auto json  = value.toObject();
        auto&      issue = issues.emplace_back();
        issue.task       = json.value( "task" ).toString();
        issue.field      = json.value( "field" ).toString();
        if ( json.value( "severity" ) == "warning" ) issue.severity = RimWorkflowIssue::Severity::Warning;
        issue.message = json.value( "message" ).toString();
    }
    return issues;
}

namespace
{
QJsonObject taskToJson( const RimWorkflowGraphTask& task, bool definition )
{
    QJsonArray fields;
    for ( const auto& field : task.config.fields )
        fields.append( field.toJson() );
    QJsonObject json{ { "name", task.config.name },
                      { "display_name", task.displayName },
                      { "inputs", QJsonArray::fromStringList( task.inputs ) },
                      { "outputs", QJsonArray::fromStringList( task.outputs ) },
                      { "config_fields", fields },
                      { "input_types", stringsToJson( task.inputTypes ) },
                      { "output_types", stringsToJson( task.outputTypes ) },
                      { "input_icons", stringsToJson( task.inputIcons ) },
                      { "output_icons", stringsToJson( task.outputIcons ) },
                      { "switch", task.isSwitch },
                      { "branches", task.branches } };
    if ( task.knownType ) json["known_type"] = *task.knownType;
    if ( task.nestedFile ) json["nested_workflow"] = QJsonObject{ { "file", *task.nestedFile } };
    if ( definition || !task.config.description.isEmpty() ) json["description"] = task.config.description;
    if ( !definition ) return json;
    json["task_id"]       = task.config.taskId;
    json["task_name"]     = task.taskName;
    json["accepts_input"] = task.acceptsInput;
    json["whole_input"]   = task.wholeInput;
    json["input_ports"]   = portsToJson( task.inputPorts, true );
    json["output_ports"]  = portsToJson( task.outputPorts, false );
    json["is_result"]     = task.isResult;
    json["map"]           = QJsonValue::Null;
    if ( task.map )
    {
        const auto& map    = *task.map;
        auto        object = RimWorkflowDefinitionInternal::mapToJson( map );
        object["type"]     = task.mapType;
        json["map"]        = object;
    }
    json["when"]       = task.when ? QJsonValue( *task.when ) : QJsonValue::Null;
    json["when_label"] = task.when ? QJsonValue( task.whenLabel ) : QJsonValue::Null;
    json["issues"]     = workflowIssuesToJson( task.issues );
    return json;
}

RimWorkflowGraphTask taskFromJson( const QJsonObject& json )
{
    RimWorkflowGraphTask task;
    task.config.name        = json.value( "name" ).toString();
    task.displayName        = json.value( "display_name" ).toString();
    task.config.taskId      = json.value( "task_id" ).toString();
    task.config.description = json.value( "description" ).toString();
    task.config.fields      = RimWorkflowConfigField::fromJsonArray( json.value( "config_fields" ).toArray() );
    task.taskName           = json.value( "task_name" ).toString();
    for ( const auto& input : json.value( "inputs" ).toArray() )
        task.inputs.append( input.toString() );
    for ( const auto& output : json.value( "outputs" ).toArray() )
        task.outputs.append( output.toString() );
    task.inputTypes   = stringsFromJson( json.value( "input_types" ).toObject() );
    task.outputTypes  = stringsFromJson( json.value( "output_types" ).toObject() );
    task.inputIcons   = stringsFromJson( json.value( "input_icons" ).toObject() );
    task.outputIcons  = stringsFromJson( json.value( "output_icons" ).toObject() );
    task.inputPorts   = portsFromJson( json.value( "input_ports" ).toArray() );
    task.outputPorts  = portsFromJson( json.value( "output_ports" ).toArray() );
    task.acceptsInput = json.value( "accepts_input" ).toBool();
    task.wholeInput   = json.value( "whole_input" ).toBool();
    task.isResult     = json.value( "is_result" ).toBool();
    task.isSwitch     = json.value( "switch" ).toBool();
    task.branches     = json.value( "branches" ).toArray();
    task.issues       = workflowIssuesFromJson( json.value( "issues" ).toArray() );
    if ( json.contains( "known_type" ) ) task.knownType = json.value( "known_type" ).toBool();
    if ( json.value( "nested_workflow" ).isObject() )
        task.nestedFile = json.value( "nested_workflow" ).toObject().value( "file" ).toString();
    if ( json.value( "when" ).isString() ) task.when = json.value( "when" ).toString();
    task.whenLabel = json.value( "when_label" ).toString();
    const auto map = json.value( "map" ).toObject();
    if ( !map.isEmpty() )
    {
        task.map     = RimWorkflowTaskMap{ map.value( "over" ).toString(),
                                       map.value( "key_as" ).toString(),
                                       map.value( "value_as" ).toString(),
                                       map.value( "error_mode" ).toString() };
        task.mapType = map.value( "type" ).toString();
    }
    return task;
}
} // namespace

void RimWorkflowGraphTask::setPortMetadata( const std::vector<RimWorkflowPort>& in, const std::vector<RimWorkflowPort>& out )
{
    for ( const auto& port : in )
    {
        inputTypes[port.name] = port.typeName;
        if ( !port.iconResource.isEmpty() ) inputIcons[port.name] = port.iconResource;
    }
    for ( const auto& port : out )
    {
        outputTypes[port.name] = port.typeName;
        if ( !port.iconResource.isEmpty() ) outputIcons[port.name] = port.iconResource;
    }
}

std::vector<RimWorkflowTaskConfig> RimWorkflowGraph::taskConfigs() const
{
    std::vector<RimWorkflowTaskConfig> configs;
    configs.reserve( tasks.size() );
    for ( const auto& task : tasks )
        configs.push_back( task.config );
    return configs;
}

QJsonObject RimWorkflowGraph::toJson() const
{
    if ( source == Source::Empty ) return {};
    QJsonArray taskArray;
    for ( const auto& task : tasks )
        taskArray.append( taskToJson( task, source == Source::Definition ) );
    QJsonArray edgeArray;
    for ( const auto& edge : edges )
    {
        QJsonObject json{ { "from", edge.from }, { "to", edge.to } };
        if ( !edge.input.isEmpty() ) json["input"] = edge.input;
        if ( !edge.output.isEmpty() ) json["output"] = edge.output;
        const bool collected = edge.collect != RimWorkflowDefinitionEdge::Collect::None;
        if ( collected ) json["collect"] = RimWorkflowDefinitionInternal::collectName( edge.collect );
        if ( edge.flattened ) json["flatten"] = true;
        if ( edge.control ) json["kind"] = "when";
        if ( edge.control || collected ) json["label"] = edge.label;
        edgeArray.append( json );
    }
    QJsonObject json{ { "name", name },
                      { "display_name", displayName },
                      { "description", description },
                      { "tasks", taskArray },
                      { "edges", edgeArray } };
    if ( editable ) json["editable"] = *editable;
    if ( source == Source::Definition )
    {
        json["result_task"] = resultTask;
        json["issues"]      = workflowIssuesToJson( issues );
    }
    return json;
}

RimWorkflowGraph RimWorkflowGraph::fromJson( const QJsonObject& json )
{
    RimWorkflowGraph graph;
    if ( json.isEmpty() ) return graph;
    graph.source      = json.contains( "result_task" ) ? Source::Definition : Source::Describe;
    graph.name        = json.value( "name" ).toString();
    graph.displayName = json.value( "display_name" ).toString();
    graph.description = json.value( "description" ).toString();
    graph.resultTask  = json.value( "result_task" ).toString();
    if ( json.contains( "editable" ) ) graph.editable = json.value( "editable" ).toBool();
    graph.issues = workflowIssuesFromJson( json.value( "issues" ).toArray() );
    for ( const auto& task : json.value( "tasks" ).toArray() )
        graph.tasks.push_back( taskFromJson( task.toObject() ) );
    for ( const auto& value : json.value( "edges" ).toArray() )
    {
        const auto object = value.toObject();
        auto&      edge   = graph.edges.emplace_back();
        edge.from         = object.value( "from" ).toString();
        edge.to           = object.value( "to" ).toString();
        edge.input        = object.value( "input" ).toString();
        edge.output       = object.value( "output" ).toString();
        edge.label        = object.value( "label" ).toString();
        edge.collect      = RimWorkflowDefinitionInternal::collectFromName( object.value( "collect" ).toString() );
        edge.control      = object.value( "kind" ) == "when";
        edge.flattened    = object.value( "flatten" ).toBool();
    }
    return graph;
}
