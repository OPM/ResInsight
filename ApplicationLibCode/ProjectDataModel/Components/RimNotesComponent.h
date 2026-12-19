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
/// Adds the scriptable field "Notes" to the owner. The field is hidden in the UI. Use as a member of a PdmObject, and return field() from
/// notesField().
//==================================================================================================
class RimNotesComponent
{
public:
    explicit RimNotesComponent( caf::PdmObject* owner );

    RimNotesComponent( const RimNotesComponent& )            = delete;
    RimNotesComponent& operator=( const RimNotesComponent& ) = delete;

    QString notes() const;
    void    setNotes( const QString& notes );

    caf::PdmField<QString>* field();

private:
    caf::PdmField<QString> m_notes;
};
