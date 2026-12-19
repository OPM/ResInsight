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

#include "RimSummaryCase.h"
#include "RimSummaryEnsemble.h"
#include "RimWellRftEnsembleCurveSet.h"
#include "RimWellRftPlot.h"

#include <optional>
#include <variant>

namespace
{
class EnsembleWithCustomColor : public RimSummaryEnsemble
{
public:
    std::optional<cvf::Color3f> customColor() const override { return m_color; }

    void setColor( std::optional<cvf::Color3f> color )
    {
        m_color = color;
        onCustomColorChanged();
    }

private:
    std::optional<cvf::Color3f> m_color;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// The curve set follows the custom color of its ensemble, and keeps its color when the color is disabled outside a plot
//--------------------------------------------------------------------------------------------------
TEST( RimWellRftPlotTest, EnsembleCurveSetFollowsEnsembleCustomColor )
{
    EnsembleWithCustomColor ensemble;

    RimWellRftEnsembleCurveSet curveSet;
    curveSet.setEnsemble( &ensemble );

    const cvf::Color3f initialColor = curveSet.curveColor( nullptr, nullptr );
    const cvf::Color3f customColor( 0.1f, 0.2f, 0.9f );
    ASSERT_NE( initialColor, customColor );

    ensemble.setColor( customColor );
    EXPECT_EQ( customColor, curveSet.curveColor( nullptr, nullptr ) );

    ensemble.setColor( std::nullopt );
    EXPECT_EQ( customColor, curveSet.curveColor( nullptr, nullptr ) );
}

//--------------------------------------------------------------------------------------------------
/// A plot with no selected sources must not report a summary case or ensemble data source
//--------------------------------------------------------------------------------------------------
TEST( RimWellRftPlotTest, DataSourceWithoutSelectedSources )
{
    RimWellRftPlot plot;

    auto dataSource = plot.dataSource();

    EXPECT_TRUE( std::holds_alternative<std::monostate>( dataSource ) );
    EXPECT_EQ( nullptr, std::get_if<RimSummaryCase*>( &dataSource ) );
    EXPECT_EQ( nullptr, std::get_if<RimSummaryEnsemble*>( &dataSource ) );
}
