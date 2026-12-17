#include "gtest/gtest.h"

#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmUiFieldHandle.h"
#include "cafPdmUiNotesPanel.h"

#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>

using namespace caf;

namespace
{
class NotesPanelTestObj : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    NotesPanelTestObj()
    {
        CAF_PDM_InitObject( "NotesPanelTestObj" );
        CAF_PDM_InitFieldNoDefault( &m_child, "Child", "" );
        setNotesHolder( true );
    }

    void setChild( NotesPanelTestObj* child ) { m_child = child; }

private:
    caf::PdmChildField<NotesPanelTestObj*> m_child;
};
CAF_PDM_SOURCE_INIT( NotesPanelTestObj, "NotesPanelTestObj" );
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( PdmUiNotesPanelTest, ShowsNotesOfClosestNotesHolderAndLinksToIt )
{
    NotesPanelTestObj root;
    auto*             middle = new NotesPanelTestObj;
    auto*             leaf   = new NotesPanelTestObj;
    root.setChild( middle );
    middle->setChild( leaf );
    middle->setNotesHolder( false );
    leaf->setNotesHolder( false );

    PdmUiNotesPanel panel;
    PdmObject*      clicked = nullptr;
    QObject::connect( &panel, &PdmUiNotesPanel::objectLinkClicked, [&clicked]( PdmObject* object ) { clicked = object; } );

    root.setNotes( "root notes" );
    panel.showNotesFor( leaf );
    EXPECT_EQ( leaf, panel.selectedObject() );
    EXPECT_EQ( &root, panel.currentObject() );
    EXPECT_TRUE( panel.renderedHtml().contains( "root notes" ) );

    // The closest notes holder wins
    middle->setNotesHolder( true );
    middle->setNotes( "middle notes" );
    panel.showNotesFor( leaf );
    EXPECT_EQ( middle, panel.currentObject() );
    EXPECT_TRUE( panel.renderedHtml().contains( "middle notes" ) );

    // The object itself wins when it is a notes holder
    leaf->setNotesHolder( true );
    leaf->setNotes( "leaf notes" );
    panel.showNotesFor( leaf );
    EXPECT_EQ( leaf, panel.currentObject() );
    EXPECT_TRUE( panel.renderedHtml().contains( "leaf notes" ) );

    auto* header = panel.findChild<QLabel*>();
    ASSERT_TRUE( header != nullptr );
    QMetaObject::invokeMethod( header, "linkActivated", Q_ARG( QString, "object" ) );
    EXPECT_EQ( leaf, clicked );

    // Without a notes holder, the notes are attached to the selected object itself
    NotesPanelTestObj lone;
    lone.setNotesHolder( false );
    panel.showNotesFor( &lone );
    EXPECT_EQ( &lone, panel.currentObject() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( PdmUiNotesPanelTest, RendersMarkdownAndFollowsExternalChanges )
{
    PdmUiNotesPanel panel;
    EXPECT_EQ( nullptr, panel.currentObject() );

    NotesPanelTestObj obj;
    obj.setNotes( "# Heading\n\nSome **bold** text" );
    panel.showNotesFor( &obj );

    EXPECT_EQ( &obj, panel.currentObject() );
    EXPECT_TRUE( panel.renderedHtml().contains( "Heading" ) );
    EXPECT_TRUE( panel.renderedHtml().contains( "font-weight" ) );
    EXPECT_FALSE( panel.renderedHtml().contains( "**bold**" ) );

    // Changes from outside the panel (scripting, undo) are shown after the object notifies its editors
    obj.setNotes( "Changed text" );
    obj.uiCapability()->updateConnectedEditors();
    EXPECT_TRUE( panel.renderedHtml().contains( "Changed text" ) );
    EXPECT_FALSE( panel.renderedHtml().contains( "Heading" ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( PdmUiNotesPanelTest, EditCommitsToObject )
{
    PdmUiNotesPanel   panel;
    NotesPanelTestObj obj;
    panel.showNotesFor( &obj );

    panel.setEditing( true );
    EXPECT_TRUE( panel.isEditing() );

    auto* edit = panel.findChild<QPlainTextEdit*>();
    ASSERT_TRUE( edit != nullptr );
    edit->setPlainText( "- one\n- two" );

    EXPECT_TRUE( obj.notes().isEmpty() );
    panel.setEditing( false );
    EXPECT_FALSE( panel.isEditing() );
    EXPECT_EQ( QString( "- one\n- two" ), obj.notes() );
    EXPECT_TRUE( panel.renderedHtml().contains( "two" ) );

    // Clearing the text removes the notes from the object
    panel.setEditing( true );
    edit->setPlainText( "" );
    panel.setEditing( false );
    EXPECT_TRUE( obj.notes().isEmpty() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( PdmUiNotesPanelTest, SelectionChangeCommitsEditsAndDeletedObjectClearsPanel )
{
    PdmUiNotesPanel   panel;
    NotesPanelTestObj first;
    NotesPanelTestObj second;
    second.setNotes( "second" );

    panel.showNotesFor( &first );
    panel.setEditing( true );
    panel.findChild<QPlainTextEdit*>()->setPlainText( "typed but not toggled" );

    panel.showNotesFor( &second );
    EXPECT_EQ( QString( "typed but not toggled" ), first.notes() );
    EXPECT_FALSE( panel.isEditing() );
    EXPECT_TRUE( panel.renderedHtml().contains( "second" ) );

    panel.showNotesFor( nullptr );
    EXPECT_EQ( nullptr, panel.currentObject() );

    {
        NotesPanelTestObj temporary;
        panel.showNotesFor( &temporary );
        EXPECT_EQ( &temporary, panel.currentObject() );
    }
    EXPECT_EQ( nullptr, panel.currentObject() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( PdmUiNotesPanelTest, ExternalChangesAreNotOverwrittenWhileEditing )
{
    PdmUiNotesPanel   panel;
    NotesPanelTestObj obj;
    obj.setNotes( "A" );
    panel.showNotesFor( &obj );

    // Enter edit mode without typing, change the notes from outside, then leave edit mode
    panel.setEditing( true );
    obj.setNotes( "B" );
    obj.uiCapability()->updateConnectedEditors();
    EXPECT_EQ( QString( "B" ), panel.findChild<QPlainTextEdit*>()->toPlainText() );
    panel.setEditing( false );
    EXPECT_EQ( QString( "B" ), obj.notes() );

    // Text committed by the panel is followed by later external changes as well
    panel.setEditing( true );
    panel.findChild<QPlainTextEdit*>()->setPlainText( "typed" );
    panel.commitEdits();
    EXPECT_EQ( QString( "typed" ), obj.notes() );
    obj.setNotes( "C" );
    obj.uiCapability()->updateConnectedEditors();
    panel.setEditing( false );
    EXPECT_EQ( QString( "C" ), obj.notes() );

    // Text the user has typed is kept when the object changes underneath
    panel.setEditing( true );
    panel.findChild<QPlainTextEdit*>()->setPlainText( "mine" );
    obj.setNotes( "D" );
    obj.uiCapability()->updateConnectedEditors();
    panel.setEditing( false );
    EXPECT_EQ( QString( "mine" ), obj.notes() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( PdmUiNotesPanelTest, DeletedObjectClearsDisplayedContent )
{
    PdmUiNotesPanel panel;
    {
        NotesPanelTestObj temporary;
        temporary.setNotes( "Content of a temporary object" );
        panel.showNotesFor( &temporary );
        EXPECT_TRUE( panel.renderedHtml().contains( "temporary object" ) );
    }

    EXPECT_FALSE( panel.renderedHtml().contains( "temporary object" ) );
    EXPECT_FALSE( panel.findChild<QPushButton*>()->isEnabled() );
}
