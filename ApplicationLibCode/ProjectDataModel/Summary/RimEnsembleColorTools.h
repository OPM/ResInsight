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

#include "cafPdmUiTreeAttributes.h"

#include "cvfColor3.h"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

// Shared by the objects that can define a color for the ensembles created from them, stored as a check box and a color
namespace RimEnsembleColorTools
{
std::optional<cvf::Color3f> customColor( const std::pair<bool, cvf::Color3f>& enabledAndColor );

// Lets the user pick a color. Returns nothing if the dialog is canceled or the color is unchanged.
std::optional<cvf::Color3f> editColor( const cvf::Color3f& currentColor );

caf::PdmUiTreeViewItemTag colorTag( const cvf::Color3f& color, const std::function<void( size_t )>& onClicked );

// The color to use when the custom color is enabled. A color selected by the user is kept. The initial default color is
// replaced by the first palette color not in usedColors, so the ensembles get different colors.
cvf::Color3f unusedEnsembleColor( const cvf::Color3f& currentColor, const std::vector<cvf::Color3f>& usedColors );
} // namespace RimEnsembleColorTools
