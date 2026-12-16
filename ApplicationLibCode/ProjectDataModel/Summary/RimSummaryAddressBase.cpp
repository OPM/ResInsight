/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RimSummaryAddressBase.h"

#include "RimCurveStyleRules.h"
#include "RimCurveStyleSettings.h"
#include "RimProject.h"

CAF_PDM_ABSTRACT_SOURCE_INIT( RimSummaryAddressBase, "RimSummaryAddressBase" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSummaryAddressBase::RimSummaryAddressBase()
{
    CAF_PDM_InitObject( "SummaryAddress", ":/DataVector.svg", "", "" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSummaryAddressBase::~RimSummaryAddressBase()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimSummaryAddressBase::isEnsemble() const
{
    return ensembleId() >= 0;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSummaryAddressBase::updateUiNameAndIcon()
{
    setUiName( quantityName() );
    setUiIconFromResourceString( iconResourceText() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimSummaryAddressBase::iconResourceText() const
{
    if ( address().id() != -1 ) return ":/DataVectorCalculated.svg";

    return ":/DataVector.svg";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSummaryAddressBase::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
/// Tag showing the global color and symbol assigned to the vector
//--------------------------------------------------------------------------------------------------
std::vector<caf::PdmUiTreeViewItemTag> RimSummaryAddressBase::treeItemTags()
{
    auto project = RimProject::current();
    if ( !project || !project->curveStyleRules() ) return {};

    const auto value = RimCurveStyleSettings::dimensionValue( RimCurveStyleSettings::Dimension::VECTOR, address(), "" );
    return project->curveStyleRules()->curveStyleRuleTags( RimCurveStyleSettings::Dimension::VECTOR, QString::fromStdString( value ) );
}
