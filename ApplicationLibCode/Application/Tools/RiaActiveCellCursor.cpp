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

#include "RiaActiveCellCursor.h"

#include "RigActiveCellInfo.h"
#include "RigTypeSafeIndex.h"

#include "cvfBase.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaActiveCellCursor::RiaActiveCellCursor( const RigActiveCellInfo* activeCellInfo )
    : m_activeCellInfo( activeCellInfo )
    , m_nextCell( 0 )
    , m_visitedCount( 0 )
    , m_resultIndexVisited( activeCellInfo ? activeCellInfo->reservoirActiveCellCount() : 0, false )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<size_t> RiaActiveCellCursor::next()
{
    if ( !m_activeCellInfo ) return std::nullopt;

    const size_t activeCellCount = m_activeCellInfo->reservoirActiveCellCount();
    while ( m_visitedCount < activeCellCount && m_nextCell < m_activeCellInfo->reservoirCellCount() )
    {
        const size_t cellIdx   = m_nextCell++;
        const size_t resultIdx = m_activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value();
        if ( resultIdx == cvf::UNDEFINED_SIZE_T ) continue;

        if ( resultIdx >= m_resultIndexVisited.size() ) m_resultIndexVisited.resize( resultIdx + 1, false );
        if ( m_resultIndexVisited[resultIdx] ) continue;

        m_resultIndexVisited[resultIdx] = true;
        m_visitedCount++;

        return cellIdx;
    }

    return std::nullopt;
}
