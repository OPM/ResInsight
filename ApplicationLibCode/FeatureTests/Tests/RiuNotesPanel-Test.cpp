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

#include "gtest/gtest.h"

#include "RiaFeatureTestModelBuilder.h"

#include "RiaGuiApplication.h"

#include "RiuDockWidgetTools.h"
#include "RiuMainWindow.h"
#include "RiuNotesPanel.h"

#include "RimEclipseCase.h"
#include "RimEclipseView.h"
#include "RimProject.h"

#include "Components/RimObjectNote.h"
#include "Components/RimObjectNotesCollection.h"

#include "cafCmdFeature.h"
#include "cafCmdFeatureManager.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmUiCommandSystemProxy.h"
#include "cafPdmUiFieldHandle.h"
#include "cafPdmUiModelChangeDetector.h"
#include "cafPdmUiTreeView.h"
#include "cafPdmUiTreeViewEditor.h"
#include "cafPdmUiTreeViewItemDelegate.h"
#include "cafSelectionManager.h"

#include "DockWidget.h"

#include <QEventLoop>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QTreeView>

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
        CAF_PDM_InitField( &m_notes, "Notes", QString(), "Notes" );
    }

    void setChild( NotesPanelTestObj* child ) { m_child = child; }

    void    setNotesHolder( bool enable ) { m_isNotesHolder = enable; }
    void    setNotes( const QString& notes ) { m_notes = notes; }
    QString notes() const { return m_notes(); }

protected:
    caf::PdmFieldHandle* notesField() override { return m_isNotesHolder ? &m_notes : nullptr; }

private:
    caf::PdmChildField<NotesPanelTestObj*> m_child;
    caf::PdmField<QString>                 m_notes;
    bool                                   m_isNotesHolder = true;
};
CAF_PDM_SOURCE_INIT( NotesPanelTestObj, "NotesPanelTestObj" );

QPushButton* buttonWithText( RiuNotesPanel& panel, const QString& text )
{
    for ( auto* button : panel.findChildren<QPushButton*>() )
    {
        if ( button->text() == text && !button->isHidden() ) return button;
    }
    return nullptr;
}
} // namespace

class RiuNotesPanelTest : public ::testing::Test
{
protected:
    void SetUp() override { m_model = RiaFeatureTestModelBuilder::eclipseCaseWithResults(); }
    void TearDown() override { RiaFeatureTestModelBuilder::closeProject(); }

    // The case and its view are objects in the project without a notes field of their own
    FeatureTestModel m_model;
};

TEST_F( RiuNotesPanelTest, ShowsNotesOfClosestNotesHolderAndLinksToIt )
{
    NotesPanelTestObj root;
    auto*             middle = new NotesPanelTestObj;
    auto*             leaf   = new NotesPanelTestObj;
    root.setChild( middle );
    middle->setChild( leaf );
    middle->setNotesHolder( false );
    leaf->setNotesHolder( false );

    RiuNotesPanel   panel;
    caf::PdmObject* clicked = nullptr;
    QObject::connect( &panel, &RiuNotesPanel::objectLinkClicked, [&clicked]( caf::PdmObject* object ) { clicked = object; } );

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
}

