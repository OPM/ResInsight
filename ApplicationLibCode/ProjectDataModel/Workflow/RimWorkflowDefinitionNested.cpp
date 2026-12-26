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

#include "RimWorkflowConfigField.h"
#include "RimWorkflowPortCompatibility.h"
#include "RimWorkflowSchemaTools.h"
#include "RimWorkflowTaskType.h"

#include <QDir>
#include <QSet>

#include <algorithm>

namespace
{
bool sameFields( const QStringList& a, const QStringList& b )
{
    return QSet<QString>( a.begin(), a.end() ) == QSet<QString>( b.begin(), b.end() );
}

void registerNestedTaskType( RimWorkflowDefinition& definition, const QString& taskId, const RimWorkflowTaskType& taskType, const QString& typeError )
{
    if ( !taskType.isEmpty() )
    {
        definition.taskTypes.insert( taskId, taskType );
        definition.taskTypeErrors.remove( taskId );
        return;
    }
    definition.taskTypes.remove( taskId );
    if ( typeError.isEmpty() )
        definition.taskTypeErrors.remove( taskId );
    else
        definition.taskTypeErrors.insert( taskId, typeError );
}

// Tasks a task depends on: connections into it and the source of its run condition
QStringList upstreamOf( const RimWorkflowDefinition& definition, const QString& nodeName )
{
    QStringList result;
    for ( const auto& edge : definition.incomingEdges( nodeName ) )
        result.append( edge.from );
    const auto* node = definition.findNode( nodeName );
    if ( node && node->when ) result.append( node->when->source );
    return result;
}

// Tasks outside the selection reachable from it, following dependencies upstream or downstream
QSet<QString> reachableOutside( const RimWorkflowDefinition& definition, const QSet<QString>& selection, bool downstream )
{
    QMap<QString, QStringList> next;
    for ( const auto& node : definition.nodes )
    {
        for ( const auto& upstream : upstreamOf( definition, node.name ) )
        {
            if ( downstream )
                next[upstream].append( node.name );
            else
                next[node.name].append( upstream );
        }
    }

    QSet<QString> visited;
    QStringList   queue( selection.begin(), selection.end() );
    while ( !queue.isEmpty() )
    {
        const QString current = queue.takeFirst();
        for ( const auto& neighbor : next.value( current ) )
        {
            if ( selection.contains( neighbor ) || visited.contains( neighbor ) ) continue;
            visited.insert( neighbor );
            queue.append( neighbor );
        }
    }
    return visited;
}

// The ObjectModel input `field` of a task (a ResInsight object such as a connection, case or well path)
std::optional<RimWorkflowPort> objectInput( const RimWorkflowDefinition& definition, const QString& nodeName, const QString& field )
{
    if ( field.isEmpty() ) return std::nullopt;
    auto port = RimWorkflowPortCompatibility::inputPort( definition.taskTypeForNode( nodeName ), field );
    if ( !port || !port->object ) return std::nullopt;
    return port;
}

QString rebasedPath( const QString& path, const QDir& from, const QDir& to )
{
    if ( path.isEmpty() || QDir::isAbsolutePath( path ) ) return path;
    // Gives an absolute path when the folders are on different drives
    return to.relativeFilePath( QDir::cleanPath( from.absoluteFilePath( path ) ) );
}

} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::rebaseNestedPaths( const RimWorkflowDefinition& definition,
                                                                     const QString&               fromDirectory,
                                                                     const QString&               toDirectory )
{
    if ( fromDirectory.isEmpty() || toDirectory.isEmpty() ) return definition;
    const QDir from( fromDirectory );
    const QDir to( toDirectory );
    if ( from.absolutePath() == to.absolutePath() ) return definition;

    RimWorkflowDefinition result = definition;
    for ( auto& node : result.nodes )
    {
        if ( !node.nested ) continue;
        const QString oldTaskId    = node.nested->taskId();
        node.nested->workflow      = rebasedPath( node.nested->workflow, from, to );
        node.nested->workflowInput = rebasedPath( node.nested->workflowInput, from, to );
        // An older taskmaestro gives nested nodes no task id
        if ( node.taskId != oldTaskId ) continue;

        const QString newTaskId = node.nested->taskId();
        node.taskId             = newTaskId;
        if ( definition.taskTypes.contains( oldTaskId ) ) result.taskTypes.insert( newTaskId, definition.taskTypes.value( oldTaskId ) );
        if ( definition.taskTypeErrors.contains( oldTaskId ) )
            result.taskTypeErrors.insert( newTaskId, definition.taskTypeErrors.value( oldTaskId ) );
    }
    // Drop the old ids no node uses any more
    for ( const auto& node : definition.nodes )
    {
        if ( !node.nested || result.findNode( node.name )->taskId == node.taskId ) continue;
        if ( std::ranges::none_of( result.nodes, [&]( const auto& n ) { return n.taskId == node.taskId; } ) )
        {
            result.taskTypes.remove( node.taskId );
            result.taskTypeErrors.remove( node.taskId );
        }
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Add a task running a whole YAML workflow. Without a task type (the inner workflow cannot be
/// wrapped yet, e.g. it is still empty) the task has no ports; validation reports typeError.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::addNestedWorkflow( const RimWorkflowDefinition&  definition,
                                                                                      const RimWorkflowTaskCatalog& catalog,
                                                                                      const RimWorkflowNestedRef&   nestedRef,
                                                                                      const QString&                innerName,
                                                                                      const RimWorkflowTaskType&    taskType,
                                                                                      const QString&                typeError,
                                                                                      QString*                      addedName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( nestedRef.workflow.isEmpty() ) return std::unexpected( "No workflow file was given" );

    QString baseName = identifierFrom( innerName );
    if ( baseName.isEmpty() ) baseName = "nested_workflow";

    RimWorkflowDefinition result = definition;
    const QString         name   = uniqueInstanceName( result, baseName );
    const QString         taskId = nestedRef.taskId();
    result.nodes.push_back( { .name = name, .taskId = taskId, .nested = nestedRef } );
    registerNestedTaskType( result, taskId, taskType, typeError );
    result.inputs.insert( name, QJsonObject() );
    if ( !taskType.isEmpty() ) result = autoWireResInsightInputs( result, catalog, name );

    if ( addedName ) *addedName = name;
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// Point a nested task at another workflow or input file. Connections are kept; the ones that no
/// longer fit are reported by validation.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setNestedWorkflowRef( const RimWorkflowDefinition& definition,
                                                                                         const QString&               nodeName,
                                                                                         const RimWorkflowNestedRef&  nestedRef,
                                                                                         const RimWorkflowTaskType&   taskType,
                                                                                         const QString&               typeError )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    const auto* node = definition.findNode( nodeName );
    if ( !node ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );
    if ( !node->isNestedWorkflow() ) return std::unexpected( QString( "'%1' is not a nested workflow" ).arg( nodeName ) );
    if ( nestedRef.workflow.isEmpty() ) return std::unexpected( "No workflow file was given" );

    RimWorkflowDefinition result = definition;
    auto*                 target = result.findNode( nodeName );
    target->nested               = nestedRef;
    target->taskId               = nestedRef.taskId();
    registerNestedTaskType( result, target->taskId, taskType, typeError );
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// The definition with a new description of a nested workflow, e.g. after the inner workflow was
/// saved. The config fields follow the new inputs.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::withNestedTaskType( const RimWorkflowDefinition& definition,
                                                                      const QString&               taskId,
                                                                      const RimWorkflowTaskType&   taskType,
                                                                      const QString&               typeError )
{
    RimWorkflowDefinition result = definition;
    registerNestedTaskType( result, taskId, taskType, typeError );
    result = normalize( result );
    for ( auto& node : result.nodes )
    {
        // Another order of the same fields in the file is not a change
        const auto* original = definition.findNode( node.name );
        if ( original && sameFields( original->configFields, node.configFields ) ) node.configFields = original->configFields;
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
/// The definition after the inner workflow of the nested tasks with id `taskId` was saved. Tasks added
/// before the inner workflow could be described get what addNestedWorkflow() could not give them: the
/// input file in `nestedRef` and the connection to ResInsight.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::withSavedNestedWorkflow( const RimWorkflowDefinition&  definition,
                                                                           const RimWorkflowTaskCatalog& catalog,
                                                                           const QString&                taskId,
                                                                           const RimWorkflowNestedRef&   nestedRef,
                                                                           const RimWorkflowTaskType&    taskType,
                                                                           const QString&                typeError )
{
    const bool    firstDescription = definition.taskType( taskId ).isEmpty() && !taskType.isEmpty();
    const QString newTaskId        = nestedRef.taskId();

    RimWorkflowDefinition result = definition;
    QStringList           tasks;
    for ( auto& node : result.nodes )
    {
        if ( !node.nested || node.taskId != taskId ) continue;
        node.nested = nestedRef;
        node.taskId = newTaskId;
        tasks.append( node.name );
    }
    if ( newTaskId != taskId )
    {
        result.taskTypes.remove( taskId );
        result.taskTypeErrors.remove( taskId );
    }
    result = withNestedTaskType( result, newTaskId, taskType, typeError );
    if ( !firstDescription || tasks.isEmpty() ) return result;

    for ( const QString& task : tasks )
        result = autoWireResInsightInputs( result, catalog, task );
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// The definition with the config fields of nested tasks following the current inputs of the inner
/// workflows, which may have changed after this workflow was saved. Other tasks are kept as they are.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::withNestedConfigFields( const RimWorkflowDefinition& definition )
{
    RimWorkflowDefinition result = definition;
    if ( !definition.editable ) return result;

    for ( auto& node : result.nodes )
    {
        if ( !node.nested ) continue;
        const QStringList derived = deriveConfigFields( definition, node.name );
        if ( !sameFields( node.configFields, derived ) ) node.configFields = derived;
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Split the selected tasks into a new workflow that a nested task can replace. The rules follow
/// what taskmaestro can wrap as one task:
/// - No dependency path leaves the selection and comes back.
/// - Connections from outside go into ResInsight object inputs (a connection, case, well path or
///   view). They are left unconnected in the inner workflow, so they become inputs of the nested
///   task; inputs with the same name are one input and must get the same value.
/// - Object values of the selected tasks become values of the nested task's inputs too, since the
///   values given to a nested workflow cannot refer to ResInsight objects.
/// - One task (the result) gives the connections to the outside.
/// - Run conditions do not cross the selection, except conditions on the result.
//--------------------------------------------------------------------------------------------------
std::expected<RimWorkflowDefinitionTools::NestedExtraction, QString>
    RimWorkflowDefinitionTools::extractNestedWorkflow( const RimWorkflowDefinition& definition, const QStringList& tasks, const QString& innerName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( !isIdentifier( innerName ) )
        return std::unexpected( QString( "'%1' is not a valid workflow name; use letters, digits and underscores" ).arg( innerName ) );

    const QSet<QString> selection( tasks.begin(), tasks.end() );
    if ( selection.size() < 2 ) return std::unexpected( "Select at least two tasks" );
    for ( const auto& name : selection )
    {
        if ( !definition.findNode( name ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( name ) );
    }

    const QSet<QString> downstream = reachableOutside( definition, selection, true );
    const QSet<QString> upstream   = reachableOutside( definition, selection, false );
    for ( const auto& node : definition.nodes )
    {
        if ( downstream.contains( node.name ) && upstream.contains( node.name ) )
            return std::unexpected(
                QString( "The selection depends on '%1', which depends on the selection; add it to the selection" ).arg( node.name ) );
    }

    for ( const auto& node : definition.nodes )
    {
        if ( node.when && selection.contains( node.name ) && !selection.contains( node.when->source ) )
            return std::unexpected(
                QString( "The run condition of '%1' depends on '%2' outside the selection" ).arg( node.name, node.when->source ) );
    }

    // Connections from outside become inputs of the nested task, one per input name
    std::vector<RimWorkflowDefinitionEdge> inputEdges;
    QMap<QString, QString>                 inputTypes;
    for ( const auto& edge : definition.edges )
    {
        if ( !selection.contains( edge.to ) || selection.contains( edge.from ) ) continue;
        const QString target = edge.input.isEmpty() ? edge.to : QString( "%1.%2" ).arg( edge.to, edge.input );
        const auto    port   = objectInput( definition, edge.to, edge.input );
        if ( !port || edge.collect != RimWorkflowDefinitionEdge::Collect::None )
            return std::unexpected( QString( "%1 is connected to '%2' outside the selection; only ResInsight objects (connections, cases, "
                                             "well paths, views) can come from outside a nested workflow" )
                                        .arg( target, edge.from ) );

        auto shared = std::ranges::find_if( inputEdges, [&edge]( const auto& existing ) { return existing.input == edge.input; } );
        if ( shared == inputEdges.end() )
        {
            inputEdges.push_back( { .from = edge.from, .output = edge.output, .input = edge.input } );
            inputTypes.insert( edge.input, port->typeName );
            continue;
        }
        if ( shared->from != edge.from || shared->output != edge.output )
            return std::unexpected( QString( "Input '%1' gets different values from outside the selection ('%2' and '%3'); the nested "
                                             "workflow has one input '%1'" )
                                        .arg( edge.input, shared->from, edge.from ) );
        if ( inputTypes.value( edge.input ) != port->typeName )
            return std::unexpected( QString( "Input '%1' is %2 and %3 in the selected tasks; the nested workflow has one input '%1'" )
                                        .arg( edge.input, inputTypes.value( edge.input ), port->typeName ) );
    }

    // Object values of the selected tasks become values of the nested task's inputs
    QJsonObject inputs;
    for ( const auto& node : definition.nodes )
    {
        if ( !selection.contains( node.name ) ) continue;
        const QJsonObject values = definition.inputs.value( node.name );
        for ( const auto& field : node.configFields )
        {
            if ( !values.contains( field ) || !objectInput( definition, node.name, field ) ) continue;
            const QJsonValue value = values.value( field );
            if ( std::ranges::any_of( inputEdges, [&field]( const auto& edge ) { return edge.input == field; } ) )
                return std::unexpected(
                    QString( "'%1' has a value for '%2', which another selected task gets from outside the selection" ).arg( node.name, field ) );
            if ( inputs.contains( field ) && inputs.value( field ) != value )
                return std::unexpected(
                    QString( "The selected tasks have different values for '%1'; the nested workflow has one input '%1'" ).arg( field ) );
            inputs.insert( field, value );
        }
    }

    // Connections out of the selection, and run conditions across it
    QSet<QString> resultCandidates;
    for ( const auto& edge : definition.edges )
    {
        if ( selection.contains( edge.from ) && !selection.contains( edge.to ) ) resultCandidates.insert( edge.from );
    }
    for ( const auto& node : definition.nodes )
    {
        if ( node.when && !selection.contains( node.name ) && selection.contains( node.when->source ) )
            resultCandidates.insert( node.when->source );
    }
    if ( resultCandidates.size() > 1 )
    {
        QStringList names( resultCandidates.begin(), resultCandidates.end() );
        names.sort();
        return std::unexpected( QString( "Only one selected task can be used outside the selection; %1 are" ).arg( names.join( ", " ) ) );
    }

    const QString outerResult = effectiveResultTask( definition );
    QString       result      = resultCandidates.isEmpty() ? QString() : *resultCandidates.begin();
    if ( selection.contains( outerResult ) )
    {
        if ( !result.isEmpty() && result != outerResult )
            return std::unexpected(
                QString( "'%1' is the result of the workflow, so it must be the task used outside the selection" ).arg( outerResult ) );
        result = outerResult;
    }

    // The inner workflow: the selected tasks in their order and the connections between them
    RimWorkflowDefinition inner = createEmpty( innerName );
    for ( const auto& node : definition.nodes )
        if ( selection.contains( node.name ) ) inner.nodes.push_back( node );
    for ( const auto& edge : definition.edges )
        if ( selection.contains( edge.from ) && selection.contains( edge.to ) ) inner.edges.push_back( edge );
    for ( const auto& node : inner.nodes )
    {
        if ( definition.inputs.contains( node.name ) ) inner.inputs.insert( node.name, definition.inputs.value( node.name ) );
        if ( definition.taskTypes.contains( node.taskId ) )
            inner.taskTypes.insert( node.taskId, definition.taskTypes.value( node.taskId ) );
        if ( definition.taskTypeErrors.contains( node.taskId ) )
            inner.taskTypeErrors.insert( node.taskId, definition.taskTypeErrors.value( node.taskId ) );
    }

    const QStringList sinks = sinkTasks( inner );
    if ( result.isEmpty() )
    {
        if ( sinks.size() != 1 )
            return std::unexpected( "The selected tasks have several end tasks; connect one of them to a task outside the selection" );
        result = sinks.front();
    }
    if ( sinks != QStringList{ result } ) inner.resultTask = result;

    QStringList ordered;
    for ( const auto& node : definition.nodes )
        if ( selection.contains( node.name ) ) ordered.append( node.name );

    return NestedExtraction{ .inner = normalize( inner ), .tasks = ordered, .inputEdges = inputEdges, .inputs = inputs, .result = result };
}

//--------------------------------------------------------------------------------------------------
/// Replace the extracted tasks with one task running the inner workflow. The connections from
/// outside go into the inputs of the new task, the connections out of the result come from it, and
/// the object values of the extracted tasks become its values.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::replaceWithNestedWorkflow( const RimWorkflowDefinition& definition,
                                                                                              const NestedExtraction&      extraction,
                                                                                              const RimWorkflowNestedRef&  nestedRef,
                                                                                              const RimWorkflowTaskType&   taskType,
                                                                                              const QString&               typeError,
                                                                                              QString*                     addedName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    const QSet<QString> selection( extraction.tasks.begin(), extraction.tasks.end() );
    for ( const auto& name : selection )
    {
        if ( !definition.findNode( name ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( name ) );
    }

    RimWorkflowDefinition result = definition;
    std::erase_if( result.nodes, [&selection]( const RimWorkflowDefinitionNode& node ) { return selection.contains( node.name ); } );

    const QString name   = uniqueInstanceName( result, identifierFrom( extraction.inner.name ) );
    const QString taskId = nestedRef.taskId();

    // At the place of the first extracted task, so a linear order stays sensible
    const auto firstIndex = static_cast<size_t>( definition.nodeIndex( extraction.tasks.front() ) );
    result.nodes.insert( result.nodes.begin() + std::min( firstIndex, result.nodes.size() ),
                         { .name = name, .taskId = taskId, .nested = nestedRef } );

    std::vector<RimWorkflowDefinitionEdge> edges;
    for ( auto edge : definition.edges )
    {
        const bool fromInside = selection.contains( edge.from );
        const bool toInside   = selection.contains( edge.to );
        if ( toInside ) continue;
        if ( fromInside ) edge.from = name;
        edges.push_back( edge );
    }
    for ( auto edge : extraction.inputEdges )
    {
        edge.to = name;
        edges.push_back( edge );
    }
    result.edges = edges;

    for ( auto& node : result.nodes )
        if ( node.when && selection.contains( node.when->source ) ) node.when->source = name;

    for ( const auto& task : extraction.tasks )
        result.inputs.remove( task );
    result.inputs.insert( name, extraction.inputs );

    if ( selection.contains( definition.resultTask ) ) result.resultTask = name;

    registerNestedTaskType( result, taskId, taskType, typeError );
    if ( addedName ) *addedName = name;
    return normalize( result );
}
