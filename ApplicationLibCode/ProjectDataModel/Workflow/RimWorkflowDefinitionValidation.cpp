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
#include "RimWorkflowDependencies.h"
#include "RimWorkflowPortCompatibility.h"
#include "RimWorkflowSchemaTools.h"

#include <QMap>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace
{
using RimWorkflowDefinitionInternal::collectName;
using RimWorkflowDefinitionInternal::stringList;

void addIssue( std::vector<RimWorkflowIssue>& issues, const QString& task, const QString& field, const QString& message, bool isError = true )
{
    RimWorkflowIssue issue{ .task     = task,
                            .field    = field,
                            .severity = isError ? RimWorkflowIssue::Severity::Error : RimWorkflowIssue::Severity::Warning,
                            .message  = message };
    if ( std::find( issues.begin(), issues.end(), issue ) == issues.end() ) issues.push_back( issue );
}

QString directAndMembersMessage( const QString& input, bool firstOf )
{
    return firstOf ? QString( "Input '%1' has both a direct connection and alternatives (first of)" ).arg( input )
                   : QString( "Input '%1' has both a direct connection and collected members" ).arg( input );
}

void validateConnections( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionNode& node, std::vector<RimWorkflowIssue>& issues )
{
    const auto                 incoming   = definition.incomingEdges( node.name );
    int                        wholeCount = 0;
    QSet<QString>              fieldInputs;
    QMap<QString, QString>     collectKinds;
    QMap<QString, QStringList> collectKeys;
    QMap<QString, int>         firstOfCounts;
    for ( const auto& edge : incoming )
    {
        if ( edge.isWholeInput() )
        {
            ++wholeCount;
            continue;
        }
        if ( edge.isCollected() || edge.isFirstOf() )
        {
            const QString kind = collectName( edge.collect );
            if ( fieldInputs.contains( edge.input ) && !collectKinds.contains( edge.input ) )
                addIssue( issues, node.name, edge.input, directAndMembersMessage( edge.input, edge.isFirstOf() ) );
            if ( collectKinds.contains( edge.input ) && collectKinds.value( edge.input ) != kind )
            {
                const bool firstOf = edge.isFirstOf() ||
                                     collectKinds.value( edge.input ) == collectName( RimWorkflowDefinitionEdge::Collect::FirstOf );
                const QString message = firstOf
                                            ? QString( "Input '%1' mixes alternatives (first of) with collected members" ).arg( edge.input )
                                            : QString( "Input '%1' mixes list and keyed members" ).arg( edge.input );
                addIssue( issues, node.name, edge.input, message );
            }
            collectKinds.insert( edge.input, kind );
            if ( edge.isFirstOf() ) firstOfCounts[edge.input]++;
            if ( edge.collect == RimWorkflowDefinitionEdge::Collect::Dict )
            {
                if ( edge.key.isEmpty() )
                    addIssue( issues, node.name, edge.input, QString( "A member of input '%1' has no key" ).arg( edge.input ) );
                else if ( collectKeys[edge.input].contains( edge.key ) )
                    addIssue( issues, node.name, edge.input, QString( "Duplicate key '%1' in input '%2'" ).arg( edge.key, edge.input ) );
                collectKeys[edge.input].append( edge.key );
            }
            fieldInputs.insert( edge.input );
            continue;
        }
        if ( collectKinds.contains( edge.input ) )
            addIssue( issues,
                      node.name,
                      edge.input,
                      directAndMembersMessage( edge.input,
                                               collectKinds.value( edge.input ) == collectName( RimWorkflowDefinitionEdge::Collect::FirstOf ) ) );
        else if ( fieldInputs.contains( edge.input ) )
            addIssue( issues, node.name, edge.input, QString( "Input '%1' has more than one connection" ).arg( edge.input ) );
        fieldInputs.insert( edge.input );
    }
    for ( auto it = firstOfCounts.begin(); it != firstOfCounts.end(); ++it )
    {
        if ( it.value() < 2 )
            addIssue( issues,
                      node.name,
                      it.key(),
                      QString( "Input '%1' has a single alternative; first of needs at least two connections" ).arg( it.key() ) );
    }
    if ( wholeCount > 1 ) addIssue( issues, node.name, {}, "The whole input has more than one connection" );
    if ( wholeCount > 0 && !fieldInputs.isEmpty() )
        addIssue( issues, node.name, {}, "The task takes both its whole input and individual input fields from other tasks" );
    if ( wholeCount > 1 || ( wholeCount > 0 && !fieldInputs.isEmpty() ) ) return;

    for ( const auto& edge : incoming )
    {
        if ( !definition.findNode( edge.from ) ) continue;
        if ( edge.isCollected() || edge.isFirstOf() )
        {
            auto check = edge.isFirstOf() ? RimWorkflowPortCompatibility::checkFirstOfMember( definition, edge )
                                          : RimWorkflowPortCompatibility::checkCollectMember( definition, edge );
            if ( !check ) addIssue( issues, node.name, edge.input, check.error() );
            continue;
        }
        RimWorkflowDefinition others = definition;
        std::erase( others.edges, edge );
        auto check = RimWorkflowPortCompatibility::resolveConnection( others, edge.from, edge.output, edge.to, edge.input );
        if ( !check )
            addIssue( issues, node.name, edge.input, check.error() );
        else if ( check->isCollected() )
            addIssue( issues,
                      node.name,
                      edge.input,
                      QString( "%1 is a single member of input '%2'; it must be collected" ).arg( edge.from, edge.input ) );
    }
}

bool sameValue( const QJsonValue& a, const QJsonValue& b )
{
    if ( a.isDouble() && b.isDouble() ) return a.toDouble() == b.toDouble();
    return a == b;
}

bool containsValue( const QJsonArray& values, const QJsonValue& value )
{
    return std::any_of( values.begin(), values.end(), [&value]( const QJsonValue& item ) { return sameValue( item, value ); } );
}

bool labelIsTruthy( const QJsonValue& label )
{
    if ( label.isBool() ) return label.toBool();
    if ( label.isDouble() ) return label.toDouble() != 0.0;
    if ( label.isString() ) return !label.toString().isEmpty();
    return !label.isNull();
}

QJsonArray schemaOptions( const QJsonObject& schema, const QJsonObject& rootSchema )
{
    const QJsonObject resolved = RimWorkflowSchemaTools::resolveReferences( schema, rootSchema );
    QJsonArray        options;
    for ( const char* unionKey : { "anyOf", "oneOf" } )
    {
        for ( const QJsonValue& option : resolved.value( unionKey ).toArray() )
            options.append( RimWorkflowSchemaTools::resolveReferences( option.toObject(), rootSchema ) );
    }
    if ( options.isEmpty() ) options.append( resolved );
    return options;
}

// Mirrors taskmaestro: only bool, boolean literals and optional fields can be truthy or falsy
bool acceptsTruthiness( const QJsonObject& schema, const QJsonObject& rootSchema )
{
    const QJsonArray options = schemaOptions( schema, rootSchema );
    if ( options.size() > 1 )
        return std::any_of( options.begin(),
                            options.end(),
                            []( const QJsonValue& option ) { return option.toObject().value( "type" ) == "null"; } );

    const QJsonObject option = options.at( 0 ).toObject();
    if ( option.contains( "enum" ) )
    {
        const QJsonArray values = option.value( "enum" ).toArray();
        return std::all_of( values.begin(), values.end(), []( const QJsonValue& value ) { return value.isBool(); } );
    }
    if ( option.value( "type" ).isArray() ) return option.value( "type" ).toArray().contains( QJsonValue( "null" ) );
    return !option.contains( "type" ) || option.value( "type" ) == "boolean" || option.value( "type" ) == "null";
}

bool valueMatchesSchema( const QJsonValue& value, const QJsonObject& schema, const QJsonObject& rootSchema )
{
    for ( const QJsonValue& item : schemaOptions( schema, rootSchema ) )
    {
        const QJsonObject option = item.toObject();
        if ( option.contains( "enum" ) )
        {
            if ( containsValue( option.value( "enum" ).toArray(), value ) ) return true;
            continue;
        }
        if ( option.contains( "const" ) )
        {
            if ( sameValue( option.value( "const" ), value ) ) return true;
            continue;
        }

        QStringList types;
        if ( option.value( "type" ).isArray() )
            types = stringList( option.value( "type" ) );
        else if ( option.contains( "type" ) )
            types.append( option.value( "type" ).toString() );
        if ( types.isEmpty() ) return true;
        for ( const QString& type : types )
        {
            const bool matches = ( type == "string" && value.isString() ) || ( type == "boolean" && value.isBool() ) ||
                                 ( type == "number" && value.isDouble() ) ||
                                 ( type == "integer" && value.isDouble() && value.toDouble() == std::floor( value.toDouble() ) ) ||
                                 ( type == "null" && value.isNull() ) || type == "object" || type == "array";
            if ( matches ) return true;
        }
    }
    return false;
}

// Every branch of a switch needs a task, and `otherwise` must be able to match
void validateSwitchCoverage( const RimWorkflowDefinition&     definition,
                             const RimWorkflowDefinitionNode& switchNode,
                             std::vector<RimWorkflowIssue>&   issues )
{
    using Op                = RimWorkflowTaskGuard::Op;
    const QJsonArray labels = definition.taskType( switchNode.taskId ).switchBranches();
    if ( labels.isEmpty() || switchNode.map ) return;

    bool       guarded      = false;
    bool       hasOtherwise = false;
    QJsonArray claimed;
    for ( const auto& node : definition.nodes )
    {
        if ( !node.when || node.when->source != switchNode.name ) continue;
        if ( !node.when->isSwitchBranch() && node.when->field != RimWorkflowTaskType::branchField ) continue;
        guarded = true;
        switch ( node.when->op )
        {
            case Op::Otherwise:
                hasOtherwise = true;
                break;
            case Op::Truthy:
            case Op::Falsy:
                for ( const QJsonValue& label : labels )
                {
                    if ( labelIsTruthy( label ) == ( node.when->op == Op::Truthy ) ) claimed.append( label );
                }
                break;
            default:
                for ( const QJsonValue& value : node.when->values )
                    claimed.append( value );
        }
    }
    if ( !guarded ) return;

    QStringList unclaimed;
    for ( const QJsonValue& label : labels )
    {
        if ( !containsValue( claimed, label ) ) unclaimed.append( RimWorkflowDefinitionTools::guardValueText( label ) );
    }
    if ( !hasOtherwise && !unclaimed.isEmpty() )
    {
        addIssue( issues,
                  switchNode.name,
                  {},
                  QString( "Switch '%1' has no task for branch %2; add a run condition with this case, or otherwise" )
                      .arg( switchNode.name, unclaimed.join( ", " ) ) );
    }
    if ( hasOtherwise && unclaimed.isEmpty() )
    {
        addIssue( issues,
                  switchNode.name,
                  {},
                  QString( "Otherwise on switch '%1' can never match: every branch already has a case" ).arg( switchNode.name ) );
    }
}

void validateGuard( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionNode& node, std::vector<RimWorkflowIssue>& issues )
{
    if ( !node.when ) return;
    RimWorkflowDefinition others = definition;
    others.findNode( node.name )->when.reset();
    auto check = RimWorkflowDefinitionTools::checkTaskGuard( others, node.name, *node.when );
    if ( !check ) addIssue( issues, node.name, {}, check.error() );
}

void validateMap( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionNode& node, std::vector<RimWorkflowIssue>& issues )
{
    if ( !node.map ) return;
    auto check = RimWorkflowDefinitionTools::checkTaskMap( definition, node.name, *node.map );
    if ( !check ) addIssue( issues, node.name, node.map->over, check.error() );
}

void validateInputs( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionNode& node, std::vector<RimWorkflowIssue>& issues )
{
    const auto        taskType = definition.taskTypeForNode( node.name );
    const QStringList covered  = RimWorkflowDefinitionTools::coveredInputFields( definition, node.name );
    const auto        incoming = definition.incomingEdges( node.name );

    bool hasFieldIssue    = false;
    bool hasWorkflowInput = false;
    for ( const auto& port : RimWorkflowPortCompatibility::inputPorts( taskType ) )
    {
        if ( port.isWhole() || !port.required || covered.contains( port.name ) || node.configFields.contains( port.name ) ) continue;
        if ( port.object && !port.configurable )
        {
            // An unconnected object is an input of the task running this workflow as a nested workflow
            hasWorkflowInput = true;
            continue;
        }
        const QString message = port.configurable ? QString( "Input '%1' is required; connect or configure it" ).arg( port.name )
                                                  : QString( "Input '%1' (%2) must be connected" ).arg( port.name, port.typeName );
        addIssue( issues, node.name, port.name, message );
        hasFieldIssue = true;
    }

    const QJsonObject inputSchema = taskType.inputSchema();
    const bool        hasFields   = !inputSchema.value( "properties" ).toObject().isEmpty();
    if ( incoming.empty() && hasFields && node.configFields.isEmpty() && !hasFieldIssue && !hasWorkflowInput && !node.map )
    {
        const QString message =
            RimWorkflowPortCompatibility::inputPorts( taskType ).size() > 1
                ? QString( "No inputs are connected or configured; configure an optional input or connect the task" )
                : QString( "The input (%1) must be connected" ).arg( RimWorkflowPortCompatibility::typeName( inputSchema, inputSchema ) );
        addIssue( issues, node.name, {}, message );
    }

    const QJsonObject properties = inputSchema.value( "properties" ).toObject();
    for ( const QString& field : node.configFields )
    {
        if ( !properties.contains( field ) )
            addIssue( issues, node.name, field, QString( "Configured field '%1' is not an input of the task" ).arg( field ) );
    }
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// Checks that a map fits the task: the key and value fields are inputs of the task, and `over`
/// is a new config field name
//--------------------------------------------------------------------------------------------------
std::expected<void, QString>
    RimWorkflowDefinitionTools::checkTaskMap( const RimWorkflowDefinition& definition, const QString& nodeName, const RimWorkflowTaskMap& map )
{
    const auto* node = definition.findNode( nodeName );
    if ( !node ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );

    if ( !isIdentifier( map.over ) ) return std::unexpected( QString( "'%1' is not a valid name for the mapping" ).arg( map.over ) );
    if ( map.keyAs.isEmpty() || map.valueAs.isEmpty() ) return std::unexpected( "Choose the inputs that receive the key and the value" );
    if ( map.keyAs == map.valueAs ) return std::unexpected( "The same input cannot receive both the key and the value" );
    if ( map.errorMode != "fail_fast" && map.errorMode != "collect_all" )
        return std::unexpected( QString( "Unknown error mode '%1'" ).arg( map.errorMode ) );

    const auto taskType = definition.taskType( node->taskId );
    if ( taskType.isEmpty() ) return {};

    const QJsonObject inputSchema = taskType.inputSchema();
    const QJsonObject properties  = inputSchema.value( "properties" ).toObject();
    for ( const QString& field : { map.keyAs, map.valueAs } )
    {
        if ( !properties.contains( field ) ) return std::unexpected( QString( "'%1' has no input '%2'" ).arg( nodeName, field ) );
    }
    if ( properties.contains( map.over ) )
        return std::unexpected( QString( "'%1' is an input of '%2'; choose another name for the mapping" ).arg( map.over, nodeName ) );

    const QJsonObject keySchema = properties.value( map.keyAs ).toObject();
    const QJsonObject strSchema{ { "type", "string" } };
    if ( !RimWorkflowPortCompatibility::isCompatible( strSchema, strSchema, keySchema, inputSchema ) )
        return std::unexpected( QString( "Input '%1' receives the key and must accept a string" ).arg( map.keyAs ) );
    return {};
}

//--------------------------------------------------------------------------------------------------
/// Checks a run condition of a task, mirroring the checks of taskmaestro
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> RimWorkflowDefinitionTools::checkTaskGuard( const RimWorkflowDefinition& definition,
                                                                         const QString&               nodeName,
                                                                         const RimWorkflowTaskGuard&  guard )
{
    using Op = RimWorkflowTaskGuard::Op;

    if ( !definition.findNode( nodeName ) ) return std::unexpected( QString( "Unknown task '%1'" ).arg( nodeName ) );
    const auto* source = definition.findNode( guard.source );
    if ( !source ) return std::unexpected( QString( "The run condition refers to unknown task '%1'" ).arg( guard.source ) );
    if ( guard.malformedRef ) return std::unexpected( "A field condition must refer to a task and an output field" );
    if ( guard.source == nodeName ) return std::unexpected( "A task cannot depend on its own output" );
    if ( source->map ) return std::unexpected( QString( "The run condition cannot refer to the mapped task '%1'" ).arg( guard.source ) );

    RimWorkflowDefinition others = definition;
    others.findNode( nodeName )->when.reset();
    if ( RimWorkflowPortCompatibility::wouldCreateCycle( others, guard.source, nodeName ) )
        return std::unexpected( "The run condition would create a cycle" );

    const auto sourceType = definition.taskType( source->taskId );
    if ( sourceType.isEmpty() ) return {};

    const bool isSwitch = sourceType.isSwitch();
    const bool isBranch = isSwitch && ( guard.isSwitchBranch() || guard.field == RimWorkflowTaskType::branchField );
    if ( guard.isSwitchBranch() && !isSwitch )
        return std::unexpected( QString( "'%1' is not a switch task; choose an output field to test" ).arg( guard.source ) );
    if ( guard.op == Op::Otherwise && !isBranch )
        return std::unexpected( QString( "Otherwise requires a switch task, but '%1' is not one" ).arg( guard.source ) );
    if ( guard.op == Op::Case && !guard.isSwitchBranch() ) return std::unexpected( "A case refers to the branch of a switch task" );

    const QJsonObject outputSchema = sourceType.outputSchema();
    const QString     field        = guard.isSwitchBranch() ? RimWorkflowTaskType::branchField : guard.field;
    if ( !outputSchema.value( "properties" ).toObject().contains( field ) )
        return std::unexpected( QString( "'%1' has no output field '%2'" ).arg( guard.source, field ) );
    const QJsonObject property = outputSchema.value( "properties" ).toObject().value( field ).toObject();
    const QString     target   = guard.isSwitchBranch() ? guard.source : guard.source + "." + field;

    switch ( guard.op )
    {
        case Op::Otherwise:
            return {};
        case Op::Truthy:
        case Op::Falsy:
            if ( !acceptsTruthiness( property, outputSchema ) )
            {
                return std::unexpected( QString( "%1 is %2; true/false conditions need a bool or optional field" )
                                            .arg( target, RimWorkflowPortCompatibility::typeName( property, outputSchema ) ) );
            }
            return {};
        case Op::Equals:
            if ( guard.values.size() != 1 ) return std::unexpected( "Choose the value to compare with" );
            break;
        default:
            if ( guard.values.isEmpty() ) return std::unexpected( isBranch ? "Choose at least one branch" : "Choose at least one value" );
    }

    const QJsonArray labels = isBranch ? sourceType.switchBranches() : QJsonArray();
    for ( const QJsonValue& value : guard.values )
    {
        const bool valid = labels.isEmpty() ? valueMatchesSchema( value, property, outputSchema ) : containsValue( labels, value );
        if ( !valid )
        {
            return std::unexpected(
                QString( "%1 is not a valid value of %2 (%3)" )
                    .arg( guardValueText( value ), target, RimWorkflowPortCompatibility::typeName( property, outputSchema ) ) );
        }
    }
    return {};
}

//--------------------------------------------------------------------------------------------------
/// Static checks that do not need Python. `taskmaestro workflow describe` has the final say.
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflowIssue> RimWorkflowDefinitionTools::validate( const RimWorkflowDefinition& definition )
{
    std::vector<RimWorkflowIssue> issues;
    if ( !isIdentifier( definition.name ) )
        addIssue( issues, {}, {}, QString( "'%1' is not a valid workflow name" ).arg( definition.name ) );
    if ( definition.nodes.empty() )
    {
        addIssue( issues, {}, {}, "The workflow has no tasks" );
        return issues;
    }

    QSet<QString> names;
    for ( const auto& node : definition.nodes )
    {
        if ( !isIdentifier( node.name ) ) addIssue( issues, node.name, {}, QString( "'%1' is not a valid task name" ).arg( node.name ) );
        if ( names.contains( node.name ) ) addIssue( issues, node.name, {}, QString( "Duplicate task name '%1'" ).arg( node.name ) );
        names.insert( node.name );
    }

    for ( const auto& edge : definition.edges )
    {
        if ( !names.contains( edge.from ) || !names.contains( edge.to ) )
            addIssue( issues, edge.to, edge.input, QString( "Connection from unknown task '%1'" ).arg( edge.from ) );
    }
    for ( const auto& node : definition.nodes )
    {
        if ( node.when && !names.contains( node.when->source ) )
            addIssue( issues, node.name, {}, QString( "The run condition refers to unknown task '%1'" ).arg( node.when->source ) );
    }
    if ( RimWorkflowDependencies::hasCycle( definition ) ) addIssue( issues, {}, {}, "The workflow contains a cycle" );

    for ( const auto& node : definition.nodes )
    {
        if ( definition.taskType( node.taskId ).isEmpty() )
        {
            if ( node.nested )
            {
                const QString reason = definition.taskTypeErrors.value( node.taskId );
                addIssue( issues,
                          node.name,
                          {},
                          reason.isEmpty() ? QString( "The nested workflow '%1' cannot be used as a task" ).arg( node.nested->workflow )
                                           : QString( "Nested workflow: %1" ).arg( reason ) );
            }
            else
                addIssue( issues, node.name, {}, QString( "Task type '%1' is not installed" ).arg( node.taskId ) );
            continue;
        }
        validateConnections( definition, node, issues );
        validateInputs( definition, node, issues );
        validateMap( definition, node, issues );
        validateGuard( definition, node, issues );
        validateSwitchCoverage( definition, node, issues );
    }

    if ( !definition.resultTask.isEmpty() && !names.contains( definition.resultTask ) )
    {
        addIssue( issues, {}, {}, QString( "The result task '%1' does not exist" ).arg( definition.resultTask ) );
    }
    else if ( definition.resultTask.isEmpty() )
    {
        const QStringList sinks = sinkTasks( definition );
        if ( sinks.size() > 1 )
            addIssue( issues,
                      {},
                      {},
                      QString( "The workflow has %1 end tasks (%2); set a result task" ).arg( sinks.size() ).arg( sinks.join( ", " ) ) );
    }
    return issues;
}
