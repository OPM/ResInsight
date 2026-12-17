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
#include "RiuFixedGridPlacement.h"

#include <algorithm>
#include <limits>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
int RiuFixedGridPlacement::resolveColSpan( int requestedColSpan, int columns )
{
    columns = std::max( 1, columns );

    if ( requestedColSpan < 1 )
    {
        return columns == std::numeric_limits<int>::max() ? 1 : columns;
    }

    return std::min( requestedColSpan, columns );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiuFixedGridPlacement::Cell> RiuFixedGridPlacement::place( const std::vector<int>& requestedColSpans, int columns, int rowsPerPage )
{
    columns     = std::max( 1, columns );
    rowsPerPage = std::max( 1, rowsPerPage );

    std::vector<Cell> cells;
    cells.reserve( requestedColSpans.size() );

    int page   = 0;
    int row    = 0;
    int column = 0;

    for ( int requestedColSpan : requestedColSpans )
    {
        int colSpan = resolveColSpan( requestedColSpan, columns );

        // Compare against the remaining columns to avoid overflow for an unlimited number of columns
        if ( colSpan > columns - column )
        {
            row++;
            column = 0;
        }

        if ( row >= rowsPerPage )
        {
            page++;
            row    = 0;
            column = 0;
        }

        cells.push_back( { page, row, column, colSpan } );
        column += colSpan;
    }

    return cells;
}
