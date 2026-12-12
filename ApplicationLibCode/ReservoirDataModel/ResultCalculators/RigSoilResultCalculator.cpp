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

#include "RigSoilResultCalculator.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"

#include "RiaPhaseTools.h"
#include "RiaResultNames.h"

//==================================================================================================
///
//==================================================================================================
RigSoilResultCalculator::~RigSoilResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
/// SOIL is computed from SWAT and SGAS when the oil phase is present, and at least one of them exists
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigSoilResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    if ( !hasOilPhase( resultsData ) ) return {};

    if ( !resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() ) ) &&
         !resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() ) ) )
    {
        return {};
    }

    return { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() ) };
}

//--------------------------------------------------------------------------------------------------
/// All inputs are optional, as SOIL can be computed from SWAT only or from SGAS only
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency> RigSoilResultCalculator::dependencies( const RigCaseCellResultsData&  resultsData,
                                                                                           const RigEclipseResultAddress& resVarAddr ) const
{
    return { { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() ), false },
             { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() ), false },
             { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "SSOL" ), false } };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigSoilResultCalculator::scope() const
{
    return Scope::SINGLE_TIME_STEP;
}

static RigEclipseResultCalculatorRegistrar<RigSoilResultCalculator> s_soilRegistrar( "RigSoilResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigSoilResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::soil() && resVarAddr.resultCatType() == RiaDefines::ResultCatType::DYNAMIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigSoilResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    RigEclipseResultAddress SWATAddr( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() );
    RigEclipseResultAddress SGASAddr( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() );
    RigEclipseResultAddress SSOLAddr( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "SSOL" );

    size_t scalarIndexSWAT =
        resultsData.findOrLoadKnownScalarResultForTimeStep( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE,
                                                                                     RiaResultNames::swat() ),
                                                            timeStepIndex );
    size_t scalarIndexSGAS =
        resultsData.findOrLoadKnownScalarResultForTimeStep( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE,
                                                                                     RiaResultNames::sgas() ),
                                                            timeStepIndex );
    size_t scalarIndexSSOL =
        resultsData.findOrLoadKnownScalarResultForTimeStep( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "SSOL" ),
                                                            timeStepIndex );

    // Early exit if none of SWAT or SGAS is present
    if ( scalarIndexSWAT == cvf::UNDEFINED_SIZE_T && scalarIndexSGAS == cvf::UNDEFINED_SIZE_T ) return;

    size_t soilResultValueCount = 0;
    size_t soilTimeStepCount    = 0;

    if ( scalarIndexSWAT != cvf::UNDEFINED_SIZE_T )
    {
        const std::vector<double>& swatForTimeStep = resultsData.cellScalarResults( SWATAddr, timeStepIndex );
        if ( !swatForTimeStep.empty() )
        {
            soilResultValueCount = swatForTimeStep.size();
            soilTimeStepCount    = resultsData.infoForEachResultIndex()[scalarIndexSWAT].timeStepInfos().size();
        }
    }

    if ( scalarIndexSGAS != cvf::UNDEFINED_SIZE_T )
    {
        const std::vector<double>& sgasForTimeStep = resultsData.cellScalarResults( SGASAddr, timeStepIndex );
        if ( !sgasForTimeStep.empty() )
        {
            soilResultValueCount = qMax( soilResultValueCount, sgasForTimeStep.size() );

            size_t sgasTimeStepCount = resultsData.infoForEachResultIndex()[scalarIndexSGAS].timeStepInfos().size();
            soilTimeStepCount        = qMax( soilTimeStepCount, sgasTimeStepCount );
        }
    }

    // The result may be present in metadata but unavailable for this time step.
    if ( soilResultValueCount == 0 ) return;

    // Make sure memory is allocated for the new SOIL results
    size_t soilResultScalarIndex = resultsData.findScalarResultIndexFromAddress( resVarAddr );
    if ( soilResultScalarIndex == cvf::UNDEFINED_SIZE_T ) return;

    resultsData.m_cellScalarResults[soilResultScalarIndex].resize( soilTimeStepCount );

    if ( !resultsData.cellScalarResults( resVarAddr, timeStepIndex ).empty() )
    {
        // Data is computed and allocated, nothing more to do
        return;
    }

    resultsData.m_cellScalarResults[soilResultScalarIndex][timeStepIndex].resize( soilResultValueCount );

    const std::vector<double>* swatForTimeStep = nullptr;
    const std::vector<double>* sgasForTimeStep = nullptr;
    const std::vector<double>* ssolForTimeStep = nullptr;

    if ( scalarIndexSWAT != cvf::UNDEFINED_SIZE_T )
    {
        swatForTimeStep = &( resultsData.cellScalarResults( SWATAddr, timeStepIndex ) );
        if ( swatForTimeStep->empty() ) swatForTimeStep = nullptr;
    }

    if ( scalarIndexSGAS != cvf::UNDEFINED_SIZE_T )
    {
        sgasForTimeStep = &( resultsData.cellScalarResults( SGASAddr, timeStepIndex ) );
        if ( sgasForTimeStep->empty() ) sgasForTimeStep = nullptr;
    }

    if ( scalarIndexSSOL != cvf::UNDEFINED_SIZE_T )
    {
        ssolForTimeStep = &( resultsData.cellScalarResults( SSOLAddr, timeStepIndex ) );
        if ( ssolForTimeStep->empty() ) ssolForTimeStep = nullptr;
    }

    std::vector<double>* soilForTimeStep = resultsData.modifiableCellScalarResult( resVarAddr, timeStepIndex );

#pragma omp parallel for
    for ( int idx = 0; idx < static_cast<int>( soilResultValueCount ); idx++ )
    {
        double soilValue = 1.0;
        if ( sgasForTimeStep )
        {
            soilValue -= sgasForTimeStep->at( idx );
        }

        if ( swatForTimeStep )
        {
            soilValue -= swatForTimeStep->at( idx );
        }

        if ( ssolForTimeStep )
        {
            soilValue -= ssolForTimeStep->at( idx );
        }

        soilForTimeStep->at( idx ) = soilValue;
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigSoilResultCalculator::hasOilPhase( const RigCaseCellResultsData& resultsData )
{
    // Get the available phases from the eclipse case data
    const RigEclipseCaseData* eclipseCaseData = resultsData.m_ownerCaseData;
    if ( !eclipseCaseData ) return false;

    std::set<RiaDefines::PhaseType> availablePhases = eclipseCaseData->availablePhases();

    // Consider case with no phase information as having oil phase
    if ( availablePhases.empty() ) return true;

    // Check if oil phase is present
    return RiaPhaseTools::hasOilPhase( availablePhases );
}
