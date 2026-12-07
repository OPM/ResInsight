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

#include "RigAquiferNumberResultCalculator.h"

#include "RiaDefines.h"
#include "RiaLogging.h"
#include "RiaResultNames.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseResultInfo.h"

#include <cmath>
#include <cstdint>
#include <limits>

//==================================================================================================
///
//==================================================================================================
RigAquiferNumberResultCalculator::RigAquiferNumberResultCalculator( RigCaseCellResultsData& resultsData )
    : RigEclipseResultCalculator( resultsData )
{
}

//==================================================================================================
///
//==================================================================================================
RigAquiferNumberResultCalculator::~RigAquiferNumberResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigAquiferNumberResultCalculator::isMatching( const RigEclipseResultAddress& resVarAddr ) const
{
    return ( resVarAddr.resultName() == RiaResultNames::riAquifern() || resVarAddr.resultName() == RiaResultNames::riAquiferCount() ) &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::STATIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
/// AQUIFERN is an int32 bitmask: aquifer n is bit (n - 1). Numerical aquifer cells are written as the
/// negated bit value. The sign is kept in the decoded number, so numerical aquifer cells and connected
/// cells stay distinguishable.
//--------------------------------------------------------------------------------------------------
RigAquiferNumberResultCalculator::DecodedAquifers RigAquiferNumberResultCalculator::decode( double aquifernValue )
{
    DecodedAquifers decoded;

    if ( !std::isfinite( aquifernValue ) || aquifernValue != std::floor( aquifernValue ) ) return decoded;
    if ( aquifernValue < static_cast<double>( std::numeric_limits<int32_t>::min() ) ||
         aquifernValue > static_cast<double>( std::numeric_limits<int32_t>::max() ) )
    {
        return decoded;
    }

    const int64_t  value     = static_cast<int64_t>( aquifernValue );
    const uint64_t magnitude = static_cast<uint64_t>( value < 0 ? -value : value );

    for ( int bit = 0; bit < 32; bit++ )
    {
        if ( ( magnitude >> bit ) & 1u )
        {
            if ( decoded.aquiferCount == 0 ) decoded.lowestAquiferNumber = value < 0 ? -( bit + 1 ) : bit + 1;
            decoded.aquiferCount++;
        }
    }

    return decoded;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigAquiferNumberResultCalculator::calculate( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    std::vector<double> aquifernDataTemp;

    const std::vector<double>* aquifernValues = RigCaseCellResultsData::getResultIndexableStaticResult( m_resultsData->activeCellInfo(),
                                                                                                        m_resultsData,
                                                                                                        RiaResultNames::aquifern(),
                                                                                                        aquifernDataTemp );
    if ( !aquifernValues || aquifernValues->empty() )
    {
        RiaLogging::warning( "No AQUIFERN data found. Unable to calculate aquifer number results." );
        return;
    }

    // Copy the input, as creating the output results can reallocate the result container
    const std::vector<double> aquifernCopy = *aquifernValues;

    auto getOutputIndex = [this]( const QString& name )
    {
        size_t resultIndex = m_resultsData->findOrCreateScalarResultIndex( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                                                    RiaDefines::ResultDataType::INTEGER,
                                                                                                    name ),
                                                                           false );
        if ( m_resultsData->m_cellScalarResults[resultIndex].empty() )
        {
            m_resultsData->m_cellScalarResults[resultIndex].resize( 1 );
        }
        return resultIndex;
    };

    // Find both indices before taking references
    const size_t numberIndex = getOutputIndex( RiaResultNames::riAquifern() );
    const size_t countIndex  = getOutputIndex( RiaResultNames::riAquiferCount() );

    std::vector<double>& aquiferNumbers = m_resultsData->m_cellScalarResults[numberIndex][0];
    std::vector<double>& aquiferCounts  = m_resultsData->m_cellScalarResults[countIndex][0];

    const size_t cellCount = aquifernCopy.size();
    aquiferNumbers.assign( cellCount, std::numeric_limits<double>::infinity() );
    aquiferCounts.assign( cellCount, std::numeric_limits<double>::infinity() );

    for ( size_t i = 0; i < cellCount; i++ )
    {
        const double value = aquifernCopy[i];
        if ( !std::isfinite( value ) ) continue;

        const DecodedAquifers decoded = decode( value );

        aquiferCounts[i]  = decoded.aquiferCount;
        aquiferNumbers[i] = decoded.lowestAquiferNumber;
    }
}
