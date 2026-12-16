# Markdown notes on project objects

Every `caf::PdmObject` carries an optional Markdown text, stored in the `Notes` field. The text is shown and edited in the
**Notes** dock, which is available in both the 3D main window and the plot main window (Window > Windows menu).

## Data model

- `caf::PdmObject::notes()`, `setNotes()` and `notesField()` give access to the text.
- The field is hidden from all property editors (`setUiHidden( true )`).
- The field is created on demand: objects without notes carry no `Notes` field, only a null pointer. `notes()` never creates it,
  `setNotes()` creates it for non-empty text, and `notesField()` always creates it. When a project file containing a `<Notes>`
  element is read, `PdmXmlObjectHandle::createFieldOnDemand()` creates it on the loaded object. This keeps the per-object memory
  cost of the feature negligible (about 8 bytes for an object without notes).
- The field is not written to the project file when empty. This is controlled by the generic field flag
  `PdmXmlFieldHandle::setSkipWriteIfEmpty( true )` together with the virtual `PdmXmlFieldHandle::isEmpty()`, which is honoured by
  `PdmXmlObjectHandle::writeFields()`. The flag is opt-in, so all other fields are unaffected, and project files without notes
  are unchanged.

## User interface

- `caf::PdmUiNotesPanel` (`Fwk/AppFwk/cafUserInterface`) renders the notes as Markdown and has an edit mode for the raw text.
  Edits are committed through `PdmUiCommandSystemProxy`, so undo/redo works.
- The panel is fed from the selection of the project trees and shows the notes of the selected object when exactly one object is
  selected. It is cleared on project close.
- The panel does not load external resources, and only opens http/https links externally.
- The same panel is used in `cafTestApplication`, which has test objects and a manual test checklist
  (`Fwk/AppFwk/cafTests/cafTestApplication/PdmObjects/NotesTestObject.h`).

## Python

`notes` is a property on `rips.PdmObjectBase`. It is transferred as raw UTF-8 text, outside the type conversion used for
scriptable fields. Assigning to it (or calling `set_notes()`) stores the text in ResInsight immediately, so `update()` is
not needed. `update()` never sends the notes, and other locally modified fields are not sent by the notes setter:

```python
plot.notes = "# Summary\n\nThis plot shows the **history match**."
print(plot.notes)
```

If ResInsight rejects the value, `RipsError` is raised and the previous notes are kept.

Notes are not a scriptable field, because `cafPdmScripting` depends on `cafProjectDataModel`. They are handled explicitly in
`RiaGrpcServiceInterface::copyPdmObjectFromCafToRips()` and `copyPdmObjectFromRipsToCaf()`.

## Out of scope

Rendering the notes inside plots (captions, plot area, snapshots and export) is not part of this feature.