TEST_F( RiuNotesPanelTest, RendersMarkdownAndFollowsExternalChanges )
{
    RiuNotesPanel panel;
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

TEST_F( RiuNotesPanelTest, EditCommitsToObject )
{
    RiuNotesPanel     panel;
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

TEST_F( RiuNotesPanelTest, SelectionChangeCommitsEditsAndDeletedObjectClearsPanel )
{
    RiuNotesPanel     panel;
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

TEST_F( RiuNotesPanelTest, ExternalChangesAreNotOverwrittenWhileEditing )
{
    RiuNotesPanel     panel;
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

TEST_F( RiuNotesPanelTest, DeletedObjectClearsDisplayedContent )
{
    RiuNotesPanel panel;
    {
        NotesPanelTestObj temporary;
        temporary.setNotes( "Content of a temporary object" );
        panel.showNotesFor( &temporary );
        EXPECT_TRUE( panel.renderedHtml().contains( "temporary object" ) );
    }

    EXPECT_FALSE( panel.renderedHtml().contains( "temporary object" ) );
    EXPECT_EQ( nullptr, panel.currentObject() );
}

TEST_F( RiuNotesPanelTest, EnableAndDisableNotesForObjectWithoutNotesField )
{
    auto* obj = m_model.eclipseCase;
    ASSERT_TRUE( obj != nullptr );

    RiuNotesPanel panel;
    panel.showNotesFor( obj );

    // No notes yet, and the object cannot edit notes until they are enabled
    EXPECT_EQ( nullptr, panel.currentObject() );
    EXPECT_TRUE( buttonWithText( panel, "Enable Notes" ) != nullptr );
    EXPECT_TRUE( buttonWithText( panel, "Disable Notes" ) == nullptr );

    ASSERT_TRUE( panel.enableNotes() );
    EXPECT_FALSE( panel.enableNotes() );
    ASSERT_TRUE( panel.currentObject() != nullptr );
    EXPECT_EQ( obj, panel.notesSubject() );
    EXPECT_TRUE( buttonWithText( panel, "Disable Notes" ) != nullptr );

    panel.setEditing( true );
    panel.findChild<QPlainTextEdit*>()->setPlainText( "entry notes" );
    panel.setEditing( false );
    EXPECT_EQ( QString( "entry notes" ), RimObjectNotesCollection::notesFor( obj ) );
    EXPECT_TRUE( panel.renderedHtml().contains( "entry notes" ) );

    ASSERT_TRUE( panel.disableNotes() );
    EXPECT_FALSE( panel.disableNotes() );
    EXPECT_EQ( nullptr, panel.currentObject() );
    EXPECT_TRUE( RimObjectNotesCollection::current()->notes().empty() );
    EXPECT_TRUE( buttonWithText( panel, "Enable Notes" ) != nullptr );
}

TEST_F( RiuNotesPanelTest, NotesButtonHiddenForObjectWithOwnNotesField )
{
    NotesPanelTestObj obj;

    RiuNotesPanel panel;
    panel.showNotesFor( &obj );
    EXPECT_TRUE( buttonWithText( panel, "Enable Notes" ) == nullptr );
    EXPECT_TRUE( buttonWithText( panel, "Disable Notes" ) == nullptr );
    EXPECT_FALSE( panel.enableNotes() );
    EXPECT_FALSE( panel.disableNotes() );
}

// An entry refers to its object by the path from the project, so objects outside the project can not get one
TEST_F( RiuNotesPanelTest, NotesCanNotBeEnabledForObjectOutsideProject )
{
    NotesPanelTestObj obj;
    obj.setNotesHolder( false );

    RiuNotesPanel panel;
    panel.showNotesFor( &obj );
    EXPECT_TRUE( buttonWithText( panel, "Enable Notes" ) == nullptr );
    EXPECT_FALSE( panel.enableNotes() );
    EXPECT_FALSE( RimObjectNotesCollection::setNotesFor( &obj, "text" ) );
    EXPECT_TRUE( RimObjectNotesCollection::current()->notes().empty() );
}

TEST_F( RiuNotesPanelTest, ChildOfObjectWithNotesShowsParentNotesAndCanGetItsOwn )
{
    auto* parent = m_model.eclipseCase;
    auto* child  = m_model.eclipseView;
    ASSERT_TRUE( parent != nullptr && child != nullptr );

    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( parent, "parent notes" ) );

    RiuNotesPanel panel;
    panel.showNotesFor( child );
    EXPECT_EQ( RimObjectNotesCollection::entryHolderFor( parent ), panel.currentObject() );
    EXPECT_EQ( parent, panel.notesSubject() );
    EXPECT_TRUE( panel.renderedHtml().contains( "parent notes" ) );

    // Enabling notes for the selected object gives it notes of its own, taking precedence over the parent's
    ASSERT_TRUE( panel.enableNotes() );
    EXPECT_EQ( child, panel.notesSubject() );
    EXPECT_FALSE( panel.renderedHtml().contains( "parent notes" ) );

    panel.disableNotes();
    EXPECT_EQ( parent, panel.notesSubject() );
    EXPECT_TRUE( panel.renderedHtml().contains( "parent notes" ) );
}

TEST_F( RiuNotesPanelTest, EnableNotesWhileEditingInheritedNotesDoesNotWriteToParent )
{
    auto* parent = m_model.eclipseCase;
    auto* child  = m_model.eclipseView;
    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( parent, "parent notes" ) );

    RiuNotesPanel panel;
    panel.showNotesFor( child );
    panel.setEditing( true );
    ASSERT_TRUE( panel.isEditing() );

    ASSERT_TRUE( panel.enableNotes() );
    EXPECT_FALSE( panel.isEditing() );
    EXPECT_EQ( child, panel.notesSubject() );

    // The editor is no longer bound to the parent, so text typed for the new notes goes to the child
    panel.setEditing( true );
    panel.findChild<QPlainTextEdit*>()->setPlainText( "child notes" );
    panel.setEditing( false );
    EXPECT_EQ( QString( "child notes" ), RimObjectNotesCollection::notesFor( child ) );
    EXPECT_EQ( QString( "parent notes" ), RimObjectNotesCollection::notesFor( parent ) );
}

TEST_F( RiuNotesPanelTest, EnablingNotesUpdatesOtherPanelsAndMarksProjectModified )
{
    auto* obj = m_model.eclipseCase;

    RiuNotesPanel first;
    RiuNotesPanel second;
    first.showNotesFor( obj );
    second.showNotesFor( obj );
    EXPECT_TRUE( buttonWithText( second, "Enable Notes" ) != nullptr );

    caf::PdmUiModelChangeDetector::instance()->reset();
    ASSERT_TRUE( first.enableNotes() );
    EXPECT_TRUE( caf::PdmUiModelChangeDetector::instance()->isModelChanged() );

    EXPECT_TRUE( second.currentObject() != nullptr );
    EXPECT_TRUE( buttonWithText( second, "Disable Notes" ) != nullptr );

    caf::PdmUiModelChangeDetector::instance()->reset();
    ASSERT_TRUE( first.disableNotes() );
    EXPECT_TRUE( caf::PdmUiModelChangeDetector::instance()->isModelChanged() );
    EXPECT_EQ( nullptr, second.currentObject() );
    EXPECT_TRUE( buttonWithText( second, "Enable Notes" ) != nullptr );
}

// The editor normalizes line endings. Text from the object must be compared with the normalized editor text,
// otherwise the editor looks modified and external changes are ignored.
TEST_F( RiuNotesPanelTest, NotesWithWindowsLineEndingsAreNotChangedByEditing )
{
    auto* obj = m_model.eclipseCase;
    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( obj, "line one\r\nline two" ) );

    RiuNotesPanel panel;
    panel.showNotesFor( obj );

    panel.setEditing( true );
    panel.setEditing( false );
    EXPECT_EQ( QString( "line one\r\nline two" ), RimObjectNotesCollection::notesFor( obj ) );

    panel.setEditing( true );
    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( obj, "changed\r\noutside" ) );
    EXPECT_EQ( QString( "changed\noutside" ), panel.findChild<QPlainTextEdit*>()->toPlainText() );
}

