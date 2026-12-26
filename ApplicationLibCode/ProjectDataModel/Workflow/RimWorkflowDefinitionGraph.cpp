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
#include "RimWorkflowGraph.h"
#include "RimWorkflowPortCompatibility.h"
#include "RimWorkflowSchemaTools.h"
#include "RimWorkflowTaskType.h"

#include <algorithm>

namespace
{
RimWorkflowGraphPort graphPort( const RimWorkflowPort& port )
{
    RimWorkflowGraphPort result;
    result.name         = port.name;
    result.typeName     = port.typeName;
    result.iconResource = port.iconResource;
    result.description  = port.description;
    result.required     = port.required;
    result.configurable = port.configurable;
    return result;
}

RimWorkflowGraphTask graphTask( const RimWorkflowDefinition&         definition,
                                const RimWorkflowDefinitionNode&     node,
                                const QString&                       resultTask,
                                const std::vector<RimWorkflowIssue>& issues )
{
    const auto type     = definition.taskTypeForNode( node.name );
    const auto schema   = type.inputSchema();
    const auto inputs   = RimWorkflowPortCompatibility::inputPorts( type );
    const auto outputs  = RimWorkflowPortCompatibility::outputPorts( type );
    const auto required = RimWorkflowSchemaTools::requiredFields( schema );
    const auto values   = definition.inputs.value( node.name );

    RimWorkflowGraphTask task;
    task.config.name = node.name;
    task.displayName =
        RimWorkflowTaskType::resolveDisplayName( node.displayName.isEmpty() ? type.explicitDisplayName() : node.displayName, node.name );
    task.config.taskId      = node.taskId;
    task.config.description = type.description();
    task.taskName           = type.name();
    task.knownType          = !type.isEmpty();
    task.acceptsInput       = !schema.value( "properties" ).toObject().isEmpty();
    task.wholeInput         = inputs.size() == 1 && task.acceptsInput;
    task.isResult           = node.name == resultTask;
    const auto original     = definition.taskType( node.taskId );
    task.isSwitch           = original.isSwitch();
    task.branches           = original.switchBranches();
    if ( node.when )
    {
        task.when      = node.when->source;
        task.whenLabel = RimWorkflowDefinitionTools::guardLabel( *node.when );
    }
    for ( const auto& issue : issues )
        if ( issue.task == node.name ) task.issues.push_back( issue );
    const auto inherited = RimWorkflowDefinitionTools::nestedDefaultFields( definition, node.name );
    for ( const auto& field : node.configFields )
    {
        auto& configField = task.config.fields.emplace_back( RimWorkflowSchemaTools::configField( field, schema, required, values ) );
        if ( inherited.contains( field ) )
            configField.inheritedDefault = schema.value( "properties" ).toObject().value( field ).toObject().value( "default" );
    }

    task.setPortMetadata( inputs, outputs );
    if ( node.map )
    {
        const auto field = RimWorkflowDefinitionInternal::mapOverField( definition, node );
        task.config.fields.push_back( field );
        task.map                    = node.map;
        task.mapType                = field.typeName;
        task.inputTypes[field.name] = field.typeName;
        if ( !field.icon.isEmpty() ) task.inputIcons[field.name] = field.icon;
        auto& port        = task.inputPorts.emplace_back();
        port.name         = field.name;
        port.typeName     = field.typeName;
        port.iconResource = field.icon;
        port.description  = field.description;
        port.required = port.configurable = port.configured = port.mapOver = true;
    }

    const auto covered  = RimWorkflowDefinitionTools::coveredInputFields( definition, node.name );
    const auto incoming = definition.incomingEdges( node.name );
    for ( const auto& port : inputs )
    {
        if ( !port.isWhole() ) task.inputs.append( port.name );
        auto& input      = task.inputPorts.emplace_back( graphPort( port ) );
        input.configured = !port.isWhole() && node.configFields.contains( port.name );
        input.covered    = !port.isWhole() && covered.contains( port.name );
        for ( const auto& edge : incoming )
        {
            if ( edge.input != port.name ) continue;
            input.wired = true;
            if ( edge.isFirstOf() ) input.firstOf = true;
        }
        if ( const auto target = RimWorkflowPortCompatibility::collectTarget( port ) ) input.collect = target->first;
        input.workflowInput = port.object && !port.configurable && port.required && !input.wired && !input.covered && !input.configured;
    }
    const auto outgoing = definition.outgoingEdges( node.name );
    for ( const auto& port : outputs )
    {
        if ( !port.isWhole() ) task.outputs.append( port.name );
        auto& output = task.outputPorts.emplace_back( graphPort( port ) );
        output.wired = std::ranges::any_of( outgoing, [&]( const auto& edge ) { return edge.output == port.name; } );
    }
    return task;
}

// A nested YAML entry has a synthetic task type, and a registered workflow uses a generated
// wrapper class. Neither is in the catalog, so neither is shown as an unknown type.
bool markNestedTask( RimWorkflowGraphTask& task, const QMap<QString, QJsonObject>& entries, const QStringList& wrappers )
{
    const auto& name = task.config.name;
    if ( !entries.contains( name ) && !wrappers.contains( name ) ) return false;
    task.nestedFile = entries.value( name ).value( "workflow" ).toString();
    // A wrapper class or nested entry is not in the catalog; an inner workflow that cannot be
    // wrapped is reported by validation instead. An ordinary task id that is not installed stays unknown.
    const auto& taskId = task.config.taskId;
    if ( taskId.isEmpty() || taskId.startsWith( "workflow:" ) || wrappers.contains( name ) ) task.knownType = true;
    if ( task.config.description.isEmpty() ) task.config.description = "Nested workflow";
    return true;
}
} // namespace

