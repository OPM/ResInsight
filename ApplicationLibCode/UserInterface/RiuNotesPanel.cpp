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

#include "RiuNotesPanel.h"

#include "Components/RimObjectNote.h"
#include "Components/RimObjectNotesCollection.h"

#include "cafPdmFieldHandle.h"
#include "cafPdmObject.h"
#include "cafPdmUiCommandSystemProxy.h"
#include "cafPdmUiFieldHandle.h"
#include "cafPdmUiItem.h"
#include "cafPdmUiObjectEditorHandle.h"
#include "cafPdmUiObjectHandle.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

//--------------------------------------------------------------------------------------------------
/// Notes can come from untrusted project files. Do not let the Markdown renderer load any resources
/// (local files or network images).
//--------------------------------------------------------------------------------------------------
class NotesBrowser : public QTextBrowser
{
public:
    explicit NotesBrowser( QWidget* parent )
        : QTextBrowser( parent )
    {
    }

protected:
    QVariant loadResource( int, const QUrl& ) override { return {}; }
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
static QString objectTitle( caf::PdmObject* object )
{
    QString title;
    if ( auto* uiObject = object->uiCapability() )
    {
        if ( auto* descriptionField = uiObject->userDescriptionField() )
        {
            if ( auto* uiField = descriptionField->uiCapability() ) title = uiField->uiValue().toString();
        }
        if ( title.isEmpty() ) title = uiObject->uiName();
    }
    if ( title.isEmpty() ) title = object->classKeyword();
    return title;
}

//--------------------------------------------------------------------------------------------------
/// The field returned from PdmUiObjectHandle::notesField(), nullptr if the object has no notes
//--------------------------------------------------------------------------------------------------
static caf::PdmFieldHandle* notesFieldOf( caf::PdmObject* object )
{
    if ( !object || !object->uiCapability() ) return nullptr;

    return object->uiCapability()->notesField();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
static QString notesText( caf::PdmObject* object )
{
    auto* field = notesFieldOf( object );
    if ( !field || !field->uiCapability() ) return {};

    return field->uiCapability()->uiValue().toString();
}

//--------------------------------------------------------------------------------------------------
/// The text as the editor returns it. The editor normalizes line endings and non-breaking spaces, so text
/// from the object must be normalized the same way before it is compared with the editor content.
//--------------------------------------------------------------------------------------------------
static QString editorText( const QString& text )
{
    QTextDocument document;
    document.setPlainText( text );
    return document.toPlainText();
}

//--------------------------------------------------------------------------------------------------
/// The object holding the notes, and the object the notes are about
//--------------------------------------------------------------------------------------------------
struct NotesLocation
{
    caf::PdmObject* holder  = nullptr;
    caf::PdmObject* subject = nullptr;
};

//--------------------------------------------------------------------------------------------------
/// The object itself, or the closest parent, having notes. Notes are held by the notes field of the object,
/// or by its entry in the notes collection.
//--------------------------------------------------------------------------------------------------
static NotesLocation findNotes( caf::PdmObject* object )
{
    caf::PdmObjectHandle* current = object;
    while ( current )
    {
        auto* candidate = dynamic_cast<caf::PdmObject*>( current );
        if ( notesFieldOf( candidate ) ) return { candidate, candidate };

        if ( candidate )
        {
            if ( auto* holder = RimObjectNotesCollection::entryHolderFor( candidate ) ) return { holder, candidate };
        }

        auto* parentField = current->parentField();
        current           = parentField ? parentField->ownerObject() : nullptr;
    }

    return {};
}

//--------------------------------------------------------------------------------------------------
/// Connects the panel to the object, so that the panel is refreshed when the object is updated
//--------------------------------------------------------------------------------------------------
class RiuNotesPanel::NotesEditor : public caf::PdmUiObjectEditorHandle
{
public:
    explicit NotesEditor( RiuNotesPanel* panel )
        : m_panel( panel )
    {
    }

protected:
    void configureAndUpdateUi( const QString& ) override { m_panel->refreshFromObject(); }
    void onPdmItemDeleted() override { m_panel->refreshFromObject(); }

private:
    RiuNotesPanel* m_panel;
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuNotesPanel::RiuNotesPanel( QWidget* parent )
    : QWidget( parent )
    , m_isEditing( false )
{
    m_selectedEditor = new NotesEditor( this );
    m_notesEditor    = new NotesEditor( this );

    m_headerLabel = new QLabel( this );
    m_headerLabel->setTextInteractionFlags( Qt::TextBrowserInteraction );
    m_headerLabel->setTextFormat( Qt::RichText );
    connect( m_headerLabel,
             &QLabel::linkActivated,
             [this]()
             {
                 if ( auto* object = notesSubject() ) emit objectLinkClicked( object );
             } );

    m_toggleButton = new QPushButton( this );
    connect( m_toggleButton, &QPushButton::clicked, this, &RiuNotesPanel::onToggleEditClicked );

    m_notesButton = new QPushButton( this );
    connect( m_notesButton, &QPushButton::clicked, this, &RiuNotesPanel::onToggleNotesClicked );

    m_browser = new NotesBrowser( this );
    m_browser->setOpenLinks( false );
    m_browser->setOpenExternalLinks( false );
    m_browser->setReadOnly( true );

    m_plainTextEdit = new QPlainTextEdit( this );
    m_plainTextEdit->setPlaceholderText( "Write notes using Markdown" );
    m_plainTextEdit->installEventFilter( this );

    // Typed text is written to the object when the user stops typing, so that the notes icon in the project
    // tree and other views of the notes follow the text
    const int commitDelayMs = 500;
    m_commitTimer           = new QTimer( this );
    m_commitTimer->setSingleShot( true );
    m_commitTimer->setInterval( commitDelayMs );
    connect( m_commitTimer, &QTimer::timeout, this, &RiuNotesPanel::commitEdits );
    connect( m_plainTextEdit, &QPlainTextEdit::textChanged, m_commitTimer, qOverload<>( &QTimer::start ) );

    m_stack = new QStackedWidget( this );
    m_stack->addWidget( m_browser );
    m_stack->addWidget( m_plainTextEdit );

    auto* headerLayout = new QHBoxLayout;
    headerLayout->addWidget( m_headerLabel, 1 );
    headerLayout->addWidget( m_notesButton );
    headerLayout->addWidget( m_toggleButton );

    auto* layout = new QVBoxLayout( this );
    layout->setContentsMargins( 4, 4, 4, 4 );
    layout->addLayout( headerLayout );
    layout->addWidget( m_stack, 1 );

    refreshFromObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuNotesPanel::~RiuNotesPanel()
{
    delete m_notesEditor;
    delete m_selectedEditor;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::showNotesFor( caf::PdmObjectHandle* object )
{
    commitEdits();
    m_isEditing = false;

    m_selectedEditor->setPdmObject( dynamic_cast<caf::PdmObject*>( object ) );
    refreshFromObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObjectHandle* RiuNotesPanel::objectForSelection( const std::vector<caf::PdmUiItem*>& selectedItems )
{
    if ( selectedItems.size() != 1 ) return nullptr;

    auto* item = selectedItems.front();
    if ( auto* object = dynamic_cast<caf::PdmObjectHandle*>( item ) ) return object;

    if ( auto* uiField = dynamic_cast<caf::PdmUiFieldHandle*>( item ) )
    {
        if ( auto* field = uiField->fieldHandle() ) return field->ownerObject();
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject* RiuNotesPanel::selectedObject() const
{
    return dynamic_cast<caf::PdmObject*>( m_selectedEditor->pdmObject() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject* RiuNotesPanel::currentObject() const
{
    return dynamic_cast<caf::PdmObject*>( m_notesEditor->pdmObject() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject* RiuNotesPanel::notesSubject() const
{
    return currentObject() ? m_subject.p() : nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiuNotesPanel::isEditing() const
{
    return m_isEditing;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::setEditing( bool enable )
{
    auto* object = currentObject();

    if ( enable )
    {
        if ( !object || m_isEditing ) return;

        m_plainTextEdit->setPlainText( notesText( object ) );
        m_syncedText = m_plainTextEdit->toPlainText();
        m_isEditing  = true;
        updateModeUi();
        m_plainTextEdit->setFocus();
    }
    else if ( m_isEditing )
    {
        commitEdits();
        m_isEditing = false;
        refreshFromObject();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiuNotesPanel::enableNotes()
{
    auto* selected   = selectedObject();
    auto* collection = RimObjectNotesCollection::current();
    if ( !selected || !collection || collection->noteFor( selected ) ) return false;
    if ( !RimObjectNotesCollection::canHoldNotes( selected ) ) return false;

    // Leave edit mode first. The editor can be bound to the notes of a parent, which must not receive the
    // text typed after the new notes are created.
    setEditing( false );

    if ( !collection->addNoteFor( selected ) ) return false;

    refreshFromObject();
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiuNotesPanel::disableNotes()
{
    auto* selected   = selectedObject();
    auto* collection = RimObjectNotesCollection::current();
    if ( !selected || !collection || !collection->noteFor( selected ) ) return false;

    // Leave edit mode first, so that no edits are written to the removed notes
    setEditing( false );

    collection->removeNoteFor( selected );

    refreshFromObject();
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::commitEdits()
{
    m_commitTimer->stop();

    auto* object = currentObject();
    if ( !m_isEditing || !object ) return;

    const QString text = m_plainTextEdit->toPlainText();

    // Nothing typed since the editor was last synchronized with the object. Writing it back would overwrite
    // changes made from outside the panel.
    if ( text == m_syncedText ) return;

    m_syncedText = text;
    if ( text == editorText( notesText( object ) ) ) return;

    // Goes through the command system to get undo/redo, change notification and updated editors
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( notesFieldOf( object )->uiCapability(), text );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiuNotesPanel::renderedHtml() const
{
    return m_browser->toHtml();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QSize RiuNotesPanel::sizeHint() const
{
    return { 300, 150 };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiuNotesPanel::eventFilter( QObject* watched, QEvent* event )
{
    if ( watched == m_plainTextEdit && event->type() == QEvent::FocusOut )
    {
        commitEdits();
    }

    return QWidget::eventFilter( watched, event );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::onToggleEditClicked()
{
    setEditing( !m_isEditing );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::onToggleNotesClicked()
{
    auto* selected   = selectedObject();
    auto* collection = RimObjectNotesCollection::current();
    if ( !selected || !collection ) return;

    if ( auto* note = collection->noteFor( selected ) )
    {
        // Typed text is not yet in the note
        commitEdits();

        if ( !note->notes().isEmpty() )
        {
            // The dialog runs a nested event loop, where the selection and the project can change
            caf::PdmPointer<caf::PdmObject> selectedBefore = selected;
            caf::PdmPointer<RimObjectNote>  noteBefore     = note;

            const auto answer =
                QMessageBox::question( this, "Disable Notes", "The notes of the selected object will be deleted.\nDo you want to continue?" );
            if ( answer != QMessageBox::Yes ) return;

            collection = RimObjectNotesCollection::current();
            if ( !collection || !selectedBefore || selectedObject() != selectedBefore.p() ||
                 collection->noteFor( selectedBefore.p() ) != noteBefore.p() )
            {
                return;
            }
        }

        disableNotes();
    }
    else if ( enableNotes() )
    {
        setEditing( true );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::refreshFromObject()
{
    auto* selected = selectedObject();

    // The object holding the notes is kept while editing, so that typed text is not moved to another object.
    // Editing ends when the notes are gone, or when the selected object is gone and the notes with it.
    if ( m_isEditing && ( !currentObject() || !selected ) ) m_isEditing = false;

    if ( !m_isEditing )
    {
        const NotesLocation location = findNotes( selected );
        if ( location.holder != currentObject() ) m_notesEditor->setPdmObject( location.holder );
        m_subject = location.subject;
    }

    auto* object = currentObject();
    if ( !object )
    {
        m_isEditing = false;
        if ( selected )
        {
            m_headerLabel->setText( QString( "<b>%1</b>: no notes" ).arg( objectTitle( selected ).toHtmlEscaped() ) );
        }
        else
        {
            m_headerLabel->setText( "No object selected" );
        }
        m_browser->setHtml( QString() );
        m_renderedMarkdown.reset();
        m_plainTextEdit->clear();
        updateModeUi();
        return;
    }

    caf::PdmObject* subject = notesSubject();
    const QString   title   = objectTitle( subject ? subject : object );
    if ( selected && subject && selected != subject )
    {
        m_headerLabel->setText(
            QString( "<b>%1</b>: notes from <a href=\"object\">%2</a>" ).arg( objectTitle( selected ).toHtmlEscaped(), title.toHtmlEscaped() ) );
    }
    else
    {
        m_headerLabel->setText( QString( "<a href=\"object\"><b>%1</b></a>" ).arg( title.toHtmlEscaped() ) );
    }

    // While editing, text the user has typed is kept. An unmodified editor follows changes made from outside
    // (scripting, undo). The typed text is committed when editing ends.
    if ( m_isEditing )
    {
        const QString notes = notesText( object );
        if ( m_plainTextEdit->toPlainText() == m_syncedText && editorText( notes ) != m_syncedText )
        {
            m_plainTextEdit->setPlainText( notes );
            m_syncedText = m_plainTextEdit->toPlainText();
        }
    }
    else
    {
        const QString notes = notesText( object );
        if ( notes.isEmpty() )
        {
            m_browser->setHtml( "<p style=\"color:gray\"><i>No notes. Click Edit to add notes.</i></p>" );
            m_renderedMarkdown.reset();
        }
        else if ( m_renderedMarkdown != notes )
        {
            // The panel is refreshed on any update of the object. Rendering unchanged notes again would clear
            // the text selection and the scroll position.
            m_browser->setMarkdown( notes );
            m_renderedMarkdown = notes;
        }
    }

    updateModeUi();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuNotesPanel::updateModeUi()
{
    m_toggleButton->setEnabled( currentObject() != nullptr );
    m_toggleButton->setText( m_isEditing ? "View" : "Edit" );

    // Objects with a notes field of their own always have notes. Other objects get notes by adding an entry
    auto*      selected       = selectedObject();
    auto*      collection     = RimObjectNotesCollection::current();
    const bool canToggleNotes = selected && collection &&
                                ( collection->noteFor( selected ) || RimObjectNotesCollection::canHoldNotes( selected ) );
    m_notesButton->setVisible( canToggleNotes );
    if ( canToggleNotes ) m_notesButton->setText( collection->noteFor( selected ) ? "Disable Notes" : "Enable Notes" );

    m_stack->setCurrentWidget( m_isEditing ? static_cast<QWidget*>( m_plainTextEdit ) : static_cast<QWidget*>( m_browser ) );
}
