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

#include "RiaGridPropertyReader.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigGridBase.h"
#include "RigResultAccessor.h"
#include "RigResultAccessorFactory.h"

#include <cmath>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<RiaGridPropertyReader> RiaGridPropertyReader::open( RigEclipseCaseData*            caseData,
                                                                  size_t                         gridIndex,
                                                                  RiaDefines::PorosityModelType  porosityModel,
                                                                  const RigEclipseResultAddress& address,
                                                                  std::optional<double>          infinityReplacement )
{
    if ( !caseData || gridIndex >= caseData->gridCount() ) return std::nullopt;

    auto resultsData = caseData->results( porosityModel );
    if ( !resultsData || !caseData->activeCellInfo( porosityModel ) ) return std::nullopt;
    if ( !resultsData->ensureKnownResultLoaded( address ) ) return std::nullopt;

    return RiaGridPropertyReader( caseData, gridIndex, porosityModel, address, infinityReplacement );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<RiaGridPropertyReader> RiaGridPropertyReader::openForCells( RigEclipseCaseData*                caseData,
                                                                          const std::vector<RiaGridCellRef>& cells,
                                                                          RiaDefines::PorosityModelType      porosityModel,
                                                                          const RigEclipseResultAddress&     address,
                                                                          std::optional<double>              infinityReplacement )
{
    if ( !caseData ) return std::nullopt;

    for ( const RiaGridCellRef& cell : cells )
    {
        if ( cell.gridIndex >= caseData->gridCount() || cell.gridLocalCellIndex >= caseData->grid( cell.gridIndex )->cellCount() )
        {
            return std::nullopt;
        }
    }

    auto reader = open( caseData, 0, porosityModel, address, infinityReplacement );
    if ( reader ) reader->m_cells = cells;

    return reader;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaGridPropertyReader::RiaGridPropertyReader( RigEclipseCaseData*            caseData,
                                              size_t                         gridIndex,
                                              RiaDefines::PorosityModelType  porosityModel,
                                              const RigEclipseResultAddress& address,
                                              std::optional<double>          infinityReplacement )
    : m_caseData( caseData )
    , m_gridIndex( gridIndex )
    , m_porosityModel( porosityModel )
    , m_address( address )
    , m_infinityReplacement( infinityReplacement )
    , m_frameIndex( 0 )
    , m_nextCell( 0 )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaGridPropertyReader::frameCount() const
{
    return m_caseData->results( m_porosityModel )->timeStepCount( m_address );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaGridPropertyReader::valueCount() const
{
    if ( m_cells ) return m_cells->size();

    return m_caseData->grid( m_gridIndex )->cellCount();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaGridPropertyReader::beginFrame( size_t frameIndex )
{
    if ( frameIndex >= frameCount() ) return false;

    m_frameIndex = frameIndex;
    m_nextCell   = 0;

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaGridPropertyReader::read( double* dest, size_t maxCount )
{
    const size_t cellCount = valueCount();
    if ( m_nextCell >= cellCount || m_frameIndex >= frameCount() ) return 0;

    std::vector<cvf::ref<RigResultAccessor>> accessors( m_caseData->gridCount() );

    size_t count = 0;
    while ( count < maxCount && m_nextCell < cellCount )
    {
        const size_t gridIndex = m_cells ? ( *m_cells )[m_nextCell].gridIndex : m_gridIndex;
        const size_t cellIndex = m_cells ? ( *m_cells )[m_nextCell].gridLocalCellIndex : m_nextCell;

        if ( accessors[gridIndex].isNull() )
        {
            accessors[gridIndex] =
                RigResultAccessorFactory::createFromResultAddress( m_caseData, gridIndex, m_porosityModel, m_frameIndex, m_address );
            if ( accessors[gridIndex].isNull() ) return count;
        }

        double value = accessors[gridIndex]->cellScalar( cellIndex );
        if ( m_infinityReplacement && value == HUGE_VAL ) value = *m_infinityReplacement;

        dest[count++] = value;
        m_nextCell++;
    }

    return count;
}
