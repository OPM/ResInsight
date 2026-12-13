/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2024-     Equinor ASA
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

#include "RigPorvSoilSgasResultCalculator.h"
#include "RiaDefines.h"
#include "RiaResultNames.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigMainGrid.h"

//==================================================================================================
///
//==================================================================================================
RigPorvSoilSgasResultCalculator::~RigPorvSoilSgasResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigPorvSoilSgasResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    const RigEclipseResultAddress porvAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::porv() );
    if ( !resultsData.hasResultEntry( porvAddress ) ) return {};

    const bool hasSoil =
        resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() ) );
    const bool hasSgas =
        resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() ) );

    std::vector<RigEclipseResultAddress> addresses;
    if ( hasSoil ) addresses.emplace_back( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoil() );
    if ( hasSgas ) addresses.emplace_back( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSgas() );
    if ( hasSoil && hasSgas ) addresses.emplace_back( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoilSgas() );

    return addresses;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigPorvSoilSgasResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    using RiaDefines::ResultCatType;

    if ( resVarAddr.resultName() == RiaResultNames::riPorvSoil() )
    {
        return { { RigEclipseResultAddress( ResultCatType::STATIC_NATIVE, RiaResultNames::porv() ), true },
                 { RigEclipseResultAddress( ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() ), true } };
    }

    if ( resVarAddr.resultName() == RiaResultNames::riPorvSgas() )
    {
        return { { RigEclipseResultAddress( ResultCatType::STATIC_NATIVE, RiaResultNames::porv() ), true },
                 { RigEclipseResultAddress( ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() ), true } };
    }

    return { { RigEclipseResultAddress( ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoil() ), true },
             { RigEclipseResultAddress( ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSgas() ), true } };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigPorvSoilSgasResultCalculator::scope() const
{
    return Scope::ALL_TIME_STEPS;
}

static RigEclipseResultCalculatorRegistrar<RigPorvSoilSgasResultCalculator> s_porvSoilSgasRegistrar( "RigPorvSoilSgasResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigPorvSoilSgasResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return ( ( resVarAddr.resultName() == RiaResultNames::riPorvSoil() || resVarAddr.resultName() == RiaResultNames::riPorvSgas() ||
               resVarAddr.resultName() == RiaResultNames::riPorvSoilSgas() ) &&
             resVarAddr.resultCatType() == RiaDefines::ResultCatType::DYNAMIC_NATIVE );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigPorvSoilSgasResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                                 const RigEclipseResultAddress& resVarAddr,
                                                 size_t                         timeStepIndex ) const
{
    RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() );
    RigEclipseResultAddress sgasAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() );
    RigEclipseResultAddress porvAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::porv() );

    if ( resVarAddr.resultName() == RiaResultNames::riPorvSoil() )
    {
        if ( !resultsData.hasResultEntry( porvAddress ) || !resultsData.hasResultEntry( soilAddress ) ) return;

        calculateProduct( resultsData, porvAddress, soilAddress, resVarAddr );
    }
    else if ( resVarAddr.resultName() == RiaResultNames::riPorvSgas() )
    {
        if ( !resultsData.hasResultEntry( porvAddress ) || !resultsData.hasResultEntry( sgasAddress ) ) return;

        calculateProduct( resultsData, porvAddress, sgasAddress, resVarAddr );
    }
    else if ( resVarAddr.resultName() == RiaResultNames::riPorvSoilSgas() )
    {
        RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSoil() );
        RigEclipseResultAddress sgasAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::riPorvSgas() );
        if ( !resultsData.hasResultEntry( soilAddress ) || !resultsData.hasResultEntry( sgasAddress ) ) return;

        calculateSum( resultsData, soilAddress, sgasAddress, resVarAddr );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigPorvSoilSgasResultCalculator::calculateProduct( RigCaseCellResultsData&        resultsData,
                                                        const RigEclipseResultAddress& in1Addr,
                                                        const RigEclipseResultAddress& in2Addr,
                                                        const RigEclipseResultAddress& outAddr )
{
    calculate( resultsData, in1Addr, in2Addr, outAddr, std::multiplies<double>{} );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigPorvSoilSgasResultCalculator::calculateSum( RigCaseCellResultsData&        resultsData,
                                                    const RigEclipseResultAddress& in1Addr,
                                                    const RigEclipseResultAddress& in2Addr,
                                                    const RigEclipseResultAddress& outAddr )
{
    calculate( resultsData, in1Addr, in2Addr, outAddr, std::plus<double>{} );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigPorvSoilSgasResultCalculator::calculate( RigCaseCellResultsData&                 resultsData,
                                                 const RigEclipseResultAddress&          in1Addr,
                                                 const RigEclipseResultAddress&          in2Addr,
                                                 const RigEclipseResultAddress&          outAddr,
                                                 std::function<double( double, double )> operation )
{
    ensureOutputEntries( resultsData, { outAddr } );
    resultsData.ensureKnownResultLoaded( in1Addr );
    resultsData.ensureKnownResultLoaded( in2Addr );

    const size_t timeStepCount = resultsData.maxTimeStepCount();
    outputTimeSteps( resultsData, outAddr ).resize( timeStepCount );

    const RigActiveCellInfo* activeCellInfo  = resultsData.activeCellInfo();
    const auto               totalCellCount  = resultsData.mainGrid()->totalCellCount();
    const auto               activeCellCount = activeCellInfo->reservoirActiveCellCount();

    for ( size_t timeStepIdx = 0; timeStepIdx < timeStepCount; timeStepIdx++ )
    {
        std::vector<double>& outResults = outputValues( resultsData, outAddr, timeStepIdx );
        outResults.resize( activeCellCount, 0.0 );

        size_t timeStep1Idx = in1Addr.resultCatType() != RiaDefines::ResultCatType::STATIC_NATIVE ? timeStepIdx : 0;
        size_t timeStep2Idx = in2Addr.resultCatType() != RiaDefines::ResultCatType::STATIC_NATIVE ? timeStepIdx : 0;

        const std::vector<double>* in1ResultsPtr = inputValues( resultsData, in1Addr, timeStep1Idx );
        const std::vector<double>* in2ResultsPtr = inputValues( resultsData, in2Addr, timeStep2Idx );
        if ( !in1ResultsPtr || !in2ResultsPtr ) continue;

        const std::vector<double>& in1Results = *in1ResultsPtr;
        const std::vector<double>& in2Results = *in2ResultsPtr;

        bool res1ActiveOnly = in1Results.size() == activeCellCount;
        bool res2ActiveOnly = in2Results.size() == activeCellCount;

        if ( ( !res1ActiveOnly ) && ( in1Results.size() != totalCellCount ) ) continue;
        if ( ( !res2ActiveOnly ) && ( in2Results.size() != totalCellCount ) ) continue;

#pragma omp parallel for
        for ( int nativeResvCellIndex = 0; nativeResvCellIndex < static_cast<int>( totalCellCount ); nativeResvCellIndex++ )
        {
            size_t resultIndex = activeCellInfo->cellResultIndex( ReservoirCellIndex( nativeResvCellIndex ) ).value();
            if ( resultIndex != cvf::UNDEFINED_SIZE_T )
            {
                size_t idx1             = res1ActiveOnly ? resultIndex : nativeResvCellIndex;
                size_t idx2             = res2ActiveOnly ? resultIndex : nativeResvCellIndex;
                outResults[resultIndex] = operation( in1Results[idx1], in2Results[idx2] );
            }
        }
    }
}
