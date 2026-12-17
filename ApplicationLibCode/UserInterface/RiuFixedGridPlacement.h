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

#include <vector>

//==================================================================================================
/// Placement of sub plots in a fixed rows x columns grid, shared by RiuFixedGridMultiPlotBook (page
/// assignment) and RiuFixedGridMultiPlotPage (cell assignment) so that both resolve spans identically.
//==================================================================================================
namespace RiuFixedGridPlacement
{
struct Cell
{
    int page    = 0;
    int row     = 0;
    int column  = 0;
    int colSpan = 1;
};

// Resolves the requested column span to a value in [1, columns]. An unlimited (non-positive) span
// fills a complete row, or a single column if the number of columns is unlimited.
int resolveColSpan( int requestedColSpan, int columns );

// Places the sub plots in order. A plot that does not fit in the remaining columns of a row is moved to
// the next row, and to a new page if the current row is the last one on the page.
std::vector<Cell> place( const std::vector<int>& requestedColSpans, int columns, int rowsPerPage );
} // namespace RiuFixedGridPlacement
