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

#include "RimWorkflowTaskType.h"

#include "RimWorkflowSchemaTools.h"

#include "RiaTextStringTools.h"

const QString RimWorkflowTaskType::branchField = "branch";

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowTaskType::RimWorkflowTaskType( const QJsonObject& descriptor )
    : m_descriptor( descriptor )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowTaskType::isEmpty() const
{
    return m_descriptor.isEmpty();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::id() const
{
    return m_descriptor.value( "id" ).toString();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::name( const QString& fallback ) const
{
    return m_descriptor.value( "name" ).toString( fallback );
}

//--------------------------------------------------------------------------------------------------
/// The name, or the last part of the id when the descriptor has no name. Only empty without an id.
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::nameOrId() const
{
    if ( const QString taskName = name(); !taskName.isEmpty() ) return taskName;

    const QString taskId   = id();
    const QString lastPart = taskId.mid( taskId.lastIndexOf( '.' ) + 1 );
    return lastPart.isEmpty() ? taskId : lastPart;
}

//--------------------------------------------------------------------------------------------------
/// The label of the task class: its `display_name`, or its name made readable
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::displayName() const
{
    return resolveDisplayName( m_descriptor.value( "display_name" ).toString(), nameOrId() );
}

//--------------------------------------------------------------------------------------------------
/// The `display_name` set on the task class, or empty when the descriptor only repeats the name
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::explicitDisplayName() const
{
    const QString displayName = m_descriptor.value( "display_name" ).toString().trimmed();
    return displayName == nameOrId() ? QString() : displayName;
}

//--------------------------------------------------------------------------------------------------
/// The label of a task or workflow: an explicit display name, or the identifier made readable.
/// taskmaestro reports the identifier as display name when none is set, so that counts as unset.
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::resolveDisplayName( const QString& displayName, const QString& identifier )
{
    const QString trimmed = displayName.trimmed();
    if ( !trimmed.isEmpty() && trimmed != identifier ) return trimmed;
    return RiaTextStringTools::identifierToDisplayName( identifier );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::pythonType() const
{
    return m_descriptor.value( "python_type" ).toString();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskType::description() const
{
    return m_descriptor.value( "description" ).toString();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowTaskType::inputSchema() const
{
    return m_descriptor.value( "input_schema" ).toObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowTaskType::outputSchema() const
{
    return m_descriptor.value( "output_schema" ).toObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowTaskType RimWorkflowTaskType::withSchemas( const QJsonObject& input, const QJsonObject& output ) const
{
    auto result                          = *this;
    result.m_descriptor["input_schema"]  = input;
    result.m_descriptor["output_schema"] = output;
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowTaskType::json() const
{
    return m_descriptor;
}

//--------------------------------------------------------------------------------------------------
/// A switch or condition task: its output is a `taskmaestro.conditions.Branch`
//--------------------------------------------------------------------------------------------------
bool RimWorkflowTaskType::isSwitch() const
{
    const QJsonObject schema = outputSchema();
    return schema.value( "x-ri-python-bases" ).toArray().contains( QJsonValue( "taskmaestro.conditions.Branch" ) ) &&
           schema.value( "properties" ).toObject().contains( branchField );
}

//--------------------------------------------------------------------------------------------------
/// The branch labels of a switch task, from the type of its `branch` output field: the values of a
/// Literal or an enum, or true and false for a condition task. Empty for other tasks.
//--------------------------------------------------------------------------------------------------
QJsonArray RimWorkflowTaskType::switchBranches() const
{
    if ( !isSwitch() ) return {};

    const QJsonObject schema = outputSchema();
    const QJsonObject branch =
        RimWorkflowSchemaTools::resolveReferences( schema.value( "properties" ).toObject().value( branchField ).toObject(), schema );
    if ( branch.contains( "enum" ) ) return branch.value( "enum" ).toArray();
    if ( branch.contains( "const" ) ) return QJsonArray{ branch.value( "const" ) };
    if ( branch.value( "type" ) == "boolean" ) return QJsonArray{ true, false };
    return {};
}
