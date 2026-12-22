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

#pragma once

#include <cstddef>
#include <optional>
#include <vector>

class RigActiveCellInfo;

//--------------------------------------------------------------------------------------------------
/// Visits the active cells in reservoir cell order. Cells sharing a result index (coarsening) are
/// only visited once, so the number of visited cells matches the active cell count.
///
/// Defines the rows of all per active cell data in the Octave socket and gRPC interfaces: property
/// values, cell information and geometry.
//--------------------------------------------------------------------------------------------------
class RiaActiveCellCursor
{
public:
    // A nullptr gives a cursor without cells
    explicit RiaActiveCellCursor( const RigActiveCellInfo* activeCellInfo );

    // Reservoir cell index of the next cell, or nullopt when all cells are visited
    std::optional<size_t> next();

private:
    const RigActiveCellInfo* m_activeCellInfo;
    size_t                   m_nextCell;
    size_t                   m_visitedCount;
    std::vector<bool>        m_resultIndexVisited;
};
