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

#include "RimEnsembleColorTools.h"

#include "RiaColorTables.h"
#include "RiaColorTools.h"

#include "RimCurveStyleRule.h"

#include "cafPdmUiColorEditor.h"

#include <algorithm>

namespace RimEnsembleColorTools
{

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<cvf::Color3f> customColor( const std::pair<bool, cvf::Color3f>& enabledAndColor )
{
    if ( !enabledAndColor.first ) return std::nullopt;
    return enabledAndColor.second;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<cvf::Color3f> editColor( const cvf::Color3f& currentColor )
{
    const QColor sourceColor = RiaColorTools::toQColor( currentColor );
    const QColor newColor    = caf::PdmUiColorEditor::getColor( sourceColor );

    if ( !newColor.isValid() || newColor == sourceColor ) return std::nullopt;

    return RiaColorTools::fromQColorTo3f( newColor );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmUiTreeViewItemTag colorTag( const cvf::Color3f& color, const std::function<void( size_t )>& onClicked )
{
    auto tag     = caf::PdmUiTreeViewItemTag::create();
    tag.icon     = RimCurveStyleRule::swatchIcon( color );
    tag.position = caf::PdmUiTreeViewItemTag::Position::AT_END;
    tag.toolTip  = "Ensemble color. Click to change";
    tag.clicked  = onClicked;
    return tag;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::Color3f unusedEnsembleColor( const cvf::Color3f& currentColor, const std::vector<cvf::Color3f>& usedColors )
{
    // Compare rounded byte values, as a color read from a project file can differ slightly from the palette color
    auto roundedColor = []( const cvf::Color3f& color ) { return cvf::Color3ub( color.rByte(), color.gByte(), color.bByte() ); };

    auto isUsed = [&]( const cvf::Color3f& color )
    { return std::ranges::any_of( usedColors, [&]( const cvf::Color3f& used ) { return roundedColor( used ) == roundedColor( color ); } ); };

    const auto& palette = RiaColorTables::ensemblePaletteColors();

    const bool isDefaultColor = roundedColor( currentColor ) == roundedColor( palette.cycledColor3f( 0 ) );
    if ( !isDefaultColor || !isUsed( currentColor ) ) return currentColor;

    for ( size_t i = 0; i < palette.size(); i++ )
    {
        if ( !isUsed( palette.cycledColor3f( i ) ) ) return palette.cycledColor3f( i );
    }

    return currentColor;
}

} // namespace RimEnsembleColorTools
