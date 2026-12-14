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

#include "RigCaseCellResultsData.h"

//==================================================================================================
///
//==================================================================================================
RigEclipseResultCalculator::~RigEclipseResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigEclipseResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigEclipseResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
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

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RigEclipseResultCalculator::progressTitle() const
{
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigEclipseResultCalculator::ensureOutputEntries( RigCaseCellResultsData& resultsData, const std::vector<RigEclipseResultAddress>& addresses )
{
    for ( const auto& address : addresses )
    {
        if ( resultsData.findScalarResultIndexFromAddress( address ) != cvf::UNDEFINED_SIZE_T ) continue;

        const bool   needsToBeStored   = false;
        const size_t scalarResultIndex = resultsData.findOrCreateScalarResultIndex( address, needsToBeStored );
        resultsData.setMustBeCalculated( scalarResultIndex );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::vector<double>>& RigEclipseResultCalculator::outputTimeSteps( RigCaseCellResultsData&        resultsData,
                                                                               const RigEclipseResultAddress& address )
{
    ensureOutputEntries( resultsData, { address } );

    return resultsData.m_cellScalarResults[resultsData.findScalarResultIndexFromAddress( address )];
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double>& RigEclipseResultCalculator::outputValues( RigCaseCellResultsData&        resultsData,
                                                               const RigEclipseResultAddress& address,
                                                               size_t                         timeStepIndex )
{
    std::vector<std::vector<double>>& timeSteps = outputTimeSteps( resultsData, address );
    if ( timeSteps.size() <= timeStepIndex ) timeSteps.resize( timeStepIndex + 1 );

    return timeSteps[timeStepIndex];
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<double>* RigEclipseResultCalculator::inputValues( const RigCaseCellResultsData&  resultsData,
                                                                    const RigEclipseResultAddress& address,
                                                                    size_t                         timeStepIndex )
{
    const size_t scalarResultIndex = resultsData.findScalarResultIndexFromAddress( address );
    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return nullptr;

    const std::vector<std::vector<double>>& timeSteps = resultsData.m_cellScalarResults[scalarResultIndex];
    if ( timeStepIndex >= timeSteps.size() || timeSteps[timeStepIndex].empty() ) return nullptr;

    return &timeSteps[timeStepIndex];
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigEclipseCaseData* RigEclipseResultCalculator::eclipseCaseData( const RigCaseCellResultsData& resultsData )
{
    return resultsData.m_ownerCaseData;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseCaseData* RigEclipseResultCalculator::eclipseCaseData( RigCaseCellResultsData& resultsData )
{
    return resultsData.m_ownerCaseData;
}
