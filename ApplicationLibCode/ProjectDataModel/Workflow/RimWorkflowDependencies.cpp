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

#include "RimWorkflowDependencies.h"

#include "RimWorkflowDefinition.h"

#include <QMap>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::pair<QString, QString>> RimWorkflowDependencies::links( const RimWorkflowDefinition& definition )
{
    std::vector<std::pair<QString, QString>> links;
    links.reserve( definition.edges.size() + definition.nodes.size() );
    for ( const auto& edge : definition.edges )
        links.emplace_back( edge.from, edge.to );
    for ( const auto& node : definition.nodes )
    {
        if ( node.when ) links.emplace_back( node.when->source, node.name );
    }
    return links;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDependencies::hasCycle( const RimWorkflowDefinition& definition )
{
    const auto         dependencies = links( definition );
    QMap<QString, int> inDegree;
    for ( const auto& node : definition.nodes )
        inDegree[node.name] = 0;
    for ( const auto& [from, to] : dependencies )
    {
        if ( inDegree.contains( to ) && inDegree.contains( from ) ) inDegree[to]++;
    }

    QStringList ready;
    for ( auto it = inDegree.begin(); it != inDegree.end(); ++it )
    {
        if ( it.value() == 0 ) ready.append( it.key() );
    }
    int visited = 0;
    while ( !ready.isEmpty() )
    {
        const QString current = ready.takeLast();
        ++visited;
        for ( const auto& [from, to] : dependencies )
        {
            if ( from != current || !inDegree.contains( to ) ) continue;
            if ( --inDegree[to] == 0 ) ready.append( to );
        }
    }
    return visited != inDegree.size();
}
