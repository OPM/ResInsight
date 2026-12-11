/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RigSwatResultCalculator.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultInfo.h"

#include "RiaPhaseTools.h"
#include "RiaResultNames.h"

//==================================================================================================
///
//==================================================================================================
RigSwatResultCalculator::~RigSwatResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigSwatResultCalculator::checkAndCreatePlaceholderEntry( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr )
{
    if ( !isMatching( resultsData, resVarAddr ) ) return;

    if ( !resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::swat() ) ) )
    {
        if ( hasOnlyWaterPhase( resultsData ) )
        {
            bool needsToBeStored = false;

            size_t swatIndex = resultsData.findOrCreateScalarResultIndex( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE,
                                                                                                   RiaResultNames::swat() ),
                                                                          needsToBeStored );
            resultsData.setMustBeCalculated( swatIndex );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigSwatResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::swat() && resVarAddr.resultCatType() == RiaDefines::ResultCatType::DYNAMIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigSwatResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    if ( !hasOnlyWaterPhase( resultsData ) ) return;

    // Get the number of cells from active cell info
    const RigActiveCellInfo* activeCellInfo = resultsData.activeCellInfo();
    if ( !activeCellInfo ) return;

    size_t cellCount = activeCellInfo->reservoirActiveCellCount();
    if ( cellCount == 0 ) return;

    // Make sure memory is allocated for the SWAT results
    size_t swatResultScalarIndex = resultsData.findScalarResultIndexFromAddress( resVarAddr );

    size_t timeStepCount = resultsData.maxTimeStepCount();
    resultsData.m_cellScalarResults[swatResultScalarIndex].resize( timeStepCount );

    if ( !resultsData.cellScalarResults( resVarAddr, timeStepIndex ).empty() )
    {
        // Data is already computed and allocated, nothing more to do
        return;
    }

    resultsData.m_cellScalarResults[swatResultScalarIndex][timeStepIndex].resize( cellCount );

    // Fill all cells with 1.0 (100% water saturation)
    if ( std::vector<double>* swatForTimeStep = resultsData.modifiableCellScalarResult( resVarAddr, timeStepIndex ) )
    {
        std::fill( swatForTimeStep->begin(), swatForTimeStep->end(), 1.0 );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigSwatResultCalculator::hasOnlyWaterPhase( const RigCaseCellResultsData& resultsData )
{
    // Get the available phases from the eclipse case data
    const RigEclipseCaseData* eclipseCaseData = resultsData.m_ownerCaseData;
    if ( !eclipseCaseData ) return false;

    std::set<RiaDefines::PhaseType> availablePhases = eclipseCaseData->availablePhases();
    return RiaPhaseTools::isSinglePhaseWater( availablePhases );
}