RimWorkflowGraph
    RimWorkflowGraph::fromDefinition( const RimWorkflowDefinition& definition, bool editMode, const std::vector<RimWorkflowIssue>& extraIssues )
{
    auto allIssues = RimWorkflowDefinitionTools::validate( definition );
    for ( const auto& issue : extraIssues )
        if ( !std::ranges::contains( allIssues, issue ) ) allIssues.push_back( issue );

    RimWorkflowGraph graph;
    graph.source      = Source::Definition;
    graph.name        = definition.name;
    graph.displayName = RimWorkflowTaskType::resolveDisplayName( definition.displayName, definition.name );
    graph.description = definition.headerComment;
    graph.editable    = editMode && definition.editable;
    graph.resultTask  = RimWorkflowDefinitionTools::effectiveResultTask( definition );
    for ( const auto& node : definition.nodes )
        graph.tasks.push_back( graphTask( definition, node, graph.resultTask, allIssues ) );
    const auto names = definition.nodeNames();
    for ( const auto& issue : allIssues )
        if ( !names.contains( issue.task ) ) graph.issues.push_back( issue );

    QMap<QString, int> positions;
    for ( const auto& edge : definition.edges )
    {
        auto& item   = graph.edges.emplace_back();
        item.from    = edge.from;
        item.to      = edge.to;
        item.input   = edge.input;
        item.output  = edge.output;
        item.collect = edge.collect;
        if ( edge.isCollected() )
        {
            item.flattened = RimWorkflowDefinitionInternal::isFlattenedMember( definition, edge );
            if ( edge.collect == RimWorkflowDefinitionEdge::Collect::Dict )
                item.label = item.flattened ? QString( "merged" ) : edge.key;
            else
                item.label = QString( item.flattened ? "[%1+]" : "[%1]" ).arg( positions[edge.to + "." + edge.input]++ );
        }
        else if ( edge.isFirstOf() )
            item.label = RimWorkflowDefinitionTools::firstOfLabel( ++positions[edge.to + "." + edge.input] );
    }
    for ( const auto& task : graph.tasks )
    {
        if ( !task.when ) continue;
        auto& edge   = graph.edges.emplace_back();
        edge.from    = *task.when;
        edge.to      = task.config.name;
        edge.control = true;
        edge.label   = task.whenLabel;
    }
    return graph;
}

QJsonObject RimWorkflowDefinitionTools::graphFromDefinition( const RimWorkflowDefinition&         definition,
                                                             bool                                 editMode,
                                                             const std::vector<RimWorkflowIssue>& extraIssues )
{
    return RimWorkflowGraph::fromDefinition( definition, editMode, extraIssues ).toJson();
}

QMap<QString, QJsonObject> RimWorkflowDefinitionTools::nestedWorkflowEntries( const RimWorkflowDefinition& definition )
{
    QMap<QString, QJsonObject> entries;
    for ( const auto& node : definition.nodes )
    {
        if ( !node.nested ) continue;
        QJsonObject entry{ { "workflow", node.nested->workflow } };
        if ( !node.nested->workflowInput.isEmpty() ) entry["workflow_input"] = node.nested->workflowInput;
        entries.insert( node.name, entry );
    }
    return entries;
}

void RimWorkflowGraph::markNested( const QMap<QString, QJsonObject>& entries, const QJsonObject& describe )
{
    const auto wrappers = RimWorkflowDefinitionInternal::nestedWrapperTasks( describe );
    for ( auto& task : tasks )
        markNestedTask( task, entries, wrappers );
}

QJsonObject RimWorkflowDefinitionTools::markNestedWorkflows( const QJsonObject&                graph,
                                                             const QMap<QString, QJsonObject>& entries,
                                                             const QJsonObject&                describe )
{
    const auto wrappers = RimWorkflowDefinitionInternal::nestedWrapperTasks( describe );
    // Only patch nested metadata: callers can supply partial graphs with additional keys.
    QJsonArray tasks = graph.value( "tasks" ).toArray();
    for ( qsizetype i = 0; i < tasks.size(); ++i )
    {
        QJsonObject          json = tasks[i].toObject();
        RimWorkflowGraphTask task;
        task.config.name        = json.value( "name" ).toString();
        task.config.taskId      = json.value( "task_id" ).toString();
        task.config.description = json.value( "description" ).toString();
        if ( !markNestedTask( task, entries, wrappers ) ) continue;
        json["nested_workflow"] = QJsonObject{ { "file", *task.nestedFile } };
        if ( task.knownType ) json["known_type"] = *task.knownType;
        json["description"] = task.config.description;
        tasks[i]            = json;
    }
    auto marked     = graph;
    marked["tasks"] = tasks;
    return marked;
}
