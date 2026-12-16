#pragma once

#include "cafPdmField.h"
#include "cafPdmObject.h"

//==================================================================================================
/// Used to test the notes field of caf::PdmObject together with caf::PdmUiNotesPanel.
///
/// Manual test checklist:
///   1. Select the object. The "Notes" field must never be visible in the property editor.
///   2. Use the Notes dock to write Markdown (heading, bold, list, <b>, &amp;, multi-line, non-ASCII) and
///      toggle back to the rendered view.
///   3. File -> Save Project. The project file must only contain a <Notes> element for objects with text.
///      Clear the text of a note, save again and verify that its <Notes> element is gone.
///   4. File -> Load Project. The notes must be restored and render as Markdown.
///   5. Edit -> "Set notes on selected object" changes the notes programmatically (stands in for scripting
///      and undo). The dock must update without reselecting the object.
///   6. Select several objects, no object, and remove the selected object. The dock must be cleared
///      without crashing.
//==================================================================================================
class NotesTestObject : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    NotesTestObject();

private:
    caf::PdmField<QString> m_name;
    caf::PdmField<int>     m_value;
};

//==================================================================================================
/// Same as NotesTestObject, but with a custom ordering where the remaining fields are not skipped.
/// The notes field must stay hidden in the property editor in this case as well.
//==================================================================================================
class NotesTestObjectCustomOrdering : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    NotesTestObjectCustomOrdering();

private:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;

private:
    caf::PdmField<QString> m_name;
    caf::PdmField<int>     m_value;
};
