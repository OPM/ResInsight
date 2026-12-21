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

#include "RiaGridPropertyReader.h"

#include <array>
#include <optional>
#include <vector>

class RigEclipseCaseData;
class RimEclipseCase;

//--------------------------------------------------------------------------------------------------
/// Resolves the cells selected in the 3D views. Shared by the Octave socket interface and the gRPC
/// interface. Must be used from the application thread, as the selection is owned by the GUI.
//--------------------------------------------------------------------------------------------------
class RiaSelectedCellTools
{
public:
    // The selected cells belonging to the case, in selection order
    static std::vector<RiaGridCellRef> eclipseCells( const RimEclipseCase* eclipseCase );

    // Zero based I, J and K of the cell. Nullopt if the cell index is outside the grid.
    static std::optional<std::array<size_t, 3>> ijk( const RigEclipseCaseData* caseData, const RiaGridCellRef& cell );
};
