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

#include "RigSgasResultCalculator.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"

#include "RiaPhaseTools.h"
#include "RiaResultNames.h"

//==================================================================================================
///
//==================================================================================================
RigSgasResultCalculator::~RigSgasResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
/// Only compute SGAS for two-phase gas/water models, see issue #14565
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigSgasResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    if ( !isTwoPhaseGasWater( resultsData ) ) return {};
    if ( !resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() ) ) )
        return {};

    return { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() ) };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency> RigSgasResultCalculator::dependencies( const RigCaseCellResultsData&  resultsData,
                                                                                           const RigEclipseResultAddress& resVarAddr ) const
{
    return { { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() ), true } };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigSgasResultCalculator::scope() const
{
    return Scope::SINGLE_TIME_STEP;
}

static RigEclipseResultCalculatorRegistrar<RigSgasResultCalculator> s_sgasRegistrar( "RigSgasResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigSgasResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::sgas() && resVarAddr.resultCatType() == RiaDefines::ResultCatType::DYNAMIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigSgasResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    if ( !isTwoPhaseGasWater( resultsData ) ) return;

    RigEclipseResultAddress swatAddr( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() );

    size_t scalarIndexSWAT = resultsData.findOrLoadKnownScalarResultForTimeStep( swatAddr, timeStepIndex );
    if ( scalarIndexSWAT == cvf::UNDEFINED_SIZE_T ) return;

    size_t swatTimeStepCount = resultsData.infoForEachResultIndex()[scalarIndexSWAT].timeStepInfos().size();
    if ( timeStepIndex >= swatTimeStepCount ) return;

    size_t swatResultValueCount = resultsData.cellScalarResults( swatAddr, timeStepIndex ).size();
    if ( swatResultValueCount == 0 ) return;

    // Make sure memory is allocated for the new SGAS results
    size_t sgasResultScalarIndex = resultsData.findScalarResultIndexFromAddress( resVarAddr );
    if ( sgasResultScalarIndex == cvf::UNDEFINED_SIZE_T ) return;

    resultsData.m_cellScalarResults[sgasResultScalarIndex].resize( swatTimeStepCount );

    if ( !resultsData.cellScalarResults( resVarAddr, timeStepIndex ).empty() )
    {
        // Data is computed and allocated, nothing more to do
        return;
    }

    resultsData.m_cellScalarResults[sgasResultScalarIndex][timeStepIndex].resize( swatResultValueCount );

    const std::vector<double>& swatForTimeStep = resultsData.cellScalarResults( swatAddr, timeStepIndex );
    std::vector<double>*       sgasForTimeStep = resultsData.modifiableCellScalarResult( resVarAddr, timeStepIndex );
    if ( !sgasForTimeStep ) return;

#pragma omp parallel for
    for ( int idx = 0; idx < static_cast<int>( swatResultValueCount ); idx++ )
    {
        sgasForTimeStep->at( idx ) = 1.0 - swatForTimeStep[idx];
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigSgasResultCalculator::isTwoPhaseGasWater( const RigCaseCellResultsData& resultsData )
{
    const RigEclipseCaseData* eclipseCaseData = resultsData.m_ownerCaseData;
    if ( !eclipseCaseData ) return false;

    return RiaPhaseTools::isTwoPhaseGasWater( eclipseCaseData->availablePhases() );
}
