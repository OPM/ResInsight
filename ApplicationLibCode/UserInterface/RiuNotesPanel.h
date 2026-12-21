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

#include "cafPdmPointer.h"

#include <QWidget>

#include <optional>
#include <vector>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QTextBrowser;

namespace caf
{
class PdmObject;
class PdmObjectHandle;
class PdmUiItem;
} // namespace caf

//==================================================================================================
/// Panel that shows the notes of a PdmObject rendered as Markdown. The notes are attached to the closest
/// notes holder, which is the object itself or the closest parent having notes. An object has notes if it has a
/// field returned from PdmUiObjectHandle::notesField(), or an entry in RimObjectNotesCollection. If there is no
/// notes holder, no notes are shown and editing is disabled.
/// The header links to the object the notes are about. Objects without a notes field of their own can get notes by
/// pressing the Enable Notes button, which adds an entry to RimObjectNotesCollection. Disable Notes removes the entry.
/// The raw Markdown can be edited by toggling edit mode, and the edits apply to the object holding the notes.
/// Edits are committed to the object shortly after the user stops typing, when leaving edit mode, when the panel
/// loses focus, or when another object is shown. If the notes change from outside while editing, the editor follows the change as long as
/// the user has not typed; typed text is kept and wins on commit.
//==================================================================================================
class RiuNotesPanel : public QWidget
{
    Q_OBJECT

public:
    explicit RiuNotesPanel( QWidget* parent = nullptr );
    ~RiuNotesPanel() override;

    // Shows the notes of the closest notes holder of the object. Passing nullptr, or an object
    // that is not a PdmObject, clears the panel.
    void showNotesFor( caf::PdmObjectHandle* object );

    // The object to show notes for given the selected items of a tree view. A selected field gives the object
    // owning the field. Returns nullptr unless exactly one item is selected.
    static caf::PdmObjectHandle* objectForSelection( const std::vector<caf::PdmUiItem*>& selectedItems );

    // The object holding the displayed notes
    caf::PdmObject* currentObject() const;

    // The object the displayed notes are about, the selected object or the closest parent having notes
    caf::PdmObject* notesSubject() const;

    // The object passed to showNotesFor
    caf::PdmObject* selectedObject() const;

    bool isEditing() const;
    void setEditing( bool enable );

    // Adds notes to the selected object if it has none of its own, or removes them. Returns false if not possible.
    bool enableNotes();
    bool disableNotes();

    // Writes the text in the editor to the object if it has changed
    void commitEdits();

    QString renderedHtml() const;

    QSize sizeHint() const override;

signals:
    // Emitted when the link to the object the displayed notes are about is clicked
    void objectLinkClicked( caf::PdmObject* object );

protected:
    bool eventFilter( QObject* watched, QEvent* event ) override;

private slots:
    void onToggleEditClicked();
    void onToggleNotesClicked();

private:
    class NotesEditor;

    void refreshFromObject();
    void updateModeUi();

private:
    NotesEditor* m_selectedEditor; // Follows the selected object
    NotesEditor* m_notesEditor; // Follows the object the displayed notes are attached to

    QLabel*         m_headerLabel;
    QPushButton*    m_toggleButton;
    QPushButton*    m_notesButton;
    QStackedWidget* m_stack;
    QTextBrowser*   m_browser;
    QPlainTextEdit* m_plainTextEdit;
    QTimer*         m_commitTimer; // Commits typed text when the user stops typing

    caf::PdmPointer<caf::PdmObject> m_subject;

    bool    m_isEditing;
    QString m_syncedText; // Text last known to be equal in the editor and in the object

    std::optional<QString> m_renderedMarkdown; // Notes shown in the browser, no value if a placeholder is shown
};
