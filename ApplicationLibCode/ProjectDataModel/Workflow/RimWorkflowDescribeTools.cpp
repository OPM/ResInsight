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

#include "RimWorkflowDescribeTools.h"

#include "RimWorkflowDefinitionTools.h"
#include "RimWorkflowGraph.h"
#include "RimWorkflowPortCompatibility.h"
#include "RimWorkflowSchemaTools.h"
#include "RimWorkflowTaskType.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QStringList>

namespace
{
void appendEdge( std::vector<RimWorkflowGraphEdge>& edges, const QJsonObject& ref, const QString& to, const QString& input )
{
    const QString from = ref.value( "task" ).toString();
    if ( from.isEmpty() ) return;

    auto& edge  = edges.emplace_back();
    edge.from   = from;
    edge.to     = to;
    edge.input  = input;
    edge.output = ref.value( "field" ).toString();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void appendDependencyEdges( std::vector<RimWorkflowGraphEdge>& edges, const QString& taskName, const QJsonValue& dependsOn )
{
    const QJsonObject deps = dependsOn.toObject();
    if ( deps.isEmpty() ) return;

    // Single upstream task: {"task": ..., "field": ...}
    if ( deps.value( "task" ).isString() )
    {
        appendEdge( edges, deps, taskName, {} );
        return;
    }

    for ( auto it = deps.begin(); it != deps.end(); ++it )
    {
        const QJsonObject ref = it.value().toObject();
        if ( ref.value( "first_of" ).isArray() )
        {
            int position = 0;
            for ( const QJsonValue& member : ref.value( "first_of" ).toArray() )
            {
                const auto count = edges.size();
                appendEdge( edges, member.toObject(), taskName, it.key() );
                if ( edges.size() == count ) continue;
                edges.back().collect = RimWorkflowDefinitionEdge::Collect::FirstOf;
                edges.back().label   = RimWorkflowDefinitionTools::firstOfLabel( ++position );
            }
            continue;
        }
        if ( !ref.contains( "collect" ) )
        {
            appendEdge( edges, ref, taskName, it.key() );
            continue;
        }

        const QJsonValue members = ref.value( "collect" ).toObject().value( "members" );
        if ( members.isArray() )
        {
            for ( const QJsonValue& member : members.toArray() )
                appendEdge( edges, member.toObject(), taskName, it.key() );
        }
        else
        {
            for ( const QJsonValue& member : members.toObject() )
                appendEdge( edges, member.toObject(), taskName, it.key() );
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// The control edge of a run condition, `when: {task, field, op, values}` in describe
//--------------------------------------------------------------------------------------------------
void appendGuardEdge( std::vector<RimWorkflowGraphEdge>& edges, const QString& taskName, const QJsonValue& when, const QStringList& switches )
{
    const QJsonObject spec = when.toObject();
    if ( spec.isEmpty() ) return;

    using Op = RimWorkflowTaskGuard::Op;
    RimWorkflowTaskGuard guard;
    guard.source      = spec.value( "task" ).toString();
    guard.values      = spec.value( "values" ).toArray();
    const bool branch = switches.contains( guard.source ) && spec.value( "field" ).toString() == "branch";
    guard.field       = branch ? QString() : spec.value( "field" ).toString();
    const QString op  = spec.value( "op" ).toString();
    if ( op == "otherwise" )
        guard.op = Op::Otherwise;
    else if ( op == "truthy" )
        guard.op = Op::Truthy;
    else if ( op == "falsy" )
        guard.op = Op::Falsy;
    else if ( branch )
        guard.op = Op::Case;
    else
        // Describe reports equals as `in` with one value, like taskmaestro writes it back
        guard.op = guard.values.size() == 1 ? Op::Equals : Op::In;
    if ( guard.source.isEmpty() ) return;

    auto& edge   = edges.emplace_back();
    edge.from    = guard.source;
    edge.to      = taskName;
    edge.control = true;
    edge.label   = RimWorkflowDefinitionTools::guardLabel( guard );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowGraphTask taskFromDescribe( const QJsonObject& task )
{
    const RimWorkflowTaskType type( task );
    const auto                inputSchema  = type.inputSchema();
    const auto                outputSchema = type.outputSchema();
    RimWorkflowGraphTask      result;
    result.config.name = type.name();
    result.displayName = type.displayName();
    result.inputs      = inputSchema.value( "properties" ).toObject().keys();

    // ObjectModel wraps its object in an opaque `value` field, which is not a routable output
    const QJsonObject outputProperties = outputSchema.value( "properties" ).toObject();
    for ( auto it = outputProperties.begin(); it != outputProperties.end(); ++it )
    {
        if ( it.key() == "value" && RimWorkflowSchemaTools::isOpaque( it.value().toObject(), outputSchema ) ) continue;
        result.outputs.append( it.key() );
    }

    QStringList requiredFields;
    for ( const QJsonValue& value : inputSchema.value( "required" ).toArray() )
        requiredFields.append( value.toString() );

    // Values in input.yaml win over the workflow's per-instance config defaults, which win over the
    // model default in the schema
    QJsonObject       configValues   = task.value( "config_defaults" ).toObject();
    const QJsonObject suppliedValues = task.value( "config_values" ).toObject();
    for ( auto it = suppliedValues.begin(); it != suppliedValues.end(); ++it )
        configValues.insert( it.key(), it.value() );

    for ( const QJsonValue& value : task.value( "config_fields" ).toArray() )
    {
        const QString fieldName = value.toString();
        if ( fieldName.isEmpty() ) continue;
        result.config.fields.push_back( RimWorkflowSchemaTools::configField( fieldName, inputSchema, requiredFields, configValues ) );
    }

    result.setPortMetadata( RimWorkflowPortCompatibility::inputPorts( type ), RimWorkflowPortCompatibility::outputPorts( type ) );
    result.isSwitch = task.value( "branches" ).isArray();
    result.branches = task.value( "branches" ).toArray();
    return result;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowDescribeTools::graphFromDescribe( const QJsonObject& describe )
{
    return RimWorkflowGraph::fromDescribe( describe ).toJson();
}

RimWorkflowGraph RimWorkflowGraph::fromDescribe( const QJsonObject& describe )
{
    QStringList switches;
    for ( const QJsonValue& value : describe.value( "tasks" ).toArray() )
    {
        if ( value.toObject().value( "branches" ).isArray() ) switches.append( value.toObject().value( "name" ).toString() );
    }

    RimWorkflowGraph graph;
    graph.source      = Source::Describe;
    graph.name        = describe.value( "workflow" ).toString();
    graph.displayName = RimWorkflowTaskType::resolveDisplayName( describe.value( "display_name" ).toString(), graph.name );
    for ( const QJsonValue& value : describe.value( "tasks" ).toArray() )
    {
        const QJsonObject task = value.toObject();
        const auto&       name = graph.tasks.emplace_back( taskFromDescribe( task ) ).config.name;
        appendDependencyEdges( graph.edges, name, task.value( "depends_on" ) );
        appendGuardEdge( graph.edges, name, task.value( "when" ), switches );
    }

    return graph;
}

//--------------------------------------------------------------------------------------------------
/// Error message from a `{"status": "invalid", "error": {...}}` document, empty if there is none
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDescribeTools::errorFromDescribe( const QJsonObject& describe )
{
    if ( describe.value( "status" ).toString() != "invalid" ) return {};

    const QJsonObject error   = describe.value( "error" ).toObject();
    QString           message = error.value( "message" ).toString( "Workflow configuration is invalid" );

    QStringList   details;
    const QString task = error.value( "task" ).toString();
    if ( !task.isEmpty() ) details.append( QString( "task '%1'" ).arg( task ) );
    const QString field = error.value( "field" ).toString();
    if ( !field.isEmpty() ) details.append( QString( "field '%1'" ).arg( field ) );
    if ( !details.isEmpty() ) message += " (" + details.join( ", " ) + ")";

    return message;
}

//--------------------------------------------------------------------------------------------------
/// Map a Python class path such as `rips.generated.generated_classes.WellPath` to the ResInsight
/// object type used to select the field binding. Returns an empty string for unsupported types.
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDescribeTools::resinsightTypeFromPythonType( const QString& pythonType )
{
    return RimWorkflowSchemaTools::resinsightTypeFromPythonType( pythonType );
}
