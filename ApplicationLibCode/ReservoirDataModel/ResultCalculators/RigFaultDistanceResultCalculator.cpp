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
#include "RigTransmissibilityCalcTools.h"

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
                                                  size_t                         timeStepIndex ) const
{
    size_t activeCellCount = resultsData.activeCellInfo()->reservoirActiveCellCount();
    if ( activeCellCount == 0 ) return;

    const RigEclipseResultAddress faultDistanceAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::faultDistanceName() );
    if ( !resultsData.hasResultEntry( faultDistanceAddress ) ) return;

    std::vector<std::vector<double>>& result = outputTimeSteps( resultsData, faultDistanceAddress );

    if ( result.empty() ) result.resize( 1 );

    bool shouldCompute = false;
    if ( result[0].size() < activeCellCount )
    {
        result[0].resize( activeCellCount, std::numeric_limits<double>::infinity() );
        shouldCompute = true;
    }

    if ( !shouldCompute ) return;

    const auto mainGrid = resultsData.mainGrid();

    // The faults are not computed when the grid is opened without fault import, as for the realizations of a well
    // target mapping. Compute them here, as the distances would otherwise be infinite for all cells. The faults are only
    // computed once for a grid, and always use the matrix active cells, as when the case is opened.
    RigEclipseCaseData*      caseData            = eclipseCaseData( resultsData );
    const RigActiveCellInfo* faultActiveCellInfo = resultsData.activeCellInfo();
    if ( caseData )
    {
        if ( auto matrixActiveCellInfo = caseData->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL ) )
        {
            faultActiveCellInfo = matrixActiveCellInfo;
        }
    }

    const size_t faultCount = mainGrid->faults().size();
    mainGrid->calculateFaults( faultActiveCellInfo );

    if ( mainGrid->faults().size() != faultCount )
    {
        // Results computed before the faults were computed have values computed without the faults
        RigTransmissibilityCalcTools::clearResultsComputedFromFaults( resultsData );

        if ( caseData )
        {
            for ( auto porosityModel : { RiaDefines::PorosityModelType::MATRIX_MODEL, RiaDefines::PorosityModelType::FRACTURE_MODEL } )
            {
                RigCaseCellResultsData* porosityModelResults = caseData->results( porosityModel );
                if ( porosityModelResults && porosityModelResults != &resultsData )
                {
                    RigTransmissibilityCalcTools::clearResultsComputedFromFaults( *porosityModelResults );
                }
            }
        }
    }

    std::vector<const RigFault*> allFaults;
    for ( size_t i = 0; i < mainGrid->faults().size(); ++i )
    {
        allFaults.push_back( mainGrid->faults().at( i ) );
    }

    RigFaultDistanceCalculator::computeFaultDistances( mainGrid, resultsData.activeCellInfo(), allFaults, result[0] );
}
