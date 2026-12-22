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

#include "RiaActiveCellPropertyReader.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigTypeSafeIndex.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<RiaActiveCellPropertyReader> RiaActiveCellPropertyReader::open( RigCaseCellResultsData*        resultsData,
                                                                              const RigActiveCellInfo*       activeCellInfo,
                                                                              const RigEclipseResultAddress& address,
                                                                              double                         missingValue )
{
    if ( !resultsData || !activeCellInfo ) return std::nullopt;
    if ( !resultsData->ensureKnownResultLoaded( address ) ) return std::nullopt;

    return RiaActiveCellPropertyReader( resultsData, activeCellInfo, address, missingValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaActiveCellPropertyReader::RiaActiveCellPropertyReader( RigCaseCellResultsData*        resultsData,
                                                          const RigActiveCellInfo*       activeCellInfo,
                                                          const RigEclipseResultAddress& address,
                                                          double                         missingValue )
    : m_resultsData( resultsData )
    , m_activeCellInfo( activeCellInfo )
    , m_address( address )
    , m_missingValue( missingValue )
    , m_frameIndex( 0 )
    , m_cursor( activeCellInfo )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaActiveCellPropertyReader::frameCount() const
{
    return m_resultsData->timeStepCount( m_address );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaActiveCellPropertyReader::valueCount() const
{
    return m_activeCellInfo->reservoirActiveCellCount();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaActiveCellPropertyReader::beginFrame( size_t frameIndex )
{
    if ( frameIndex >= frameCount() ) return false;

    m_frameIndex = frameIndex;
    m_cursor     = RiaActiveCellCursor( m_activeCellInfo );

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaActiveCellPropertyReader::read( double* dest, size_t maxCount )
{
    if ( m_frameIndex >= frameCount() ) return 0;

    const std::vector<double>& frame = m_resultsData->cellScalarResults( m_address, m_frameIndex );

    const bool isAllCellFrame = frame.size() == m_activeCellInfo->reservoirCellCount();

    size_t count = 0;
    while ( count < maxCount )
    {
        const std::optional<size_t> cellIdx = m_cursor.next();
        if ( !cellIdx ) break;

        // Input files give one value per reservoir cell, other results one value per active cell.
        const size_t valueIdx = isAllCellFrame ? *cellIdx : m_activeCellInfo->cellResultIndex( ReservoirCellIndex( *cellIdx ) ).value();

        dest[count++] = valueIdx < frame.size() ? frame[valueIdx] : m_missingValue;
    }

    return count;
}
