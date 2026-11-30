/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RiuQwtPlotCurve.h"
#include "RiuQwtPlotWidget.h"

#include "qwt_plot.h"
#include "qwt_plot_intervalcurve.h"

//--------------------------------------------------------------------------------------------------
/// All sample setters must honor the swap, and error bars must be drawn along the swapped axis
//--------------------------------------------------------------------------------------------------
TEST( RiuQwtPlotCurve, XYSwapAppliesToAllSampleSetters )
{
    RiuQwtPlotWidget widget( nullptr );
    RiuQwtPlotCurve  curve( nullptr, "Test" );
    curve.updateErrorBarsAppearance( true, Qt::black );
    curve.attachToPlot( &widget );

    auto errorBars = [&]() -> QwtPlotIntervalCurve*
    {
        auto items = widget.qwtPlot()->itemList( QwtPlotItem::Rtti_PlotIntervalCurve );
        return items.empty() ? nullptr : static_cast<QwtPlotIntervalCurve*>( items.front() );
    };
    ASSERT_TRUE( errorBars() != nullptr );

    for ( bool swapped : { false, true } )
    {
        curve.setXYSwapped( swapped );
        const double expectedX = swapped ? 2.0 : 1.0;
        const double expectedY = swapped ? 1.0 : 2.0;

        curve.setSamplesValues( { 1.0 }, { 2.0 } );
        EXPECT_DOUBLE_EQ( expectedX, curve.sample( 0 ).first );
        EXPECT_DOUBLE_EQ( expectedY, curve.sample( 0 ).second );

        curve.setSamplesFromXValuesAndYValues( { 1.0 }, { 2.0 }, false );
        EXPECT_DOUBLE_EQ( expectedX, curve.sample( 0 ).first );
        EXPECT_DOUBLE_EQ( expectedY, curve.sample( 0 ).second );

        curve.setSamplesFromXYErrorValues( { 1.0 }, { 2.0 }, { 0.5 }, false, RiaCurveDataTools::ErrorAxis::ERROR_ALONG_Y_AXIS );
        EXPECT_DOUBLE_EQ( expectedX, curve.sample( 0 ).first );
        EXPECT_DOUBLE_EQ( expectedY, curve.sample( 0 ).second );
        EXPECT_EQ( swapped ? Qt::Horizontal : Qt::Vertical, errorBars()->orientation() );
    }
}
