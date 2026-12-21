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

namespace RimWorkflowDefinitionInternal
{
RimWorkflowConfigField             mapOverField( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionNode& node );
QStringList                        stringList( const QJsonValue& value );
QJsonObject                        mapToJson( const RimWorkflowTaskMap& map );
QJsonObject                        issueToJson( const RimWorkflowIssue& issue );
QString                            collectName( RimWorkflowDefinitionEdge::Collect collect );
RimWorkflowDefinitionEdge::Collect collectFromName( const QString& name );
bool                               isFlattenedMember( const RimWorkflowDefinition& definition, const RimWorkflowDefinitionEdge& edge );
QStringList                        nestedWrapperTasks( const QJsonObject& describe );
} // namespace RimWorkflowDefinitionInternal
