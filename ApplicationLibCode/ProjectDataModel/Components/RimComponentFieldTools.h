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

#pragma once

#include "cafPdmField.h"
#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObject.h"

//==================================================================================================
/// Registers a field owned by a component on a PdmObject, equivalent to CAF_PDM_InitScriptableField
//==================================================================================================
namespace RimComponentFieldTools
{
template <typename T>
void initScriptableField( caf::PdmObject* owner, caf::PdmField<T>* field, const QString& keyword, const T& defaultValue, caf::PdmUiItemInfo* uiItemInfo )
{
    caf::addXmlCapabilityToField( field );
    caf::addUiCapabilityToField( field );
    caf::configureCapabilities( field );
    caf::registerClassWithField( owner->classKeyword(), field );

    owner->addFieldUi( field, keyword, defaultValue, uiItemInfo );

    caf::AddScriptingCapabilityToField( field, keyword );
}
} // namespace RimComponentFieldTools