TEST_F( RiuNotesPanelTest, DeletingSelectedObjectEndsEditingOfItsNotes )
{
    auto* view = m_model.eclipseView;
    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( view, "view notes" ) );

    RiuNotesPanel panel;
    panel.showNotesFor( view );
    panel.setEditing( true );
    ASSERT_TRUE( panel.isEditing() );

    delete view;

    EXPECT_FALSE( panel.isEditing() );
    EXPECT_EQ( nullptr, panel.selectedObject() );
    EXPECT_EQ( nullptr, panel.currentObject() );
}

TEST_F( RiuNotesPanelTest, ObjectWithNotesHasIconInProjectTree )
{
    caf::PdmUiTreeViewEditor::setItemTagProvider( &RimObjectNotesCollection::treeItemTagsFor );

    auto* view = m_model.eclipseView;

    caf::PdmUiTreeView treeView;
    treeView.setUiConfigurationName( "MainWindow.ProjectTree" );
    treeView.setPdmItem( RimProject::current() );
    treeView.treeView()->expandAll();

    auto* delegate = dynamic_cast<caf::PdmUiTreeViewItemDelegate*>( treeView.treeView()->itemDelegate() );
    ASSERT_TRUE( delegate != nullptr );

    auto tagCount = [&]()
    {
        QModelIndex index = treeView.findModelIndex( view );
        EXPECT_TRUE( index.isValid() );
        return delegate->tags( index ).size();
    };

    EXPECT_EQ( 0u, tagCount() );

    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( view, "view notes" ) );
    EXPECT_EQ( 1u, tagCount() );
    EXPECT_EQ( 0u, delegate->tags( treeView.findModelIndex( m_model.eclipseCase ) ).size() );

    // Editing the text of the note, as the notes panel does, updates the icon of the object
    auto* note = dynamic_cast<RimObjectNote*>( RimObjectNotesCollection::entryHolderFor( view ) );
    ASSERT_TRUE( note != nullptr );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( note->notesField()->uiCapability(), QString() );
    EXPECT_EQ( 0u, tagCount() );
}

