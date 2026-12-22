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

#include "RimWorkflowDefinitionTools.h"

#include "RimWorkflowDefinitionInternal.h"
#include "RimWorkflowTaskType.h"

namespace RimWorkflowDefinitionInternal
{
QStringList stringList( const QJsonValue& value )
{
    QStringList result;
    for ( const QJsonValue& item : value.toArray() )
    {
        if ( item.isString() ) result.append( item.toString() );
    }
    return result;
}

QJsonObject mapToJson( const RimWorkflowTaskMap& map )
{
    return QJsonObject{ { "over", map.over }, { "key_as", map.keyAs }, { "value_as", map.valueAs }, { "error_mode", map.errorMode } };
}

QString collectName( RimWorkflowDefinitionEdge::Collect collect )
{
    switch ( collect )
    {
        case RimWorkflowDefinitionEdge::Collect::List:
            return "list";
        case RimWorkflowDefinitionEdge::Collect::Dict:
            return "dict";
        case RimWorkflowDefinitionEdge::Collect::FirstOf:
            return "first_of";
        default:
            return {};
    }
}

RimWorkflowDefinitionEdge::Collect collectFromName( const QString& name )
{
    using Collect = RimWorkflowDefinitionEdge::Collect;
    if ( name == "list" ) return Collect::List;
    if ( name == "dict" ) return Collect::Dict;
    if ( name == "first_of" ) return Collect::FirstOf;
    return Collect::None;
}

QJsonObject issueToJson( const RimWorkflowIssue& issue )
{
    return QJsonObject{ { "task", issue.task },
                        { "field", issue.field },
                        { "severity", issue.severity == RimWorkflowIssue::Severity::Error ? "error" : "warning" },
                        { "message", issue.message } };
}

// Tasks of a registered workflow that wrap a whole workflow (`Workflow.as_task()`)
QStringList nestedWrapperTasks( const QJsonObject& describe )
{
    QStringList wrappers;
    for ( const auto& value : describe.value( "tasks" ).toArray() )
    {
        const RimWorkflowTaskType task( value.toObject() );
        if ( task.pythonType().startsWith( "taskmaestro.workflow_task.WorkflowTask_" ) ) wrappers.append( task.name() );
    }
    return wrappers;
}
} // namespace RimWorkflowDefinitionInternal

