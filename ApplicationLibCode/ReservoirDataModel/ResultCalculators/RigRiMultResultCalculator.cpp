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

#include "RigRiMultResultCalculator.h"

#include "RiaDefines.h"
#include "RiaNncDefines.h"
#include "RiaResultNames.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"
#include "RigTransmissibilityCalcTools.h"

#include "cafAssert.h"

#include <algorithm>

static RigEclipseResultCalculatorRegistrar<RigRiMultResultCalculator> s_riMultRegistrar( "RigRiMultResultCalculator" );

using RigTransmissibilityCalcTools::staticAddress;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigRiMultResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    if ( resVarAddr.resultCatType() != RiaDefines::ResultCatType::STATIC_NATIVE ) return false;

    const auto componentNames = RigTransmissibilityCalcTools::riMultiplierNames();

    return resVarAddr.resultName() == RiaResultNames::combinedRiMultResultName() ||
           std::find( componentNames.begin(), componentNames.end(), resVarAddr.resultName() ) != componentNames.end();
}

//--------------------------------------------------------------------------------------------------
/// The combined result has no values for the cells, as the values are taken from the components. The
/// values for the non-neighbor connections are computed when the combined result is requested.
//--------------------------------------------------------------------------------------------------
void RigRiMultResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    if ( resVarAddr.resultName() == RiaResultNames::combinedRiMultResultName() )
    {
        calculateNncs( resultsData );
        return;
    }

    const size_t componentIndex =
        RigTransmissibilityCalcTools::componentIndex( RigTransmissibilityCalcTools::riMultiplierNames(), resVarAddr.resultName() );
    if ( componentIndex < RigTransmissibilityCalcTools::COMPONENT_COUNT ) calculateComponent( resultsData, componentIndex );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigRiMultResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    if ( !RigTransmissibilityCalcTools::hasCompleteTransmissibilityResults( resultsData ) ) return {};

    for ( const auto& riTransName : RigTransmissibilityCalcTools::riTransmissibilityNames() )
    {
        if ( !resultsData.hasResultEntry( staticAddress( riTransName ) ) ) return {};
    }

    std::vector<RigEclipseResultAddress> addresses;
    for ( const auto& componentName : RigTransmissibilityCalcTools::riMultiplierNames() )
    {
        addresses.push_back( staticAddress( componentName ) );
    }
    addresses.push_back( staticAddress( RiaResultNames::combinedRiMultResultName() ) );

    return addresses;
}

//--------------------------------------------------------------------------------------------------
/// The combined riTRANXYZ result is loaded to get its values for the non-neighbor connections. It has no values
/// for the cells, and is for that reason not a required input.
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigRiMultResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    const auto componentNames = RigTransmissibilityCalcTools::riMultiplierNames();

    if ( resVarAddr.resultName() == RiaResultNames::combinedRiMultResultName() )
    {
        std::vector<Dependency> dependencies;
        for ( const auto& componentName : componentNames )
        {
            dependencies.push_back( { staticAddress( componentName ), true } );
        }
        dependencies.push_back( { staticAddress( RiaResultNames::combinedRiTranResultName() ), false } );

        return dependencies;
    }

    const size_t componentIndex = RigTransmissibilityCalcTools::componentIndex( componentNames, resVarAddr.resultName() );
    if ( componentIndex >= RigTransmissibilityCalcTools::COMPONENT_COUNT ) return {};

    return { { staticAddress( RigTransmissibilityCalcTools::transmissibilityNames()[componentIndex] ), true },
             { staticAddress( RigTransmissibilityCalcTools::riTransmissibilityNames()[componentIndex] ), true } };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigRiMultResultCalculator::calculateComponent( RigCaseCellResultsData& resultsData, size_t componentIndex )
{
    // Get the needed result indices we depend on

    size_t transResultIdx =
        resultsData.findOrLoadKnownScalarResult( staticAddress( RigTransmissibilityCalcTools::transmissibilityNames()[componentIndex] ) );
    size_t riTransResultIdx =
        resultsData.findOrLoadKnownScalarResult( staticAddress( RigTransmissibilityCalcTools::riTransmissibilityNames()[componentIndex] ) );

    if ( transResultIdx == cvf::UNDEFINED_SIZE_T || resultsData.m_cellScalarResults[transResultIdx].empty() ) return;
    if ( riTransResultIdx == cvf::UNDEFINED_SIZE_T || resultsData.m_cellScalarResults[riTransResultIdx].empty() ) return;

    // Get the result index of the output

    size_t riMultResultIdx =
        resultsData.findScalarResultIndexFromAddress( staticAddress( RigTransmissibilityCalcTools::riMultiplierNames()[componentIndex] ) );
    if ( riMultResultIdx == cvf::UNDEFINED_SIZE_T ) return;

    if ( resultsData.m_cellScalarResults[riMultResultIdx].empty() ) resultsData.m_cellScalarResults[riMultResultIdx].resize( 1 );

    // Get all the actual result values

    const std::vector<double>& riTransResults = resultsData.m_cellScalarResults[riTransResultIdx][0];
    const std::vector<double>& transResults   = resultsData.m_cellScalarResults[transResultIdx][0];
    std::vector<double>&       riMultResults  = resultsData.m_cellScalarResults[riMultResultIdx][0];

    CAF_ASSERT( riTransResults.size() == transResults.size() );
    if ( riTransResults.size() != transResults.size() ) return;

    // Set up output container to correct number of results

    riMultResults.resize( transResults.size() );

    for ( size_t vIdx = 0; vIdx < transResults.size(); ++vIdx )
    {
        riMultResults[vIdx] = RigTransmissibilityCalcTools::riMult( transResults[vIdx], riTransResults[vIdx] );
    }
}

//--------------------------------------------------------------------------------------------------
/// TODO: The values for the non-neighbor connections are stored in RigNNCData, see the TODO in
/// RigEclipseResultCalculator.h
//--------------------------------------------------------------------------------------------------
void RigRiMultResultCalculator::calculateNncs( RigCaseCellResultsData& resultsData )
{
    RigNNCData* nncData = resultsData.m_ownerMainGrid->nncData();

    const RigEclipseResultAddress riCombMultEclResAddr  = staticAddress( RiaResultNames::combinedRiMultResultName() );
    const RigEclipseResultAddress riCombTransEclResAddr = staticAddress( RiaResultNames::combinedRiTranResultName() );
    const RigEclipseResultAddress combTransEclResAddr   = staticAddress( RiaResultNames::combinedTransmissibilityResultName() );

    if ( nncData->staticConnectionScalarResult( riCombMultEclResAddr ) ) return;

    const std::vector<double>* riTransResults = nncData->staticConnectionScalarResult( riCombTransEclResAddr );
    const std::vector<double>* transResults   = nncData->staticConnectionScalarResult( combTransEclResAddr );

    if ( riTransResults && transResults && ( riTransResults->size() == transResults->size() ) )
    {
        std::vector<double>& riMultResults = nncData->makeStaticConnectionScalarResult( RiaDefines::propertyNameRiCombMult() );

        nncData->setEclResultAddress( RiaDefines::propertyNameRiCombMult(), riCombMultEclResAddr );

        for ( size_t nncConIdx = 0; nncConIdx < riMultResults.size(); ++nncConIdx )
        {
            riMultResults[nncConIdx] = RigTransmissibilityCalcTools::riMult( ( *transResults )[nncConIdx], ( *riTransResults )[nncConIdx] );
        }
    }
}
