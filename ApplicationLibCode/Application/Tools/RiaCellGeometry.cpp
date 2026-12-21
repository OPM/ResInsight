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

#include "RiaCellGeometry.h"

#include "RigCell.h"
#include "RigGridBase.h"

#include "cvfStructGrid.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::Vec3d RiaCellGeometry::center( const RigGridBase& grid, size_t gridLocalCellIndex )
{
    cvf::Vec3d center = grid.cell( gridLocalCellIndex ).center();
    center.z() *= -1;
    return center;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::array<cvf::Vec3d, 8> RiaCellGeometry::corners( const RigGridBase& grid, size_t gridLocalCellIndex, CornerOrder order )
{
    const std::array<cvf::Vec3d, 8> cornerVerts = grid.cellCornerVertices( gridLocalCellIndex );

    std::array<cvf::Vec3d, 8> result;
    for ( size_t cornerIdx = 0; cornerIdx < 8; cornerIdx++ )
    {
        const size_t sourceIdx = ( order == CornerOrder::ReservoirSimulator )
                                     ? cvf::StructGridInterface::reservoirSimulatorCornerIndexMapping()[cornerIdx]
                                     : cornerIdx;

        result[cornerIdx]     = cornerVerts[sourceIdx];
        result[cornerIdx].z() = -result[cornerIdx].z();
    }

    return result;
}
