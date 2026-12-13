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

#include "RigCellVolumeResultCalculator.h"
#include "RiaDefines.h"
#include "RiaResultNames.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"
#include "RigMainGrid.h"

//==================================================================================================
///
//==================================================================================================
RigCellVolumeResultCalculator::~RigCellVolumeResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigCellVolumeResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return { RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() ) };
}

static RigEclipseResultCalculatorRegistrar<RigCellVolumeResultCalculator> s_cellVolumeRegistrar( "RigCellVolumeResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCellVolumeResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::riCellVolumeResultName() &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::STATIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCellVolumeResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                               const RigEclipseResultAddress& resVarAddr,
                                               size_t                         timeStepIndex ) const
{
    if ( resultsData.activeCellInfo()->reservoirActiveCellCount() == 0 )
    {
        return;
    }

    std::vector<double>& cellVolumeResults =
        outputValues( resultsData,
                      RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() ) );

    const RigMainGrid* mainGrid        = resultsData.mainGrid();
    size_t             cellResultCount = resultsData.activeCellInfo()->reservoirActiveCellCount();
    cellVolumeResults.resize( cellResultCount, std::numeric_limits<double>::infinity() );

#pragma omp parallel for
    for ( int nativeResvCellIndex = 0; nativeResvCellIndex < static_cast<int>( mainGrid->totalCellCount() ); nativeResvCellIndex++ )
    {
        size_t resultIndex = resultsData.activeCellInfo()->cellResultIndex( ReservoirCellIndex( nativeResvCellIndex ) ).value();
        if ( ( resultIndex != cvf::UNDEFINED_SIZE_T ) && ( resultIndex < cellResultCount ) )
        {
            const RigCell& cell = mainGrid->cell( nativeResvCellIndex );
            if ( !cell.subGrid() )
            {
                cellVolumeResults[resultIndex] = cell.volume();
            }
        }
    }
}
