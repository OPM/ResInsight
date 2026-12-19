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

#include "RimCheckComponent.h"

#include "RimComponentFieldTools.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCheckComponent::RimCheckComponent( caf::PdmObject* owner )
{
    static caf::PdmUiItemInfo uiItemInfo( "Active",
                                          QString(),
                                          caf::PdmAbstractFieldScriptingCapability::helpString( QString(), "IsChecked" ),
                                          QString(),
                                          "IsChecked" );

    RimComponentFieldTools::initScriptableField( owner, &m_isChecked, "IsChecked", true, &uiItemInfo );
    m_isChecked.uiCapability()->setUiHidden( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimCheckComponent::isChecked() const
{
    return m_isChecked();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimCheckComponent::setCheckState( bool checkState )
{
    m_isChecked = checkState;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmField<bool>* RimCheckComponent::field()
{
    return &m_isChecked;
}
