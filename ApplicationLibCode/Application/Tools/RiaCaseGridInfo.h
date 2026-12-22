/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026 Equinor ASA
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

#include "RiaPorosityModel.h"

#include <QDateTime>

#include <array>
#include <functional>
#include <optional>
#include <vector>

class RigEclipseCaseData;

//--------------------------------------------------------------------------------------------------
/// Location of a cell in the grid hierarchy. All indices are zero based, transports add their own
/// offset. Shared by the Octave socket interface and the gRPC interface.
//--------------------------------------------------------------------------------------------------
struct RiaCellDescriptor
{
    size_t                gridIndex;
    std::array<size_t, 3> ijk;
    size_t                parentGridIndex;
    std::array<size_t, 3> parentIjk; // Same as ijk for cells in the main grid

    // Index of the coarsening box, counted across all grids. Nullopt if the cell is not coarsened.
    std::optional<size_t> globalCoarseningBoxIndex;
};

//--------------------------------------------------------------------------------------------------
/// Inclusive, zero based cell ranges
//--------------------------------------------------------------------------------------------------
struct RiaCoarseningBox
{
    std::array<size_t, 3> min;
    std::array<size_t, 3> max;
};

//--------------------------------------------------------------------------------------------------
/// Structural information about the grids of an Eclipse case, and its time steps
//--------------------------------------------------------------------------------------------------
class RiaCaseGridInfo
{
public:
    explicit RiaCaseGridInfo( const RigEclipseCaseData* caseData );

    // The cell with the given index in the main grid cell array. A cell index outside the grid
    // is a programming error. If the grid does not know the I, J and K of the cell, 0, 0, 0 is reported.
    RiaCellDescriptor describeCell( size_t reservoirCellIndex ) const;

    // Calls 'visit' for each active cell, in the order of RiaActiveCellCursor. The descriptors are
    // not collected, to keep the memory use low for large models.
    void forEachActiveCell( RiaDefines::PorosityModelType porosityModel, const std::function<void( const RiaCellDescriptor& )>& visit ) const;

    // Coarsening boxes of all grids, in grid order
    std::vector<RiaCoarseningBox> coarseningBoxes() const;

    // Cell counts in I, J and K for all grids, main grid first
    std::vector<std::array<size_t, 3>> gridDimensions() const;

    // Dates and days since simulation start of the time steps. Nullopt if no result with time steps exists.
    static std::optional<std::vector<QDateTime>> timeStepDates( const RigEclipseCaseData* caseData );
    static std::optional<std::vector<double>>    daysSinceStart( const RigEclipseCaseData* caseData );

private:
    const RigEclipseCaseData* m_caseData;
    std::vector<size_t>       m_globalCoarseningBoxIndexStart;
};
