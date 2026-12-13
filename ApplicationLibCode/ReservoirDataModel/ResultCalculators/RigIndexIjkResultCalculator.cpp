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

#include "RigIndexIjkResultCalculator.h"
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
RigIndexIjkResultCalculator::~RigIndexIjkResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigIndexIjkResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return { RiaResultNames::staticIntegerAddress( RiaResultNames::indexIResultName( resultsData.isRadialModel() ) ),
             RiaResultNames::staticIntegerAddress( RiaResultNames::indexJResultName( resultsData.isRadialModel() ) ),
             RiaResultNames::staticIntegerAddress( RiaResultNames::indexKResultName() ) };
}

static RigEclipseResultCalculatorRegistrar<RigIndexIjkResultCalculator> s_indexIjkRegistrar( "RigIndexIjkResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigIndexIjkResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return ( resVarAddr.resultName() == RiaResultNames::indexIResultName( resultsData.isRadialModel() ) ||
             resVarAddr.resultName() == RiaResultNames::indexJResultName( resultsData.isRadialModel() ) ||
             resVarAddr.resultName() == RiaResultNames::indexKResultName() ) &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::STATIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigIndexIjkResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                             const RigEclipseResultAddress& resVarAddr,
                                             size_t                         timeStepIndex ) const
{
    const auto   activeReservoirCellIndices = resultsData.activeCellInfo()->activeReservoirCellIndices();
    const size_t activeCellCount            = activeReservoirCellIndices.size();
    if ( activeCellCount == 0 ) return;

    const auto iAddress = RiaResultNames::staticIntegerAddress( RiaResultNames::indexIResultName( resultsData.isRadialModel() ) );
    const auto jAddress = RiaResultNames::staticIntegerAddress( RiaResultNames::indexJResultName( resultsData.isRadialModel() ) );
    const auto kAddress = RiaResultNames::staticIntegerAddress( RiaResultNames::indexKResultName() );

    if ( !resultsData.hasResultEntry( iAddress ) || !resultsData.hasResultEntry( jAddress ) || !resultsData.hasResultEntry( kAddress ) )
        return;

    bool computeIndexI = false;
    bool computeIndexJ = false;
    bool computeIndexK = false;

    std::vector<std::vector<double>>& indexI = outputTimeSteps( resultsData, iAddress );
    std::vector<std::vector<double>>& indexJ = outputTimeSteps( resultsData, jAddress );
    std::vector<std::vector<double>>& indexK = outputTimeSteps( resultsData, kAddress );

    if ( indexI.empty() ) indexI.resize( 1 );
    if ( indexI[0].size() < activeCellCount )
    {
        indexI[0].resize( activeCellCount, std::numeric_limits<double>::infinity() );
        computeIndexI = true;
    }

    if ( indexJ.empty() ) indexJ.resize( 1 );
    if ( indexJ[0].size() < activeCellCount )
    {
        indexJ[0].resize( activeCellCount, std::numeric_limits<double>::infinity() );
        computeIndexJ = true;
    }

    if ( indexK.empty() ) indexK.resize( 1 );
    if ( indexK[0].size() < activeCellCount )
    {
        indexK[0].resize( activeCellCount, std::numeric_limits<double>::infinity() );
        computeIndexK = true;
    }

    if ( !( computeIndexI || computeIndexJ || computeIndexK ) ) return;

    const auto mainGrid = resultsData.mainGrid();

#pragma omp parallel for
    for ( int activeIndex = 0; activeIndex < static_cast<int>( activeReservoirCellIndices.size() ); activeIndex++ )
    {
        auto cellIdx = activeReservoirCellIndices[activeIndex];
        if ( cellIdx.value() == cvf::UNDEFINED_SIZE_T ) continue;

        const RigCell& cell = mainGrid->cell( cellIdx.value() );
        if ( cell.isInvalid() ) continue;

        bool isTemporaryGrid = cell.hostGrid()->isTempGrid();

        size_t       gridLocalNativeCellIndex = cell.gridLocalCellIndex();
        RigGridBase* grid                     = cell.hostGrid();

        size_t i, j, k;
        if ( grid->ijkFromCellIndex( gridLocalNativeCellIndex, &i, &j, &k ) )
        {
            // I/J/K is 1-indexed when shown to user, thus "+ 1"
            if ( computeIndexI || isTemporaryGrid )
            {
                indexI[0][activeIndex] = i + 1;
            }

            if ( computeIndexJ || isTemporaryGrid )
            {
                indexJ[0][activeIndex] = j + 1;
            }

            if ( computeIndexK || isTemporaryGrid )
            {
                indexK[0][activeIndex] = k + 1;
            }
        }
    }
}
