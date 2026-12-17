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
#pragma once

#include "RiuMultiPlotPage.h"

class RimMultiPlot;

#include <QList>
#include <QPointer>
#include <QWidget>

//==================================================================================================
/// A page that always fills the full rows x columns grid, using placeholders for unused cells. This
/// keeps the size of the sub plots independent of the number of plots on the page.
//==================================================================================================
class RiuFixedGridMultiPlotPage : public RiuMultiPlotPage
{
    Q_OBJECT

public:
    RiuFixedGridMultiPlotPage( RimMultiPlot* plotDefinition, QWidget* parent = nullptr );
    ~RiuFixedGridMultiPlotPage() override;

protected:
    void reinsertPlotWidgets() override;

    void reservePlaceholders( int count );

private:
    RimMultiPlot*            m_multiPlot;
    QList<QPointer<QWidget>> m_placeholderWidgets;
};
