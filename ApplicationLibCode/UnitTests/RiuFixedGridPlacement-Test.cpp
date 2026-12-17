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

#include "gtest/gtest.h"

#include "RiuFixedGridPlacement.h"

#include <limits>

//--------------------------------------------------------------------------------------------------
TEST( RiuFixedGridPlacement, unlimitedColSpanFillsRowAndEveryPlotGetsACell )
{
    // Col span -1 is RimPlot::UNLIMITED
    auto cells = RiuFixedGridPlacement::place( { -1, 1, 1 }, 2, 1 );

    ASSERT_EQ( 3u, cells.size() );
    EXPECT_EQ( 0, cells[0].page );
    EXPECT_EQ( 2, cells[0].colSpan );
    EXPECT_EQ( 1, cells[1].page );
    EXPECT_EQ( 0, cells[1].column );
    EXPECT_EQ( 1, cells[2].page );
    EXPECT_EQ( 1, cells[2].column );
}

//--------------------------------------------------------------------------------------------------
TEST( RiuFixedGridPlacement, spanThatDoesNotFitMovesToNextRowOrPage )
{
    auto cells = RiuFixedGridPlacement::place( { 2, 2, 2 }, 3, 2 );

    ASSERT_EQ( 3u, cells.size() );
    EXPECT_EQ( 0, cells[0].row );
    EXPECT_EQ( 1, cells[1].row );
    EXPECT_EQ( 0, cells[1].column );
    EXPECT_EQ( 2, cells[1].colSpan );
    EXPECT_EQ( 1, cells[2].page );
    EXPECT_EQ( 0, cells[2].row );
    EXPECT_EQ( 0, cells[2].column );
}

//--------------------------------------------------------------------------------------------------
TEST( RiuFixedGridPlacement, unlimitedColumnsKeepsAllPlotsInOneRow )
{
    const int unlimited = std::numeric_limits<int>::max();

    auto cells = RiuFixedGridPlacement::place( { 1, -1, 3, 1 }, unlimited, 2 );

    ASSERT_EQ( 4u, cells.size() );
    for ( size_t i = 0; i < cells.size(); i++ )
    {
        EXPECT_EQ( 0, cells[i].page );
        EXPECT_EQ( 0, cells[i].row );
    }
    EXPECT_EQ( 1, cells[1].colSpan );
    EXPECT_EQ( 5, cells[3].column );
}
