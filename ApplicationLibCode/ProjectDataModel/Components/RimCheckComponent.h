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

namespace caf
{
class PdmObject;
}

//==================================================================================================
/// Adds the scriptable field "IsChecked" to the owner. Use as a member of a PdmObject, and return field() from
/// objectToggleField() to show a check box in the project tree.
//==================================================================================================
class RimCheckComponent
{
public:
    explicit RimCheckComponent( caf::PdmObject* owner );

    RimCheckComponent( const RimCheckComponent& )            = delete;
    RimCheckComponent& operator=( const RimCheckComponent& ) = delete;

    bool isChecked() const;
    void setCheckState( bool checkState );

    caf::PdmField<bool>* field();

private:
    caf::PdmField<bool> m_isChecked;
};
