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

#include "RiaTextStringTools.h"

#include "RimWorkflowDefinitionInternal.h"
#include "RimWorkflowDependencies.h"
#include "RimWorkflowPortCompatibility.h"
#include "RimWorkflowSchemaTools.h"
#include "RimWorkflowTaskCatalog.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace
{
RimWorkflowDefinition withoutInvalidReferences( RimWorkflowDefinition definition )
{
    const QStringList names = definition.nodeNames();
    std::erase_if( definition.edges,
                   [&names]( const RimWorkflowDefinitionEdge& edge ) { return !names.contains( edge.from ) || !names.contains( edge.to ); } );
    if ( !definition.resultTask.isEmpty() && !names.contains( definition.resultTask ) ) definition.resultTask.clear();
    for ( auto& node : definition.nodes )
    {
        if ( node.when && !names.contains( node.when->source ) ) node.when.reset();
    }

    // A single remaining alternative becomes a plain connection
    QMap<QString, int> firstOfCounts;
    for ( const auto& edge : definition.edges )
    {
        if ( edge.isFirstOf() ) firstOfCounts[edge.to + "." + edge.input]++;
    }
    for ( auto& edge : definition.edges )
    {
        if ( edge.isFirstOf() && firstOfCounts.value( edge.to + "." + edge.input ) == 1 )
            edge.collect = RimWorkflowDefinitionEdge::Collect::None;
    }

    RimWorkflowDefinition::Inputs inputs;
    for ( const QString& name : names )
        inputs.insert( name, definition.inputs.value( name ) );
    definition.inputs = inputs;
    return definition;
}

//--------------------------------------------------------------------------------------------------
/// Label a renamed or copied task by its own name. A task without a display name is shown by the
/// label of its class, so a display name is needed when the class has one.
//--------------------------------------------------------------------------------------------------
void labelByName( RimWorkflowDefinition& definition, const QString& nodeName )
{
    const bool hasClassLabel = !definition.taskTypeForNode( nodeName ).explicitDisplayName().isEmpty();

    definition.findNode( nodeName )->displayName = hasClassLabel ? RiaTextStringTools::identifierToDisplayName( nodeName ) : QString();
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::createEmpty( const QString& name )
{
    RimWorkflowDefinition definition;
    definition.name          = name;
    definition.headerComment = "# Created in ResInsight";
    return definition;
}

//--------------------------------------------------------------------------------------------------
/// A copy that is saved as a new workflow. The source folder is kept for workflow-local modules.
/// The display name is not copied, so the copy is labelled by its own name.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::editableCopy( const RimWorkflowDefinition& definition, const QString& name )
{
    RimWorkflowDefinition copy = definition;
    copy.name                  = name;
    copy.displayName.clear();
    copy.describe      = {};
    copy.describeError = {};
    copy.warnings.clear();
    if ( copy.headerComment.isEmpty() ) copy.headerComment = QString( "# Copy of %1, created in ResInsight" ).arg( definition.name );
    return copy;
}

//--------------------------------------------------------------------------------------------------
/// Parts of the workflow the editor does not model. A copy of such a workflow stays read-only.
/// A nested workflow entry is supported when taskmaestro gave it a task type id (taskmaestro 0.6).
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowDefinitionTools::structuralReadOnlyReasons( const RimWorkflowDefinition& definition )
{
    QStringList reasons;
    for ( const auto& node : definition.nodes )
    {
        if ( node.nested && node.taskId != node.nested->taskId() )
            reasons << QString( "Task '%1' is a nested workflow, which this version of taskmaestro cannot edit" ).arg( node.name );
        else if ( !node.extra.isEmpty() )
            reasons << QString( "Task '%1' uses '%2', which the editor does not support" ).arg( node.name, node.extra.keys().join( "', '" ) );
    }
    return reasons;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDefinitionTools::isIdentifier( const QString& name )
{
    static const QRegularExpression pattern( "^[A-Za-z_][A-Za-z0-9_]*$" );
    return pattern.match( name ).hasMatch();
}

//--------------------------------------------------------------------------------------------------
/// Turn arbitrary text (a task id, a folder name) into a Python identifier
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::identifierFrom( const QString& text )
{
    QString result;
    for ( const QChar c : text )
    {
        const bool valid = ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '_';
        result += valid ? c : QChar( '_' );
    }
    if ( result.isEmpty() || result.front().isDigit() ) result.prepend( '_' );
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::uniqueInstanceName( const RimWorkflowDefinition& definition, const QString& baseName )
{
    const QString base = identifierFrom( baseName );
    if ( !definition.findNode( base ) ) return base;
    for ( int index = 2;; ++index )
    {
        const QString candidate = QString( "%1_%2" ).arg( base ).arg( index );
        if ( !definition.findNode( candidate ) ) return candidate;
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<void, QString>
    RimWorkflowDefinitionTools::validateInstanceName( const RimWorkflowDefinition& definition, const QString& name, const QString& currentName )
{
    if ( !isIdentifier( name ) )
        return std::unexpected( QString( "'%1' is not a valid task name; use letters, digits and underscores" ).arg( name ) );
    if ( name != currentName && definition.findNode( name ) )
        return std::unexpected( QString( "A task named '%1' already exists" ).arg( name ) );
    for ( const auto& node : definition.nodes )
    {
        if ( node.taskId == name ) return std::unexpected( QString( "'%1' is the id of a task type" ).arg( name ) );
    }
    return {};
}

//--------------------------------------------------------------------------------------------------
/// Tasks without downstream tasks, in definition order. A task used by a run condition is not a sink.
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowDefinitionTools::sinkTasks( const RimWorkflowDefinition& definition )
{
    QSet<QString> sources;
    for ( const auto& [from, to] : RimWorkflowDependencies::links( definition ) )
        sources.insert( from );

    QStringList sinks;
    for ( const auto& node : definition.nodes )
    {
        if ( !sources.contains( node.name ) ) sinks.append( node.name );
    }
    return sinks;
}

//--------------------------------------------------------------------------------------------------
/// The explicit result task, or the only sink. Empty when ambiguous.
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::effectiveResultTask( const RimWorkflowDefinition& definition )
{
    if ( !definition.resultTask.isEmpty() ) return definition.resultTask;
    const QStringList sinks = sinkTasks( definition );
    return sinks.size() == 1 ? sinks.front() : QString();
}

//--------------------------------------------------------------------------------------------------
/// Input fields that are supplied by connections
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowDefinitionTools::coveredInputFields( const RimWorkflowDefinition& definition, const QString& nodeName )
{
    const auto  taskType = definition.taskTypeForNode( nodeName );
    QStringList covered;
    for ( const auto& edge : definition.incomingEdges( nodeName ) )
    {
        if ( !edge.isWholeInput() )
        {
            covered.append( edge.input );
            continue;
        }

        // A routed output field becomes the whole input value
        if ( !edge.isWholeOutput() )
        {
            covered.append( RimWorkflowSchemaTools::propertyNames( taskType.inputSchema() ) );
            continue;
        }
        covered.append( RimWorkflowPortCompatibility::coveredByWholeOutput( definition.taskTypeForNode( edge.from ), taskType ) );
    }
    covered.removeDuplicates();
    return covered;
}

//--------------------------------------------------------------------------------------------------
/// The inputs of a nested task that have a value in the inner workflow. The value is the default
/// of the input, and is used as long as the outer workflow has no other value.
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowDefinitionTools::nestedDefaultFields( const RimWorkflowDefinition& definition, const QString& nodeName )
{
    const auto* node = definition.findNode( nodeName );
    if ( !node || !node->nested ) return {};

    const QJsonObject inputSchema = definition.taskTypeForNode( nodeName ).inputSchema();
    const QJsonObject properties  = inputSchema.value( "properties" ).toObject();
    const QStringList required    = RimWorkflowSchemaTools::requiredFields( inputSchema );

    QStringList fields;
    for ( const QString& field : RimWorkflowSchemaTools::propertyNames( inputSchema ) )
    {
        const QJsonObject property     = properties.value( field ).toObject();
        const QJsonValue  defaultValue = property.value( "default" );
        if ( required.contains( field ) || defaultValue.isUndefined() || defaultValue.isNull() ) continue;
        if ( RimWorkflowSchemaTools::isConfigurable( property, inputSchema ) ) fields.append( field );
    }
    return fields;
}

//--------------------------------------------------------------------------------------------------
/// Config fields are the inputs that are not connected: required ones that can be entered in
/// ResInsight, those with a value in a nested workflow, and those the user explicitly configured.
/// A routed output field allows no config.
/// The fields follow the order of the input model.
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowDefinitionTools::deriveConfigFields( const RimWorkflowDefinition& definition, const QString& nodeName )
{
    const auto* node = definition.findNode( nodeName );
    if ( !node ) return {};
    const auto taskType = definition.taskTypeForNode( nodeName );
    if ( taskType.isEmpty() ) return node->configFields;

    for ( const auto& edge : definition.incomingEdges( nodeName ) )
    {
        if ( edge.isWholeInput() && !edge.isWholeOutput() ) return {};
    }

    const QJsonObject inputSchema = taskType.inputSchema();
    const QJsonObject properties  = inputSchema.value( "properties" ).toObject();
    const QStringList required    = RimWorkflowSchemaTools::requiredFields( inputSchema );
    const QStringList covered     = coveredInputFields( definition, nodeName );
    const QStringList defaults    = nestedDefaultFields( definition, nodeName );

    QStringList derived;
    for ( const QString& field : RimWorkflowSchemaTools::propertyNames( inputSchema ) )
    {
        if ( covered.contains( field ) || ( node->map && field == node->map->over ) ) continue;
        const bool configurable = RimWorkflowSchemaTools::isConfigurable( properties.value( field ).toObject(), inputSchema );
        if ( node->explicitConfigFields.contains( field ) || defaults.contains( field ) || ( required.contains( field ) && configurable ) )
            derived.append( field );
    }
    return derived;
}

//--------------------------------------------------------------------------------------------------
/// Remove dangling references and derive the config fields of every task
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::normalize( RimWorkflowDefinition definition )
{
    if ( !definition.editable ) return definition;

    definition = withoutInvalidReferences( definition );

    std::vector<QStringList> configFields;
    for ( const auto& node : definition.nodes )
        configFields.push_back( deriveConfigFields( definition, node.name ) );
    for ( size_t i = 0; i < definition.nodes.size(); ++i )
        definition.nodes[i].configFields = configFields[i];
    return definition;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::addTask( const RimWorkflowDefinition&  definition,
                                                                            const RimWorkflowTaskCatalog& catalog,
                                                                            const QString&                taskId,
                                                                            QString*                      addedName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );

    auto descriptor = catalog.taskType( taskId );
    if ( descriptor.isEmpty() ) descriptor = definition.taskType( taskId );
    if ( descriptor.isEmpty() ) return std::unexpected( QString( "Unknown task type '%1'" ).arg( taskId ) );

    QString baseName = descriptor.name();
    if ( baseName.isEmpty() ) baseName = taskId.mid( taskId.lastIndexOf( '.' ) + 1 );

    RimWorkflowDefinition result = definition;
    const QString         name   = uniqueInstanceName( result, baseName );
    result.nodes.push_back( { .name = name, .taskId = taskId } );
    result.taskTypes.insert( taskId, descriptor );
    result.inputs.insert( name, QJsonObject() );
    result = autoWireResInsightInputs( result, catalog, name );

    if ( addedName ) *addedName = name;
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::removeTask( const RimWorkflowDefinition& definition, const QString& nodeName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( !definition.findNode( nodeName ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );

    RimWorkflowDefinition result = definition;
    std::erase_if( result.nodes, [&nodeName]( const RimWorkflowDefinitionNode& node ) { return node.name == nodeName; } );
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// A copy of a task with its config values, map, condition and incoming connections. The copy has
/// no downstream tasks. It is named like the task with the next free number, e.g. load_grid_2.
/// The display name is not copied, so the copy is labelled by its own name.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult
    RimWorkflowDefinitionTools::duplicateTask( const RimWorkflowDefinition& definition, const QString& nodeName, QString* duplicateName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );

    const auto source = std::find_if( definition.nodes.begin(),
                                      definition.nodes.end(),
                                      [&nodeName]( const RimWorkflowDefinitionNode& node ) { return node.name == nodeName; } );
    if ( source == definition.nodes.end() ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );

    static const QRegularExpression numberSuffix( "_\\d+$" );
    // A task loaded with an invalid name gets a valid one, as any suffix would also be invalid
    QString baseName = identifierFrom( nodeName );
    baseName.remove( numberSuffix );
    QString name;
    for ( int index = 2; name.isEmpty() || !validateInstanceName( definition, name ); ++index )
        name = QString( "%1_%2" ).arg( baseName ).arg( index );

    RimWorkflowDefinition     result = definition;
    RimWorkflowDefinitionNode copy   = *source;
    copy.name                        = name;
    result.nodes.insert( result.nodes.begin() + ( source - definition.nodes.begin() ) + 1, copy );
    labelByName( result, name );
    result.inputs.insert( name, definition.inputs.value( nodeName ) );

    for ( RimWorkflowDefinitionEdge edge : definition.incomingEdges( nodeName ) )
    {
        edge.to = name;
        result.edges.push_back( edge );
    }

    if ( duplicateName ) *duplicateName = name;
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// Add a connection. An existing connection to the same input is replaced, except when the new
/// connection is another member of a collected (list or dict) input.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::connect( const RimWorkflowDefinition&     definition,
                                                                            const RimWorkflowDefinitionEdge& edge )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );

    auto resolved = RimWorkflowPortCompatibility::resolveConnection( definition, edge.from, edge.output, edge.to, edge.input );
    if ( !resolved ) return std::unexpected( resolved.error() );

    RimWorkflowDefinition result = definition;
    std::erase_if( result.edges,
                   [&resolved]( const RimWorkflowDefinitionEdge& existing )
                   {
                       return existing.to == resolved->to && existing.input == resolved->input &&
                              ( !resolved->isCollected() || existing.collect != resolved->collect );
                   } );
    result.edges.push_back( *resolved );
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::disconnect( const RimWorkflowDefinition&     definition,
                                                                               const RimWorkflowDefinitionEdge& edge )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );

    RimWorkflowDefinition result = definition;
    if ( std::erase_if( result.edges, [&edge]( const RimWorkflowDefinitionEdge& existing ) { return existing.sameConnection( edge ); } ) == 0 )
        return std::unexpected( "The connection does not exist" );
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// Rename the key of a member of a `dict[str, T]` input
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setCollectKey( const RimWorkflowDefinition&     definition,
                                                                                  const RimWorkflowDefinitionEdge& edge,
                                                                                  const QString&                   key )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    const QString trimmedKey = key.trimmed();
    if ( trimmedKey.isEmpty() ) return std::unexpected( "The key cannot be empty" );

    RimWorkflowDefinition result = definition;
    auto                  it =
        std::find_if( result.edges.begin(), result.edges.end(), [&edge]( const auto& existing ) { return existing.sameConnection( edge ); } );
    if ( it == result.edges.end() ) return std::unexpected( "The connection does not exist" );
    if ( it->collect != RimWorkflowDefinitionEdge::Collect::Dict ) return std::unexpected( "The connection is not a keyed member" );

    for ( const auto& other : result.edges )
    {
        if ( &other != &*it && other.collect == RimWorkflowDefinitionEdge::Collect::Dict && other.to == it->to &&
             other.input == it->input && other.key == trimmedKey )
            return std::unexpected( QString( "Input '%1' already has a member with key '%2'" ).arg( it->input, trimmedKey ) );
    }
    it->key = trimmedKey;
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Move a member of a `list[T]` input, or an alternative of a `first_of` input, `delta` positions
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult
    RimWorkflowDefinitionTools::moveCollectMember( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionEdge& edge, int delta )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );

    const auto current = std::find_if( definition.edges.begin(),
                                       definition.edges.end(),
                                       [&edge]( const auto& existing ) { return existing.sameConnection( edge ); } );
    if ( current == definition.edges.end() || current->collect == RimWorkflowDefinitionEdge::Collect::None )
        return std::unexpected( "The connection is not a collected member" );
    const auto kind = current->collect;

    RimWorkflowDefinition result = definition;
    std::vector<size_t>   members;
    size_t                position = 0;
    bool                  found    = false;
    for ( size_t i = 0; i < result.edges.size(); ++i )
    {
        const auto& existing = result.edges[i];
        if ( existing.to != edge.to || existing.input != edge.input || existing.collect != kind ) continue;
        if ( existing.sameConnection( edge ) )
        {
            position = members.size();
            found    = true;
        }
        members.push_back( i );
    }
    if ( !found ) return std::unexpected( "The connection is not a collected member" );

    const int target = static_cast<int>( position ) + delta;
    if ( target < 0 || target >= static_cast<int>( members.size() ) ) return std::unexpected( "The member cannot be moved further" );
    std::swap( result.edges[members[position]], result.edges[members[static_cast<size_t>( target )]] );
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Config field schema of the mapping a mapped task runs over: a `dict[str, Value]`, where the
/// value type is the type of the `value_as` input
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowDefinitionTools::mapOverSchema( const RimWorkflowDefinition& definition, const QString& nodeName )
{
    const auto* node = definition.findNode( nodeName );
    if ( !node || !node->map ) return {};

    return RimWorkflowDefinitionInternal::mapOverField( definition, *node ).toJson();
}

RimWorkflowConfigField RimWorkflowDefinitionInternal::mapOverField( const RimWorkflowDefinition&     definition,
                                                                    const RimWorkflowDefinitionNode& node )
{
    const auto             inputSchema = definition.taskType( node.taskId ).inputSchema();
    const auto&            map         = *node.map;
    RimWorkflowConfigField entry;
    entry.name         = map.over;
    entry.type         = "object";
    entry.required     = true;
    entry.mapOver      = true;
    entry.defaultValue = definition.inputs.value( node.name ).value( map.over );

    QString valueType = "Any";
    if ( !map.valueAs.isEmpty() )
    {
        const auto value          = RimWorkflowSchemaTools::configField( map.valueAs, inputSchema, {}, {} );
        entry.valueType           = value.type;
        entry.valueResinsightType = value.resinsightType;
        entry.valueFormat         = value.format;

        const QJsonObject property = inputSchema.value( "properties" ).toObject().value( map.valueAs ).toObject();
        valueType                  = RimWorkflowPortCompatibility::typeName( property, inputSchema );
        entry.icon                 = RimWorkflowPortCompatibility::iconResource( property, inputSchema );
    }
    entry.typeName = QString( "dict[str, %1]" ).arg( valueType );
    entry.description =
        QString( "The items '%1' runs for; each key is passed as '%2' and each value as '%3'" ).arg( node.name, map.keyAs, map.valueAs );
    return entry;
}

//--------------------------------------------------------------------------------------------------
/// Run a task once per item of a mapping, or remove the map with std::nullopt
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setTaskMap( const RimWorkflowDefinition&             definition,
                                                                               const QString&                           nodeName,
                                                                               const std::optional<RimWorkflowTaskMap>& map )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    const auto* node = definition.findNode( nodeName );
    if ( !node ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );

    RimWorkflowDefinition result = definition;
    auto*                 target = result.findNode( nodeName );
    QJsonObject           values = result.inputs.value( nodeName );
    if ( node->map ) values.remove( node->map->over );

    if ( map )
    {
        if ( auto check = checkTaskMap( definition, nodeName, *map ); !check ) return std::unexpected( check.error() );
        for ( const auto& edge : definition.incomingEdges( nodeName ) )
        {
            if ( edge.isWholeInput() )
                return std::unexpected(
                    QString( "'%1' takes its whole input from '%2'; disconnect it before mapping" ).arg( nodeName, edge.from ) );
        }

        // The key and value inputs are filled by the map
        std::erase_if( result.edges,
                       [&]( const RimWorkflowDefinitionEdge& edge )
                       { return edge.to == nodeName && ( edge.input == map->keyAs || edge.input == map->valueAs ); } );
        target->explicitConfigFields.removeAll( map->keyAs );
        target->explicitConfigFields.removeAll( map->valueAs );
        values.remove( map->keyAs );
        values.remove( map->valueAs );
        // An edited map keeps the items it runs over, also when `over` is renamed
        const QJsonObject oldValues = definition.inputs.value( nodeName );
        if ( node->map && oldValues.contains( node->map->over ) ) values[map->over] = oldValues.value( node->map->over );
    }
    target->map = map;
    result.inputs.insert( nodeName, values );

    // The output type changes to or from dict[str, Output]. Downstream connections are kept, and
    // validate() reports those that no longer fit; normalize() derives the config fields.
    result = normalize( result );
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Rename a task instance, updating connections, run conditions, the result task and the input values.
/// The old display name is dropped, so the task is labelled by its new name.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult
    RimWorkflowDefinitionTools::renameTask( const RimWorkflowDefinition& definition, const QString& oldName, const QString& newName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( !definition.findNode( oldName ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( oldName ) );
    if ( oldName == newName ) return definition;
    if ( auto valid = validateInstanceName( definition, newName, oldName ); !valid ) return std::unexpected( valid.error() );

    RimWorkflowDefinition result     = definition;
    result.findNode( oldName )->name = newName;
    labelByName( result, newName );
    for ( auto& edge : result.edges )
    {
        if ( edge.from == oldName ) edge.from = newName;
        if ( edge.to == oldName ) edge.to = newName;
    }
    for ( auto& node : result.nodes )
    {
        if ( node.when && node.when->source == oldName ) node.when->source = newName;
    }
    if ( result.resultTask == oldName ) result.resultTask = newName;

    result.inputs.insert( newName, result.inputs.take( oldName ) );
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// The display name is cleared when the name changes, so the workflow is labelled by its new name
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::renameWorkflow( const RimWorkflowDefinition& definition,
                                                                                   const QString&               newName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( !isIdentifier( newName ) )
        return std::unexpected( QString( "'%1' is not a valid workflow name; use letters, digits and underscores" ).arg( newName ) );

    RimWorkflowDefinition result = definition;
    result.name                  = newName;
    if ( newName != definition.name ) result.displayName.clear();
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Set the explicit result task. An empty name clears it (the only sink is used).
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setResultTask( const RimWorkflowDefinition& definition,
                                                                                  const QString&               nodeName )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( !nodeName.isEmpty() && !definition.findNode( nodeName ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );

    RimWorkflowDefinition result = definition;
    result.resultTask            = nodeName;
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Choose whether an optional input that is not connected is a config field
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setOptionalInputConfigured( const RimWorkflowDefinition& definition,
                                                                                               const QString&               nodeName,
                                                                                               const QString&               field,
                                                                                               bool                         configured )
{
    return setOptionalInputsConfigured( definition, nodeName, { { field, configured } } );
}

//--------------------------------------------------------------------------------------------------
/// Choose several optional inputs in one edit, so the menu can apply a multi-selection at once.
/// All fields are validated before any of them is changed.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setOptionalInputsConfigured( const RimWorkflowDefinition& definition,
                                                                                                const QString&               nodeName,
                                                                                                const QMap<QString, bool>& configuredByField )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    const auto* node = definition.findNode( nodeName );
    if ( !node ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );
    if ( configuredByField.isEmpty() ) return definition;

    const auto        taskType = definition.taskTypeForNode( nodeName );
    const QStringList defaults = nestedDefaultFields( definition, nodeName );
    for ( auto it = configuredByField.cbegin(); it != configuredByField.cend(); ++it )
    {
        const QString& field = it.key();
        const auto     port  = RimWorkflowPortCompatibility::inputPort( taskType, field );
        if ( !port || port->isWhole() ) return std::unexpected( QString( "'%1' has no input '%2'" ).arg( nodeName, field ) );
        if ( port->required )
            return std::unexpected( QString( "Input '%1' is required and always configured unless connected" ).arg( field ) );
        if ( defaults.contains( field ) )
            return std::unexpected(
                QString( "Input '%1' has a value in the nested workflow and is always configured unless connected" ).arg( field ) );
    }

    RimWorkflowDefinition result = definition;
    QStringList&          fields = result.findNode( nodeName )->explicitConfigFields;
    for ( auto it = configuredByField.cbegin(); it != configuredByField.cend(); ++it )
    {
        fields.removeAll( it.key() );
        if ( it.value() ) fields.append( it.key() );
    }
    // QMap iterates in key order; normalize() restores schema declaration order of the fields
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// Connect inputs that take a ResInsight connection to a `resinsight.connect` task, which is
/// created if the workflow has none
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinition RimWorkflowDefinitionTools::autoWireResInsightInputs( const RimWorkflowDefinition&  definition,
                                                                            const RimWorkflowTaskCatalog& catalog,
                                                                            const QString&                nodeName )
{
    const auto* node = definition.findNode( nodeName );
    if ( !node || node->taskId == connectTaskId ) return definition;

    auto connectType = catalog.taskType( connectTaskId );
    if ( connectType.isEmpty() ) connectType = definition.taskType( connectTaskId );
    if ( connectType.isEmpty() ) return definition;

    const QJsonObject connectOutput = connectType.outputSchema();
    if ( !connectOutput.contains( "x-ri-python-type" ) ) return definition;
    const RimWorkflowPort produced{ .schema = connectOutput, .rootSchema = connectOutput };

    const auto  incoming = definition.incomingEdges( nodeName );
    QStringList wiredInputs;
    for ( const auto& edge : incoming )
        wiredInputs.append( edge.input );

    // Only inputs declared with the connection type; untyped (Any) inputs are left alone
    auto takesConnection = [&produced]( const RimWorkflowPort& port )
    {
        const QJsonObject resolved = RimWorkflowSchemaTools::resolveReferences( port.schema, port.rootSchema );
        return port.required && resolved.contains( "x-ri-python-type" ) && RimWorkflowPortCompatibility::isCompatible( produced, port );
    };

    QStringList inputsToWire;
    const auto  ports = RimWorkflowPortCompatibility::inputPorts( definition.taskTypeForNode( nodeName ) );
    for ( const auto& port : ports )
    {
        if ( port.isWhole() || wiredInputs.contains( port.name ) || !takesConnection( port ) ) continue;
        inputsToWire.append( port.name );
    }
    const bool wireWhole = inputsToWire.isEmpty() && incoming.empty() && ports.size() == 1 && takesConnection( ports.front() );
    if ( inputsToWire.isEmpty() && !wireWhole ) return definition;

    RimWorkflowDefinition result = definition;

    QString connectName;
    for ( const auto& candidate : result.nodes )
    {
        if ( candidate.taskId == connectTaskId )
        {
            connectName = candidate.name;
            break;
        }
    }
    if ( connectName.isEmpty() )
    {
        connectName = uniqueInstanceName( result, connectType.name( "connect_to_resinsight" ) );
        result.nodes.insert( result.nodes.begin(), { .name = connectName, .taskId = connectTaskId } );
        result.taskTypes.insert( connectTaskId, connectType );
        result.inputs.insert( connectName, QJsonObject() );
    }

    if ( wireWhole ) result.edges.push_back( { .from = connectName, .to = nodeName } );
    for ( const QString& input : inputsToWire )
        result.edges.push_back( { .from = connectName, .to = nodeName, .input = input } );
    return result;
}

//--------------------------------------------------------------------------------------------------
/// Output fields of a task that a run condition can test
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowDefinitionTools::guardFields( const RimWorkflowDefinition& definition, const QString& sourceName )
{
    const auto* node = definition.findNode( sourceName );
    if ( !node ) return {};
    return RimWorkflowSchemaTools::propertyNames( definition.taskType( node->taskId ).outputSchema() );
}

//--------------------------------------------------------------------------------------------------
/// Schema of the output field a run condition tests, with the `$defs` of the output schema. An
/// empty field is the branch of a switch task.
//--------------------------------------------------------------------------------------------------
QJsonObject
    RimWorkflowDefinitionTools::guardFieldSchema( const RimWorkflowDefinition& definition, const QString& sourceName, const QString& field )
{
    const auto* node = definition.findNode( sourceName );
    if ( !node ) return {};
    const QJsonObject outputSchema = definition.taskType( node->taskId ).outputSchema();
    const QJsonObject property =
        outputSchema.value( "properties" ).toObject().value( field.isEmpty() ? RimWorkflowTaskType::branchField : field ).toObject();
    if ( property.isEmpty() ) return {};

    QJsonObject result = RimWorkflowSchemaTools::resolveReferences( property, outputSchema );
    if ( outputSchema.contains( "$defs" ) ) result["$defs"] = outputSchema.value( "$defs" );
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::guardValueText( const QJsonValue& value )
{
    if ( value.isBool() ) return value.toBool() ? "true" : "false";
    if ( value.isDouble() ) return QString::number( value.toDouble() );
    if ( value.isNull() || value.isUndefined() ) return "None";
    return value.toString();
}

//--------------------------------------------------------------------------------------------------
/// Values typed as `a, "b, c", 2`: JSON scalars where the field is not a string, strings otherwise.
/// Commas inside double quotes do not separate values, and a quoted value is always a string.
//--------------------------------------------------------------------------------------------------
QJsonArray RimWorkflowDefinitionTools::guardValuesFromText( const QString& text, const QJsonObject& fieldSchema )
{
    QStringList tokens;
    QString     token;
    bool        inQuotes = false;
    for ( qsizetype i = 0; i < text.size(); ++i )
    {
        const QChar c = text.at( i );
        if ( inQuotes && c == '\\' && i + 1 < text.size() )
        {
            token += c;
            token += text.at( ++i );
            continue;
        }
        if ( c == '"' ) inQuotes = !inQuotes;
        if ( c == ',' && !inQuotes )
        {
            tokens.append( token );
            token.clear();
            continue;
        }
        token += c;
    }
    tokens.append( token );

    bool stringField = fieldSchema.value( "type" ).toString() == "string";
    if ( !fieldSchema.contains( "type" ) )
    {
        // A string Literal has only enum/const; every value must be a string
        QJsonArray allowed = fieldSchema.value( "enum" ).toArray();
        if ( fieldSchema.contains( "const" ) ) allowed.append( fieldSchema.value( "const" ) );
        stringField = !allowed.isEmpty() && std::ranges::all_of( allowed, []( const QJsonValue& v ) { return v.isString(); } );
    }
    QJsonArray values;
    for ( const QString& part : tokens )
    {
        const QString trimmed = part.trimmed();
        if ( trimmed.isEmpty() ) continue;

        const QJsonDocument document = QJsonDocument::fromJson( ( "[" + trimmed + "]" ).toUtf8() );
        const bool          parsed   = document.isArray() && document.array().size() == 1;
        const bool          quoted   = trimmed.size() > 1 && trimmed.startsWith( '"' ) && trimmed.endsWith( '"' );
        if ( quoted )
            values.append( parsed ? document.array().first() : QJsonValue( trimmed.mid( 1, trimmed.size() - 2 ) ) );
        else if ( !stringField && parsed )
            values.append( document.array().first() );
        else
            values.append( trimmed );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
/// The text that `guardValuesFromText` reads back as `values`. Strings are quoted only when needed.
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::guardValuesToText( const QJsonArray& values, const QJsonObject& fieldSchema )
{
    QStringList texts;
    for ( const QJsonValue& value : values )
    {
        if ( value.isString() && guardValuesFromText( value.toString(), fieldSchema ) == QJsonArray{ value } )
        {
            texts.append( value.toString() );
            continue;
        }
        const QByteArray json = QJsonDocument( QJsonArray{ value } ).toJson( QJsonDocument::Compact );
        texts.append( QString::fromUtf8( json.mid( 1, json.size() - 2 ) ) );
    }
    return texts.join( ", " );
}

//--------------------------------------------------------------------------------------------------
/// Short text shown on the control edge of a run condition
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::guardLabel( const RimWorkflowTaskGuard& guard )
{
    using Op = RimWorkflowTaskGuard::Op;
    QStringList values;
    for ( const QJsonValue& value : guard.values )
        values.append( guardValueText( value ) );

    const QString field = guard.isSwitchBranch() ? RimWorkflowTaskType::branchField : guard.field;
    switch ( guard.op )
    {
        case Op::Case:
            return values.join( ", " );
        case Op::Otherwise:
            return "otherwise";
        case Op::Equals:
            return QString( "%1 = %2" ).arg( field, values.value( 0 ) );
        case Op::In:
            return QString( "%1 in {%2}" ).arg( field, values.join( ", " ) );
        case Op::Truthy:
            return field;
        case Op::Falsy:
            return "not " + field;
    }
    return {};
}

//--------------------------------------------------------------------------------------------------
/// Label of the alternative at a 1-based position of a `first_of` input: 1st, 2nd, ...
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDefinitionTools::firstOfLabel( int position )
{
    // Two-letter ordinal suffixes for 0 (and 4-9, 11-13), 1, 2 and 3
    const QString suffixes = "thstndrd";

    const int lastTwo = position % 100;
    const int index   = ( lastTwo >= 11 && lastTwo <= 13 ) || position % 10 > 3 ? 0 : position % 10;
    return QString::number( position ) + suffixes.mid( 2 * index, 2 );
}

//--------------------------------------------------------------------------------------------------
/// Run a task only when a condition holds, or always with std::nullopt
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::setTaskGuard( const RimWorkflowDefinition&               definition,
                                                                                 const QString&                             nodeName,
                                                                                 const std::optional<RimWorkflowTaskGuard>& guard )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( !definition.findNode( nodeName ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );
    if ( guard )
    {
        if ( auto check = checkTaskGuard( definition, nodeName, *guard ); !check ) return std::unexpected( check.error() );
    }

    RimWorkflowDefinition result      = definition;
    result.findNode( nodeName )->when = guard;
    return normalize( result );
}

//--------------------------------------------------------------------------------------------------
/// Add an alternative to a connected input (`first_of` in YAML): the input takes the output of the
/// first alternative whose task ran. An existing plain connection becomes the first alternative.
//--------------------------------------------------------------------------------------------------
RimWorkflowDefinitionTools::EditResult RimWorkflowDefinitionTools::addFirstOfMember( const RimWorkflowDefinition&     definition,
                                                                                     const RimWorkflowDefinitionEdge& edge )
{
    if ( !definition.editable ) return std::unexpected( "The workflow is read-only" );
    if ( edge.input.isEmpty() ) return std::unexpected( "Alternatives (first of) need a named input" );
    if ( edge.from == edge.to ) return std::unexpected( "A task cannot be connected to itself" );
    for ( const QString& name : { edge.from, edge.to } )
    {
        if ( !definition.findNode( name ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( name ) );
    }

    bool hasExisting = false;
    for ( const auto& existing : definition.incomingEdges( edge.to ) )
    {
        if ( existing.input != edge.input ) continue;
        if ( existing.isCollected() )
            return std::unexpected( QString( "Input '%1' collects members and cannot take alternatives" ).arg( edge.input ) );
        if ( existing.sameConnection( edge ) )
            return std::unexpected( QString( "%1 is already connected to %2.%3" ).arg( edge.from, edge.to, edge.input ) );
        hasExisting = true;
    }
    if ( !hasExisting ) return std::unexpected( QString( "Input '%1' has no connection to add an alternative to" ).arg( edge.input ) );

    RimWorkflowDefinitionEdge member{ .from = edge.from, .output = edge.output, .to = edge.to, .input = edge.input };
    member.collect = RimWorkflowDefinitionEdge::Collect::FirstOf;
    if ( auto check = RimWorkflowPortCompatibility::checkFirstOfMember( definition, member ); !check )
        return std::unexpected( check.error() );
    if ( RimWorkflowPortCompatibility::wouldCreateCycle( definition, edge.from, edge.to ) )
        return std::unexpected( "The connection would create a cycle" );

    RimWorkflowDefinition result   = definition;
    auto                  insertAt = result.edges.end();
    for ( auto it = result.edges.begin(); it != result.edges.end(); ++it )
    {
        if ( it->to == edge.to && it->input == edge.input )
        {
            it->collect = RimWorkflowDefinitionEdge::Collect::FirstOf;
            insertAt    = std::next( it );
        }
    }
    // Keep the alternatives of an input together, after the existing ones
    result.edges.insert( insertAt, member );
    return normalize( result );
}
