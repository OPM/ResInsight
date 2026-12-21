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

#include "cvfVector3.h"

#include <array>
#include <cstddef>

class RigGridBase;

//--------------------------------------------------------------------------------------------------
/// Cell centers and corners as exposed to scripting interfaces. The internal representation of depth
/// is negative, so the z value is flipped to positive depth. Shared by the Octave socket interface and
/// the gRPC interface.
//--------------------------------------------------------------------------------------------------
class RiaCellGeometry
{
public:
    enum class CornerOrder
    {
        // The order of RigGridBase::cellCornerVertices
        Geometry,
        // The order used by reservoir simulators (Eclipse corner point order)
        ReservoirSimulator
    };

    static cvf::Vec3d center( const RigGridBase& grid, size_t gridLocalCellIndex );
    static std::array<cvf::Vec3d, 8> corners( const RigGridBase& grid, size_t gridLocalCellIndex, CornerOrder order = CornerOrder::Geometry );
};
