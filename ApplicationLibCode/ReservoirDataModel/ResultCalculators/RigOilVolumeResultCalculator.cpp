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

#include "RigOilVolumeResultCalculator.h"
#include "RiaDefines.h"
#include "RiaPreferencesSystem.h"
#include "RiaResultNames.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"
#include "RigMainGrid.h"

#include "cafAssert.h"

//==================================================================================================
///
//==================================================================================================
RigOilVolumeResultCalculator::~RigOilVolumeResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigOilVolumeResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    if ( !RiaPreferencesSystem::current()->isFeatureEnabled( "oil-volume-result" ) ) return {};
    if ( !resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() ) ) )
        return {};

    return { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riOilVolumeResultName() ) };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigOilVolumeResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return { { RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() ), true },
             { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() ), true } };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigOilVolumeResultCalculator::scope() const
{
    return Scope::ALL_TIME_STEPS;
}

static RigEclipseResultCalculatorRegistrar<RigOilVolumeResultCalculator> s_oilVolumeRegistrar( "RigOilVolumeResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigOilVolumeResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::riOilVolumeResultName() &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::DYNAMIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigOilVolumeResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                              const RigEclipseResultAddress& resVarAddr,
                                              size_t                         timeStepIndex ) const
{
    const RigEclipseResultAddress cellVolumeAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() );
    const RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() );
    const RigEclipseResultAddress oilVolumeAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riOilVolumeResultName() );

    ensureOutputEntries( resultsData, { oilVolumeAddress } );
    resultsData.ensureKnownResultLoaded( soilAddress );

    const std::vector<double>* cellVolumeResults = inputValues( resultsData, cellVolumeAddress );
    if ( !cellVolumeResults ) return;

    const size_t timeStepCount = resultsData.maxTimeStepCount();
    outputTimeSteps( resultsData, oilVolumeAddress ).resize( timeStepCount );

    const RigMainGrid*       mainGrid        = resultsData.mainGrid();
    const RigActiveCellInfo* activeCellInfo  = resultsData.activeCellInfo();
    size_t                   cellResultCount = activeCellInfo->reservoirActiveCellCount();

    for ( size_t timeStepIdx = 0; timeStepIdx < timeStepCount; timeStepIdx++ )
    {
        std::vector<double>& oilVolumeResults = outputValues( resultsData, oilVolumeAddress, timeStepIdx );
        oilVolumeResults.resize( cellResultCount, 0u );

        const std::vector<double>* soilResults = inputValues( resultsData, soilAddress, timeStepIdx );
        if ( !soilResults ) continue;

#pragma omp parallel for
        for ( int nativeResvCellIndex = 0; nativeResvCellIndex < static_cast<int>( mainGrid->totalCellCount() ); nativeResvCellIndex++ )
        {
            size_t resultIndex = activeCellInfo->cellResultIndex( ReservoirCellIndex( nativeResvCellIndex ) ).value();
            if ( resultIndex != cvf::UNDEFINED_SIZE_T )
            {
                if ( resultIndex < soilResults->size() && resultIndex < cellVolumeResults->size() )
                {
                    CAF_ASSERT( soilResults->at( resultIndex ) <= 1.01 );
                    oilVolumeResults[resultIndex] = std::max( 0.0, soilResults->at( resultIndex ) * cellVolumeResults->at( resultIndex ) );
                }
            }
        }
    }
}
