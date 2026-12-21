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

#include "cvfBase.h"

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
    , m_valueCount( activeCellInfo->reservoirActiveCellCount() )
    , m_cellsShareResultIndex( false )
    , m_frameIndex( 0 )
    , m_nextCell( 0 )
    , m_readCount( 0 )
{
    size_t cellsWithResult = 0;
    for ( size_t cellIdx = 0; cellIdx < activeCellInfo->reservoirCellCount(); ++cellIdx )
    {
        if ( activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value() != cvf::UNDEFINED_SIZE_T ) cellsWithResult++;
    }

    // Coarsened cells share one result index. Such a result is read once, to match the active cell count.
    m_cellsShareResultIndex = cellsWithResult != m_valueCount;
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
    return m_valueCount;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaActiveCellPropertyReader::beginFrame( size_t frameIndex )
{
    if ( frameIndex >= frameCount() ) return false;

    m_frameIndex = frameIndex;
    m_nextCell   = 0;
    m_readCount  = 0;
    m_resultIndexRead.assign( m_cellsShareResultIndex ? m_valueCount : 0, false );

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaActiveCellPropertyReader::read( double* dest, size_t maxCount )
{
    if ( m_frameIndex >= frameCount() ) return 0;

    const std::vector<double>& frame = m_resultsData->cellScalarResults( m_address, m_frameIndex );

    const size_t reservoirCellCount = m_activeCellInfo->reservoirCellCount();
    const bool   isAllCellFrame     = frame.size() == reservoirCellCount;

    size_t count = 0;
    while ( count < maxCount && m_readCount < m_valueCount && m_nextCell < reservoirCellCount )
    {
        const size_t cellIdx   = m_nextCell++;
        const size_t resultIdx = m_activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value();
        if ( resultIdx == cvf::UNDEFINED_SIZE_T ) continue;

        if ( m_cellsShareResultIndex )
        {
            if ( resultIdx >= m_resultIndexRead.size() ) m_resultIndexRead.resize( resultIdx + 1, false );
            if ( m_resultIndexRead[resultIdx] ) continue;
            m_resultIndexRead[resultIdx] = true;
        }

        // Input files give one value per reservoir cell, other results one value per active cell.
        if ( isAllCellFrame )
        {
            dest[count] = frame[cellIdx];
        }
        else if ( resultIdx < frame.size() )
        {
            dest[count] = frame[resultIdx];
        }
        else
        {
            dest[count] = m_missingValue;
        }

        count++;
        m_readCount++;
    }

    return count;
}
