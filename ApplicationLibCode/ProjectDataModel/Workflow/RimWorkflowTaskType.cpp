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
