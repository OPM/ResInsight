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

#include "RimNotesComponent.h"

#include "RimComponentFieldTools.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimNotesComponent::RimNotesComponent( caf::PdmObject* owner )
{
    static caf::PdmUiItemInfo uiItemInfo( "Notes",
                                          QString(),
                                          caf::PdmAbstractFieldScriptingCapability::helpString( QString(), "Notes" ),
                                          QString(),
                                          "Notes" );

    RimComponentFieldTools::initScriptableField( owner, &m_notes, "Notes", QString(), &uiItemInfo );
    m_notes.uiCapability()->setUiHidden( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimNotesComponent::notes() const
{
    return m_notes();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimNotesComponent::setNotes( const QString& notes )
{
    m_notes = notes;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmField<QString>* RimNotesComponent::field()
{
    return &m_notes;
}
