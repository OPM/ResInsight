/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2022     Equinor ASA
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

#include "RiuFixedGridMultiPlotPage.h"

#include "RimMultiPlot.h"
#include "RimPlot.h"

#include "RiuFixedGridPlacement.h"
#include "RiuPlotWidget.h"
#include "RiuQwtLegendOverlayContentFrame.h"
#include "RiuQwtPlotLegend.h"

#include <QLabel>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <limits>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuFixedGridMultiPlotPage::RiuFixedGridMultiPlotPage( RimMultiPlot* plotDefinition, QWidget* parent )
    : RiuMultiPlotPage( plotDefinition, parent )
    , m_multiPlot( plotDefinition )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuFixedGridMultiPlotPage::~RiuFixedGridMultiPlotPage()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuFixedGridMultiPlotPage::reinsertPlotWidgets()
{
    if ( m_gridLayout )
    {
        for ( int phIdx = 0; phIdx < m_placeholderWidgets.size(); phIdx++ )
        {
            m_gridLayout->removeWidget( m_placeholderWidgets[phIdx] );
            m_placeholderWidgets[phIdx]->hide();
        }
    }

    clearGridLayout();
    updateTitleFont();

    QList<QPointer<QLabel>>                   subTitles    = subTitlesForVisiblePlots();
    QList<QPointer<RiuQwtPlotLegend>>         legends      = legendsForVisiblePlots();
    QList<QPointer<RiuDraggableOverlayFrame>> legendFrames = legendFramesForVisiblePlots();
    QList<QPointer<RiuPlotWidget>>            plotWidgets  = visiblePlotWidgets();

    std::vector<int> requestedColSpans;
    for ( const auto& plotWidget : plotWidgets )
    {
        requestedColSpans.push_back( plotWidget->colSpan() );
    }

    int rows = m_multiPlot->rowsPerPage();
    int cols = m_multiPlot->columnCount();

    // Unlimited column count is reported as the maximum integer value. Show all plots in one row using the columns they require.
    if ( cols == std::numeric_limits<int>::max() )
    {
        rows = 1;
        cols = 0;
        for ( int requestedColSpan : requestedColSpans )
        {
            cols += RiuFixedGridPlacement::resolveColSpan( requestedColSpan, std::numeric_limits<int>::max() );
        }
    }
    cols = std::max( 1, cols );

    // The book assigns plots to pages with the same placement, so all plots on this page fit in the grid
    auto cells = RiuFixedGridPlacement::place( requestedColSpans, cols, rows );

    std::vector<std::vector<bool>> occupied( rows, std::vector<bool>( cols, false ) );

    m_visibleIndexToPositionMapping.clear();

    for ( int visibleIndex = 0; visibleIndex < plotWidgets.size(); ++visibleIndex )
    {
        const auto& cell = cells[visibleIndex];
        if ( cell.page != 0 ) continue;

        auto plotWidget = plotWidgets[visibleIndex];

        m_visibleIndexToPositionMapping[visibleIndex] = std::make_pair( cell.row, cell.column );

        reinsertPlotWidget( plotWidget,
                            legends[visibleIndex],
                            legendFrames[visibleIndex],
                            subTitles[visibleIndex],
                            cell.row,
                            cell.column,
                            1,
                            cell.colSpan );

        if ( auto plot = plotWidget->plotDefinition() ) m_multiPlot->setLayoutInfo( plot, cell.row, cell.column );

        for ( int c = cell.column; c < cell.column + cell.colSpan; c++ )
        {
            occupied[cell.row][c] = true;
        }
    }

    int emptyCellCount = 0;
    for ( const auto& rowCells : occupied )
    {
        emptyCellCount += static_cast<int>( std::count( rowCells.begin(), rowCells.end(), false ) );
    }
    reservePlaceholders( emptyCellCount );

    int phIndex = 0;
    for ( int row = 0; row < rows; row++ )
    {
        for ( int column = 0; column < cols; column++ )
        {
            if ( occupied[row][column] ) continue;

            m_gridLayout->addWidget( m_placeholderWidgets[phIndex], row * 3 + 2, column );
            m_gridLayout->setRowStretch( row * 3 + 2, 1 );
            m_gridLayout->setColumnStretch( column, 6 );
            m_placeholderWidgets[phIndex]->show();
            phIndex++;
        }
    }

    updateCommonLegend();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuFixedGridMultiPlotPage::reservePlaceholders( int count )
{
    while ( m_placeholderWidgets.size() < count )
    {
        m_placeholderWidgets.push_back( new QWidget( this ) );
    }
}
