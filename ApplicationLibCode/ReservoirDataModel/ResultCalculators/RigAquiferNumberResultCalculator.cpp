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
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"

#include <cmath>
#include <cstdint>
#include <limits>

static RigEclipseResultCalculatorRegistrar<RigAquiferNumberResultCalculator> s_aquiferNumberRegistrar( "RigAquiferNumberResultCalculator" );

//==================================================================================================
///
//==================================================================================================
RigAquiferNumberResultCalculator::~RigAquiferNumberResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigAquiferNumberResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::riAquifern() && resVarAddr.resultCatType() == RiaDefines::ResultCatType::STATIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
/// The result is available when AQUIFERN is present in the case
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigAquiferNumberResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    if ( !resultsData.hasResultEntry( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::aquifern() ) ) )
    {
        return {};
    }

    return { RiaResultNames::staticIntegerAddress( RiaResultNames::riAquifern() ) };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigAquiferNumberResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return { { RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::aquifern() ), true } };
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
void RigAquiferNumberResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                                  const RigEclipseResultAddress& resVarAddr,
                                                  size_t                         timeStepIndex ) const
{
    const RigEclipseResultAddress numberAddress = RiaResultNames::staticIntegerAddress( RiaResultNames::riAquifern() );

    // Create the entry before taking references to the values
    ensureOutputEntries( resultsData, { numberAddress } );

    std::vector<double> aquifernDataTemp;

    const std::vector<double>* aquifernValues = RigCaseCellResultsData::getResultIndexableStaticResult( resultsData.activeCellInfo(),
                                                                                                        &resultsData,
                                                                                                        RiaResultNames::aquifern(),
                                                                                                        aquifernDataTemp );
    if ( !aquifernValues || aquifernValues->empty() )
    {
        RiaLogging::warning( "No AQUIFERN data found. Unable to calculate aquifer numbers." );
        return;
    }

    std::vector<double>& aquiferNumbers = outputValues( resultsData, numberAddress );

    const size_t cellCount = aquifernValues->size();
    aquiferNumbers.assign( cellCount, std::numeric_limits<double>::infinity() );

    for ( size_t i = 0; i < cellCount; i++ )
    {
        const double value = ( *aquifernValues )[i];
        if ( !std::isfinite( value ) ) continue;

        aquiferNumbers[i] = decode( value ).lowestAquiferNumber;
    }
}
