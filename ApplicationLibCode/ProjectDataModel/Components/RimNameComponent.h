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

#include <QString>

namespace caf
{
class PdmObject;
}

//==================================================================================================
/// Adds the scriptable field "Name" to the owner. Use as a member of a PdmObject, and return field() from
/// userDescriptionField() to show the name in the project tree.
//==================================================================================================
class RimNameComponent
{
public:
    explicit RimNameComponent( caf::PdmObject* owner );

    RimNameComponent( const RimNameComponent& )            = delete;
    RimNameComponent& operator=( const RimNameComponent& ) = delete;

    QString name() const;
    void    setName( const QString& name );

    caf::PdmField<QString>* field();

private:
    caf::PdmField<QString> m_name;
};
