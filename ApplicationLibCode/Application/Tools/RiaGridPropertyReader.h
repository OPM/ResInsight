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

#include "RiaPorosityModel.h"

#include "RigEclipseResultAddress.h"

#include <cstddef>
#include <optional>
#include <vector>

class RigEclipseCaseData;

//--------------------------------------------------------------------------------------------------
/// A cell identified by grid index and grid local cell index
//--------------------------------------------------------------------------------------------------
struct RiaGridCellRef
{
    size_t gridIndex;
    size_t gridLocalCellIndex;
};

//--------------------------------------------------------------------------------------------------
/// Read-only, bounded access to the values of one result for all cells of one grid, in grid cell
/// order, or for an explicit list of cells. Shared by the Octave socket interface and the gRPC
/// interface.
///
/// Values are read through the result accessors, so derived and combined results work as well as
/// stored ones. Reading never modifies the stored result. The accessor is created for every chunk,
/// so no reference to stored data is kept between calls.
//--------------------------------------------------------------------------------------------------
class RiaGridPropertyReader
{
public:
    // Returns nullopt if the grid does not exist or the result can not be found or loaded. If
    // 'infinityReplacement' is set, cells without a value (stored as HUGE_VAL) are replaced by it.
    static std::optional<RiaGridPropertyReader> open( RigEclipseCaseData*            caseData,
                                                      size_t                         gridIndex,
                                                      RiaDefines::PorosityModelType  porosityModel,
                                                      const RigEclipseResultAddress& address,
                                                      std::optional<double>          infinityReplacement );

    // Returns nullopt if a cell is outside the case, or if the result can not be found or loaded.
    // The values are returned in the order of the cells.
    static std::optional<RiaGridPropertyReader> openForCells( RigEclipseCaseData*                caseData,
                                                              const std::vector<RiaGridCellRef>& cells,
                                                              RiaDefines::PorosityModelType      porosityModel,
                                                              const RigEclipseResultAddress&     address,
                                                              std::optional<double>              infinityReplacement );

    size_t frameCount() const;

    // Number of values in each frame, the number of cells in the grid or in the cell list
    size_t valueCount() const;

    // Positions the cursor at the first value of a frame. Returns false if the frame does not exist.
    bool beginFrame( size_t frameIndex );

    // Reads up to maxCount values from the current frame. Returns the number of values written to
    // dest. Returns 0 when the frame is exhausted.
    size_t read( double* dest, size_t maxCount );

private:
    RiaGridPropertyReader( RigEclipseCaseData*            caseData,
                           size_t                         gridIndex,
                           RiaDefines::PorosityModelType  porosityModel,
                           const RigEclipseResultAddress& address,
                           std::optional<double>          infinityReplacement );

private:
    RigEclipseCaseData*                        m_caseData;
    size_t                                     m_gridIndex;
    std::optional<std::vector<RiaGridCellRef>> m_cells;
    RiaDefines::PorosityModelType              m_porosityModel;
    RigEclipseResultAddress                    m_address;
    std::optional<double>                      m_infinityReplacement;
    size_t                                     m_frameIndex;
    size_t                                     m_nextCell;
};