namespace
{
using RimWorkflowDefinitionInternal::collectName;
using RimWorkflowDefinitionInternal::mapToJson;
using RimWorkflowDefinitionInternal::stringList;

const QString explicitConfigKey = "x_ri_explicit_config_fields";

QJsonValue nullIfEmpty( const QString& text )
{
    return text.isEmpty() ? QJsonValue( QJsonValue::Null ) : QJsonValue( text );
}

QJsonArray asArray( const QJsonValue& value )
{
    return value.isArray() ? value.toArray() : QJsonArray{ value };
}

std::optional<RimWorkflowTaskGuard> guardFromJson( const QJsonValue& value )
{
    if ( !value.isObject() ) return std::nullopt;
    const QJsonObject json = value.toObject();

    using Op = RimWorkflowTaskGuard::Op;
    RimWorkflowTaskGuard guard;
    if ( json.contains( "switch" ) )
    {
        guard.source = json.value( "switch" ).toString();
        if ( json.value( "otherwise" ).toBool() )
        {
            guard.op = Op::Otherwise;
            return guard;
        }
        guard.op         = Op::Case;
        guard.caseAsList = json.value( "case" ).isArray();
        // Without a case there are no branches, which validation reports
        if ( json.contains( "case" ) ) guard.values = asArray( json.value( "case" ) );
        return guard;
    }

    const QJsonValue ref = json.value( "ref" );
    if ( ref.isArray() )
    {
        const QJsonArray items = ref.toArray();
        guard.source           = items.at( 0 ).toString();
        guard.field            = items.at( 1 ).toString();
        guard.malformedRef     = items.size() != 2;
    }
    else
    {
        guard.source = ref.toString();
    }
    if ( json.contains( "truthy" ) )
    {
        guard.op = json.value( "truthy" ).toBool() ? Op::Truthy : Op::Falsy;
    }
    else if ( json.contains( "in" ) )
    {
        guard.op     = Op::In;
        guard.values = json.value( "in" ).toArray();
    }
    else
    {
        guard.op     = Op::Equals;
        guard.values = QJsonArray{ json.value( "equals" ) };
    }
    return guard;
}

QJsonObject guardToJson( const RimWorkflowTaskGuard& guard )
{
    using Op = RimWorkflowTaskGuard::Op;
    switch ( guard.op )
    {
        case Op::Otherwise:
            return QJsonObject{ { "switch", guard.source }, { "otherwise", true } };
        case Op::Case:
            return QJsonObject{ { "switch", guard.source },
                                { "case", guard.caseAsList || guard.values.size() != 1 ? QJsonValue( guard.values ) : guard.values.at( 0 ) } };
        default:
            break;
    }

    QJsonObject json{ { "ref", guard.isSwitchBranch() ? QJsonValue( guard.source ) : QJsonValue( QJsonArray{ guard.source, guard.field } ) } };
    if ( guard.op == Op::Truthy || guard.op == Op::Falsy )
        json["truthy"] = guard.op == Op::Truthy;
    else if ( guard.op == Op::In )
        json["in"] = guard.values;
    else
        json["equals"] = guard.values.isEmpty() ? QJsonValue( QJsonValue::Null ) : guard.values.at( 0 );
    return json;
}

RimWorkflowDefinitionNode nodeFromJson( const QJsonObject& json )
{
    RimWorkflowDefinitionNode node;
    node.name                 = json.value( "name" ).toString();
    node.displayName          = json.value( "display_name" ).toString();
    node.taskId               = json.value( "task" ).toString();
    node.configFields         = stringList( json.value( "config_fields" ) );
    node.explicitConfigFields = json.contains( explicitConfigKey ) ? stringList( json.value( explicitConfigKey ) ) : node.configFields;
    if ( json.value( "map" ).isObject() )
    {
        const QJsonObject map = json.value( "map" ).toObject();
        node.map              = RimWorkflowTaskMap{ .over      = map.value( "over" ).toString(),
                                                    .keyAs     = map.value( "key_as" ).toString(),
                                                    .valueAs   = map.value( "value_as" ).toString(),
                                                    .errorMode = map.value( "error_mode" ).toString( "fail_fast" ) };
    }
    node.when = guardFromJson( json.value( "when" ) );
    if ( json.value( "workflow" ).isString() )
        node.nested = RimWorkflowNestedRef{ .workflow      = json.value( "workflow" ).toString(),
                                            .workflowInput = json.value( "workflow_input" ).toString() };
    for ( auto it = json.begin(); it != json.end(); ++it )
    {
        static const QStringList modeled{ "name", "display_name", "task", "config_fields", explicitConfigKey, "map", "when" };
        if ( modeled.contains( it.key() ) ) continue;
        if ( node.nested && ( it.key() == "workflow" || it.key() == "workflow_input" ) ) continue;
        node.extra.insert( it.key(), it.value() );
    }
    return node;
}

RimWorkflowDefinitionEdge edgeFromJson( const QJsonObject& json )
{
    RimWorkflowDefinitionEdge edge{ .from   = json.value( "from" ).toString(),
                                    .output = json.value( "output" ).toString(),
                                    .to     = json.value( "to" ).toString(),
                                    .input  = json.value( "input" ).toString() };
    edge.collect = RimWorkflowDefinitionInternal::collectFromName( json.value( "collect" ).toString() );
    if ( edge.collect == RimWorkflowDefinitionEdge::Collect::Dict ) edge.key = json.value( "key" ).toString();
    return edge;
}

QJsonObject nodeToJson( const RimWorkflowDefinitionNode& node )
{
    QJsonObject json        = node.extra;
    json["name"]            = node.name;
    json["task"]            = node.taskId;
    json["config_fields"]   = QJsonArray::fromStringList( node.configFields );
    json[explicitConfigKey] = QJsonArray::fromStringList( node.explicitConfigFields );
    if ( !node.displayName.isEmpty() ) json["display_name"] = node.displayName;
    if ( node.map ) json["map"] = mapToJson( *node.map );
    if ( node.when ) json["when"] = guardToJson( *node.when );
    if ( node.nested )
    {
        json["workflow"] = node.nested->workflow;
        if ( !node.nested->workflowInput.isEmpty() ) json["workflow_input"] = node.nested->workflowInput;
    }
    return json;
}

QJsonObject edgeToJson( const RimWorkflowDefinitionEdge& edge )
{
    QJsonObject json{ { "from", edge.from }, { "output", nullIfEmpty( edge.output ) }, { "to", edge.to }, { "input", nullIfEmpty( edge.input ) } };
    if ( edge.collect != RimWorkflowDefinitionEdge::Collect::None )
    {
        json["collect"] = collectName( edge.collect );
        json["key"] = edge.collect == RimWorkflowDefinitionEdge::Collect::Dict ? nullIfEmpty( edge.key ) : QJsonValue( QJsonValue::Null );
    }
    return json;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<RimWorkflowDefinition, QString> RimWorkflowDefinitionTools::fromJson( const QJsonObject& json )
{
    if ( json.value( "status" ).toString() == "invalid" )
    {
        const QString message = json.value( "error" ).toObject().value( "message" ).toString();
        return std::unexpected( message.isEmpty() ? QString( "Invalid workflow definition" ) : message );
    }
    if ( json.contains( "format" ) && json.value( "format" ).toInt() != 1 )
        return std::unexpected( QString( "Unsupported workflow definition format %1" ).arg( json.value( "format" ).toInt() ) );
    if ( !json.value( "nodes" ).isArray() ) return std::unexpected( "The workflow definition has no task list" );

    RimWorkflowDefinition definition;
    definition.name            = json.value( "name" ).toString();
    definition.displayName     = json.value( "display_name" ).toString();
    definition.resultTask      = json.value( "result_task" ).toString();
    definition.headerComment   = json.value( "header_comment" ).toString();
    definition.passthrough     = json.value( "passthrough" ).toObject();
    definition.source          = json.value( "source" ).toObject();
    definition.editable        = json.value( "editable" ).toBool( true );
    definition.readOnlyReasons = RimWorkflowDefinitionInternal::stringList( json.value( "readonly_reasons" ) );
    definition.warnings        = RimWorkflowDefinitionInternal::stringList( json.value( "warnings" ) );
    definition.describe        = json.value( "describe" ).toObject();
    definition.describeError   = json.value( "describe_error" ).toObject();

    const auto inputs = json.value( "inputs" ).toObject();
    for ( auto it = inputs.begin(); it != inputs.end(); ++it )
    {
        if ( !it.value().isObject() ) return std::unexpected( QString( "Expected an input object for task '%1'" ).arg( it.key() ) );
        definition.inputs.insert( it.key(), it.value().toObject() );
    }
    const auto taskTypes = json.value( "task_types" ).toObject();
    for ( auto it = taskTypes.begin(); it != taskTypes.end(); ++it )
    {
        if ( !it.value().isObject() ) return std::unexpected( QString( "Expected a task descriptor for '%1'" ).arg( it.key() ) );
        definition.taskTypes.insert( it.key(), RimWorkflowTaskType( it.value().toObject() ) );
    }
    const auto taskTypeErrors = json.value( "task_type_errors" ).toObject();
    for ( auto it = taskTypeErrors.begin(); it != taskTypeErrors.end(); ++it )
        definition.taskTypeErrors.insert( it.key(), it.value().toString() );

    const auto wrappers = RimWorkflowDefinitionInternal::nestedWrapperTasks( definition.describe );
    for ( const QJsonValue& value : json.value( "nodes" ).toArray() )
    {
        auto node = nodeFromJson( value.toObject() );
        // A nested YAML entry has the file of its workflow instead of a task type, and a nested
        // workflow of a registered workflow has no task type at all
        const bool isNested = node.nested.has_value() || wrappers.contains( node.name );
        if ( node.name.isEmpty() || ( node.taskId.isEmpty() && !isNested ) )
            return std::unexpected( "A task in the workflow definition has no name or type" );
        definition.nodes.push_back( node );
    }

    for ( const QJsonValue& value : json.value( "edges" ).toArray() )
        definition.edges.push_back( edgeFromJson( value.toObject() ) );
    return definition;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowDefinitionTools::toJson( const RimWorkflowDefinition& definition )
{
    QJsonArray nodes;
    for ( const auto& node : definition.nodes )
        nodes.append( nodeToJson( node ) );
    QJsonArray edges;
    for ( const auto& edge : definition.edges )
        edges.append( edgeToJson( edge ) );

    QJsonObject inputs;
    for ( auto it = definition.inputs.begin(); it != definition.inputs.end(); ++it )
        inputs.insert( it.key(), it.value() );
    QJsonObject taskTypes;
    for ( auto it = definition.taskTypes.begin(); it != definition.taskTypes.end(); ++it )
        taskTypes.insert( it.key(), it.value().json() );
    QJsonObject taskTypeErrors;
    for ( auto it = definition.taskTypeErrors.begin(); it != definition.taskTypeErrors.end(); ++it )
        taskTypeErrors.insert( it.key(), it.value() );

    QJsonObject json{ { "format", definition.format },
                      { "name", definition.name },
                      { "result_task", nullIfEmpty( definition.resultTask ) },
                      { "editable", definition.editable },
                      { "readonly_reasons", QJsonArray::fromStringList( definition.readOnlyReasons ) },
                      { "warnings", QJsonArray::fromStringList( definition.warnings ) },
                      { "source", definition.source },
                      { "header_comment", definition.headerComment },
                      { "passthrough", definition.passthrough },
                      { "nodes", nodes },
                      { "edges", edges },
                      { "inputs", inputs },
                      { "task_types", taskTypes },
                      { "task_type_errors", taskTypeErrors },
                      { "describe", definition.describe.isEmpty() ? QJsonValue( QJsonValue::Null ) : QJsonValue( definition.describe ) },
                      { "describe_error",
                        definition.describeError.isEmpty() ? QJsonValue( QJsonValue::Null ) : QJsonValue( definition.describeError ) } };
    if ( !definition.displayName.isEmpty() ) json["display_name"] = definition.displayName;
    return json;
}
