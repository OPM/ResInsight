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

#include "RimObjectNote.h"

CAF_PDM_SOURCE_INIT( RimObjectNote, "ObjectNote" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimObjectNote::RimObjectNote()
    : m_notes( this )
{
    CAF_PDM_InitObject( "Object Note" );

    CAF_PDM_InitFieldNoDefault( &m_targetObject, "TargetObject", "Object" );
    m_targetObject.uiCapability()->setUiHidden( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject* RimObjectNote::targetObject() const
{
    return m_targetObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimObjectNote::setTargetObject( caf::PdmObject* object )
{
    m_targetObject = object;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimObjectNote::notes() const
{
    return m_notes.notes();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimObjectNote::setNotes( const QString& notes )
{
    m_notes.setNotes( notes );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* RimObjectNote::notesField()
{
    return m_notes.field();
}

//--------------------------------------------------------------------------------------------------
/// The notes icon is shown next to the target object in the project tree
//--------------------------------------------------------------------------------------------------
void RimObjectNote::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == m_notes.field() && m_targetObject() ) m_targetObject->updateConnectedEditors();
}
