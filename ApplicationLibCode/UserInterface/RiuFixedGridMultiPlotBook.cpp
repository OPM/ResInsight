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
#include "RiuFixedGridMultiPlotBook.h"

#include "RimMultiPlot.h"

#include "RiuFixedGridMultiPlotPage.h"
#include "RiuFixedGridPlacement.h"

#include "RiuPlotWidget.h"

#include "cafAssert.h"

#include <QDebug>
#include <QList>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuFixedGridMultiPlotBook::RiuFixedGridMultiPlotBook( RimMultiPlot* plotDefinition, QWidget* parent )
    : RiuMultiPlotBook( plotDefinition, parent )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuFixedGridMultiPlotBook::~RiuFixedGridMultiPlotBook()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuFixedGridMultiPlotBook::createPages()
{
    CAF_ASSERT( m_plotDefinition );

    QList<QPointer<RiuPlotWidget>> plotWidgets = visiblePlotWidgets();

    std::vector<int> colSpans;
    for ( const auto& plotWidget : plotWidgets )
    {
        colSpans.push_back( plotWidget->colSpan() );
    }

    auto cells = RiuFixedGridPlacement::place( colSpans, m_plotDefinition->columnCount(), m_plotDefinition->rowsPerPage() );

    m_plotDefinition->clearLayoutInfo();

    RiuFixedGridMultiPlotPage* page = createFixedGridPage();

    for ( int visibleIndex = 0; visibleIndex < plotWidgets.size(); ++visibleIndex )
    {
        while ( static_cast<int>( m_pages.size() ) <= cells[visibleIndex].page )
        {
            page = createFixedGridPage();
        }

        page->addPlot( plotWidgets[visibleIndex] );
    }

    // Set page numbers in title when there's more than one page
    updatePageTitles();
    adjustBookFrame();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuFixedGridMultiPlotPage* RiuFixedGridMultiPlotBook::createFixedGridPage()
{
    auto page = new RiuFixedGridMultiPlotPage( m_plotDefinition, this );
    page->setHostsCommonLegend( m_pages.isEmpty() );

    applyPageSettings( page );

    m_pages.push_back( page );
    m_bookLayout->addWidget( page );

    page->setVisible( true );
    return page;
}