TEST_F( RiuNotesPanelTest, EditingNotesInPanelUpdatesIconInProjectTree )
{
    caf::PdmUiTreeViewEditor::setItemTagProvider( &RimObjectNotesCollection::treeItemTagsFor );

    auto* view = m_model.eclipseView;

    caf::PdmUiTreeView treeView;
    treeView.setUiConfigurationName( "MainWindow.ProjectTree" );
    treeView.setPdmItem( RimProject::current() );
    treeView.treeView()->expandAll();

    auto* delegate = dynamic_cast<caf::PdmUiTreeViewItemDelegate*>( treeView.treeView()->itemDelegate() );
    ASSERT_TRUE( delegate != nullptr );
    auto tagCount = [&]() { return delegate->tags( treeView.findModelIndex( view ) ).size(); };

    RiuNotesPanel panel;
    panel.showNotesFor( view );
    ASSERT_TRUE( panel.enableNotes() );
    EXPECT_EQ( 0u, tagCount() );

    auto* editor = panel.findChild<QPlainTextEdit*>();
    // Typed text is committed when the user stops typing, without leaving edit mode
    panel.setEditing( true );
    editor->setPlainText( "typed notes" );
    EXPECT_EQ( 0u, tagCount() );
    {
        QEventLoop loop;
        QTimer::singleShot( 1000, &loop, &QEventLoop::quit );
        loop.exec();
    }
    EXPECT_TRUE( panel.isEditing() );
    EXPECT_EQ( QString( "typed notes" ), RimObjectNotesCollection::notesFor( view ) );
    EXPECT_EQ( 1u, tagCount() );
    panel.setEditing( false );
    EXPECT_EQ( 1u, tagCount() );

    panel.setEditing( true );
    editor->setPlainText( "" );
    panel.setEditing( false );
    EXPECT_EQ( 0u, tagCount() );

    panel.setEditing( true );
    editor->setPlainText( "again" );
    panel.commitEdits();
    EXPECT_EQ( 1u, tagCount() );
    ASSERT_TRUE( panel.disableNotes() );
    EXPECT_EQ( 0u, tagCount() );
}

TEST_F( RiuNotesPanelTest, ShowNotesCommandOpensNotesDockForObjectWithNotes )
{
    auto* feature = caf::CmdFeatureManager::instance()->getCommandFeature( "RicShowNotesFeature" );
    ASSERT_TRUE( feature != nullptr );

    auto* view = m_model.eclipseView;
    caf::SelectionManager::instance()->setSelectedItem( view );
    EXPECT_FALSE( feature->canFeatureBeExecuted() );

    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( view, "  " ) );
    EXPECT_FALSE( feature->canFeatureBeExecuted() );

    ASSERT_TRUE( RimObjectNotesCollection::setNotesFor( view, "view notes" ) );
    EXPECT_TRUE( feature->canFeatureBeExecuted() );

    auto* mainWindow = RiaGuiApplication::instance()->mainWindow();
    ASSERT_TRUE( mainWindow != nullptr );
    mainWindow->show();

    auto* dockWidget = RiuDockWidgetTools::findDockWidget( mainWindow->dockManager(), RiuDockWidgetTools::mainWindowNotesName() );
    ASSERT_TRUE( dockWidget != nullptr );
    dockWidget->toggleView( false );

    auto* panel = dynamic_cast<RiuNotesPanel*>( dockWidget->widget() );
    ASSERT_TRUE( panel != nullptr );
    panel->showNotesFor( nullptr );

    feature->actionTriggered( false );

    EXPECT_FALSE( dockWidget->isClosed() );
    EXPECT_EQ( view, panel->selectedObject() );

    caf::SelectionManager::instance()->clearAll();
    mainWindow->hide();
}
