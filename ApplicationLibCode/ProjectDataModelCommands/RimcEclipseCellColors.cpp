/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026- Equinor ASA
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

#include "RimcEclipseCellColors.h"

#include "RimEclipseCellColors.h"
#include "RimRegularLegendConfig.h"

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimEclipseCellColors, RimcEclipseCellColors_legend, "Legend" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcEclipseCellColors_legend::RimcEclipseCellColors_legend( caf::PdmObjectHandle* self )
    : caf::PdmObjectMethod( self, PdmObjectMethod::NullPointerType::NULL_IS_VALID, PdmObjectMethod::ResultType::PERSISTENT_TRUE )
{
    CAF_PDM_InitObject( "Legend",
                        "",
                        "",
                        "The color legend of the current result. Each result variable has its own legend, so call this again after "
                        "changing the result. None for a ternary saturation result" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcEclipseCellColors_legend::execute()
{
    auto cellColors = self<RimEclipseCellColors>();
    if ( !cellColors ) return std::unexpected( "No cell result found" );

    if ( cellColors->isTernarySaturationSelected() ) return nullptr;

    return cellColors->legendConfig();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimcEclipseCellColors_legend::classKeywordReturnedType() const
{
    return RimRegularLegendConfig::classKeywordStatic();
}
