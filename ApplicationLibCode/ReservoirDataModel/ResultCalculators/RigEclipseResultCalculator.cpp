/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2023-     Equinor ASA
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

#include "RigEclipseResultCalculator.h"

//==================================================================================================
///
//==================================================================================================
RigEclipseResultCalculator::RigEclipseResultCalculator( RigCaseCellResultsData& resultsData )
    : m_resultsData( &resultsData )
{
}

//==================================================================================================
///
//==================================================================================================
RigEclipseResultCalculator::~RigEclipseResultCalculator()
{
}

//==================================================================================================
///
//==================================================================================================
void RigEclipseResultCalculator::checkAndCreatePlaceholderEntry( const RigEclipseResultAddress& resVarAddr )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigEclipseResultCalculator::providedResults() const
{
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency> RigEclipseResultCalculator::dependencies( const RigEclipseResultAddress& resVarAddr ) const
{
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigEclipseResultCalculator::scope() const
{
    return Scope::STATIC;
}
