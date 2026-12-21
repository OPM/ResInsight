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

#include "cafPdmChildArrayField.h"
#include "cafPdmObject.h"
#include "cafPdmUiTreeAttributes.h"

#include <QString>

#include <vector>

class RimObjectNote;

//==================================================================================================
/// Holds the notes attached to objects that do not have a notes field themselves. Owned by RimProject,
/// and saved in the project file. Objects having their own notes field, see
/// PdmUiObjectHandle::notesField(), keep their notes in that field and have no entry here.
//==================================================================================================
class RimObjectNotesCollection : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RimObjectNotesCollection();

    // The collection of the current project, nullptr if there is no project
    static RimObjectNotesCollection* current();

    // The text of the object's own notes field, or of its entry in the collection. Empty if there are no notes
    static QString notesFor( caf::PdmObject* object );

    // Writes to the object's own notes field if present. Otherwise, the entry in the collection is created when
    // needed, and removed if the text is empty. Returns false if the object cannot hold notes.
    static bool setNotesFor( caf::PdmObject* object, const QString& notes );

    // True if notes are kept in the collection for this object, false if the object has a notes field of its own
    static bool usesCollection( caf::PdmObject* object );

    // True if the object can get an entry that survives saving and loading the project. The object must be
    // reachable from the project through saved fields.
    static bool canHoldNotes( caf::PdmObject* object );

    // A tag with the notes icon if the object has notes, shown next to the object in the project tree
    static std::vector<caf::PdmUiTreeViewItemTag> treeItemTagsFor( caf::PdmObjectHandle* object );

    // The entry holding the notes of an object, nullptr if there is none
    static caf::PdmObject* entryHolderFor( caf::PdmObject* object );

    std::vector<RimObjectNote*> notes() const;
    RimObjectNote*              noteFor( const caf::PdmObject* object ) const;

    // Returns nullptr if the object cannot hold notes. In the collection of the project, the object must also
    // fulfil canHoldNotes().
    RimObjectNote* addNoteFor( caf::PdmObject* object );

    // Removing entries clears the undo stack, as pending undo commands refer to the entries by index
    void removeNoteFor( const caf::PdmObject* object );
    void removeOrphanedNotes();
    void deleteAllNotes();

private:
    RimObjectNote* createNote( caf::PdmObject* object );

private:
    caf::PdmChildArrayField<RimObjectNote*> m_notes;
};
