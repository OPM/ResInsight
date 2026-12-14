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

#include "RigCombinedResultCalculator.h"

#include "RiaDefines.h"
#include "RiaResultNames.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseResultCalculatorRegistry.h"

#include <algorithm>

static RigEclipseResultCalculatorRegistrar<RigCombinedStaticResultCalculator>
    s_combinedStaticRegistrar( "RigCombinedStaticResultCalculator" );
static RigEclipseResultCalculatorRegistrar<RigCombinedFluxResultCalculator> s_combinedFluxRegistrar( "RigCombinedFluxResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCombinedResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    const auto results = combinedResults();

    return std::any_of( results.begin(),
                        results.end(),
                        [&resVarAddr]( const CombinedResult& result ) { return result.address == resVarAddr; } );
}

//--------------------------------------------------------------------------------------------------
/// Nothing to compute, the components are loaded as dependencies
//--------------------------------------------------------------------------------------------------
void RigCombinedResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                             const RigEclipseResultAddress& resVarAddr,
                                             size_t                         timeStepIndex ) const
{
}

//--------------------------------------------------------------------------------------------------
/// A combined result is available when all the components are available
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigCombinedResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    std::vector<RigEclipseResultAddress> addresses;

    for ( const auto& result : combinedResults() )
    {
        const bool hasAllComponents = std::all_of( result.components.begin(),
                                                   result.components.end(),
                                                   [&resultsData]( const RigEclipseResultAddress& component )
                                                   { return resultsData.hasResultEntry( component ); } );
        if ( hasAllComponents ) addresses.push_back( result.address );
    }

    return addresses;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigCombinedResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    std::vector<Dependency> dependencies;

    for ( const auto& result : combinedResults() )
    {
        if ( result.address != resVarAddr ) continue;

        for ( const auto& component : result.components )
        {
            dependencies.push_back( { component, false } );
        }
    }

    return dependencies;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigCombinedResultCalculator::CombinedResult RigCombinedResultCalculator::createCombinedResult( RiaDefines::ResultCatType   resultCatType,
                                                                                               const QString&              combinedName,
                                                                                               const std::vector<QString>& componentNames )
{
    CombinedResult result;
    result.address = RigEclipseResultAddress( resultCatType, combinedName );

    for ( const auto& componentName : componentNames )
    {
        result.components.push_back( RigEclipseResultAddress( resultCatType, componentName ) );
    }

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigCombinedResultCalculator::CombinedResult> RigCombinedStaticResultCalculator::combinedResults() const
{
    const auto resultCatType = RiaDefines::ResultCatType::STATIC_NATIVE;

    return { createCombinedResult( resultCatType, RiaResultNames::combinedTransmissibilityResultName(), { "TRANX", "TRANY", "TRANZ" } ),
             createCombinedResult( resultCatType,
                                   RiaResultNames::combinedMultResultName(),
                                   { "MULTX", "MULTX-", "MULTY", "MULTY-", "MULTZ", "MULTZ-" } ) };
}

//--------------------------------------------------------------------------------------------------
/// A request for one time step loads the components for that time step only
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigCombinedFluxResultCalculator::scope() const
{
    return Scope::SINGLE_TIME_STEP;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigCombinedResultCalculator::CombinedResult> RigCombinedFluxResultCalculator::combinedResults() const
{
    const auto resultCatType = RiaDefines::ResultCatType::DYNAMIC_NATIVE;

    return { createCombinedResult( resultCatType, RiaResultNames::combinedWaterFluxResultName(), { "FLRWATI+", "FLRWATJ+", "FLRWATK+" } ),
             createCombinedResult( resultCatType, RiaResultNames::combinedOilFluxResultName(), { "FLROILI+", "FLROILJ+", "FLROILK+" } ),
             createCombinedResult( resultCatType, RiaResultNames::combinedGasFluxResultName(), { "FLRGASI+", "FLRGASJ+", "FLRGASK+" } ) };
}
