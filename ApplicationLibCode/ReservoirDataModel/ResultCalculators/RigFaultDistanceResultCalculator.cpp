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

#include "RigFaultDistanceResultCalculator.h"
#include "RigEclipseResultCalculatorRegistry.h"

#include "RiaDefines.h"
#include "RiaResultNames.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultInfo.h"
#include "RigFault.h"
#include "RigFaultDistanceCalculator.h"
#include "RigMainGrid.h"

//==================================================================================================
///
//==================================================================================================
RigFaultDistanceResultCalculator::~RigFaultDistanceResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigFaultDistanceResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return { RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::faultDistanceName() ) };
}

static RigEclipseResultCalculatorRegistrar<RigFaultDistanceResultCalculator> s_faultDistanceRegistrar( "RigFaultDistanceResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigFaultDistanceResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::faultDistanceName() &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::STATIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigFaultDistanceResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                                  const RigEclipseResultAddress& resVarAddr,
                                                  size_t                         timeStepIndex )
{
    size_t activeCellCount = resultsData.activeCellInfo()->reservoirActiveCellCount();
    if ( activeCellCount == 0 ) return;

    size_t resultIndex = resultsData.findScalarResultIndexFromAddress(
        RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::faultDistanceName() ) );

    if ( resultIndex == cvf::UNDEFINED_SIZE_T ) return;

    std::vector<std::vector<double>>& result = resultsData.m_cellScalarResults[resultIndex];

    if ( result.empty() ) result.resize( 1 );

    bool shouldCompute = false;
    if ( result[0].size() < activeCellCount )
    {
        result[0].resize( activeCellCount, std::numeric_limits<double>::infinity() );
        shouldCompute = true;
    }

    if ( !shouldCompute ) return;

    const auto mainGrid = resultsData.m_ownerMainGrid;

    // The faults are not computed when the grid is opened without fault import, as for the realizations of a well
    // target mapping. Compute them here, as the distances would otherwise be infinite for all cells. The faults are only
    // computed once for a grid, and always use the matrix active cells, as when the case is opened.
    const RigActiveCellInfo* faultActiveCellInfo = resultsData.activeCellInfo();
    if ( auto caseData = resultsData.m_ownerCaseData )
    {
        if ( auto matrixActiveCellInfo = caseData->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL ) )
        {
            faultActiveCellInfo = matrixActiveCellInfo;
        }
    }
    mainGrid->calculateFaults( faultActiveCellInfo );

    std::vector<const RigFault*> allFaults;
    for ( size_t i = 0; i < mainGrid->faults().size(); ++i )
    {
        allFaults.push_back( mainGrid->faults().at( i ) );
    }

    RigFaultDistanceCalculator::computeFaultDistances( mainGrid, resultsData.activeCellInfo(), allFaults, result[0] );
}
