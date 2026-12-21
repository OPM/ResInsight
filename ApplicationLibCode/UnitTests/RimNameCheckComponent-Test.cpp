#include "gtest/gtest.h"

#include "Components/RimCheckComponent.h"
#include "Components/RimNameComponent.h"
#include "Components/RimNotesComponent.h"
#include "Components/RimObjectNote.h"
#include "Components/RimObjectNotesCollection.h"
#include "RimSummaryMultiPlot.h"
#include "RimSummaryPlot.h"

#include "cafCmdExecCommandManager.h"
#include "cafPdmDefaultObjectFactory.h"
#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObject.h"

#include <QUndoCommand>
#include <QUndoStack>

#include <memory>

namespace
{
class NameCheckComponentTestObject : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    NameCheckComponentTestObject()
        : m_name( this )
        , m_check( this )
        , m_notes( this )
    {
        CAF_PDM_InitObject( "Name Check Component Test Object" );
    }

    RimNameComponent  m_name;
    RimCheckComponent m_check;
    RimNotesComponent m_notes;

protected:
    caf::PdmFieldHandle* notesField() override { return m_notes.field(); }
};

CAF_PDM_SOURCE_INIT( NameCheckComponentTestObject, "NameCheckComponentTestObject" );

class ObjectWithoutNotes : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    ObjectWithoutNotes() { CAF_PDM_InitObject( "Object Without Notes" ); }
};

CAF_PDM_SOURCE_INIT( ObjectWithoutNotes, "ObjectWithoutNotes" );
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, FieldsAreRegisteredOnOwner )
{
    NameCheckComponentTestObject obj;

    auto fields = obj.fields();
    ASSERT_EQ( 3u, fields.size() );
    EXPECT_EQ( obj.m_name.field(), fields[0] );
    EXPECT_EQ( obj.m_check.field(), fields[1] );
    EXPECT_EQ( obj.m_notes.field(), fields[2] );

    EXPECT_EQ( QString( "Name" ), obj.m_name.field()->keyword() );
    EXPECT_EQ( QString( "IsChecked" ), obj.m_check.field()->keyword() );
    EXPECT_EQ( QString( "Notes" ), obj.m_notes.field()->keyword() );
    EXPECT_EQ( &obj, obj.m_name.field()->ownerObject() );

    EXPECT_TRUE( obj.m_name.name().isEmpty() );
    EXPECT_TRUE( obj.m_check.isChecked() );
    EXPECT_TRUE( obj.m_notes.notes().isEmpty() );
    EXPECT_EQ( obj.m_notes.field(), obj.uiCapability()->notesField() );
    EXPECT_TRUE( obj.m_check.field()->uiCapability()->isUiHidden() );

    EXPECT_TRUE( obj.m_name.field()->capability<caf::PdmAbstractFieldScriptingCapability>() != nullptr );
    EXPECT_TRUE( obj.m_check.field()->capability<caf::PdmAbstractFieldScriptingCapability>() != nullptr );
    EXPECT_TRUE( obj.m_notes.field()->capability<caf::PdmAbstractFieldScriptingCapability>() != nullptr );
}

//--------------------------------------------------------------------------------------------------
/// The Python generator and the gRPC field access use the script field name and the owner class keyword
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, NotesFieldIsScriptable )
{
    NameCheckComponentTestObject obj;

    auto scriptability = obj.m_notes.field()->capability<caf::PdmAbstractFieldScriptingCapability>();
    ASSERT_TRUE( scriptability != nullptr );

    EXPECT_EQ( QString( "Notes" ), scriptability->scriptFieldName() );
    EXPECT_TRUE( scriptability->isIOWriteable() );
    EXPECT_EQ( QString( "NameCheckComponentTestObject" ), obj.m_notes.field()->ownerClass() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, SummaryPlotNotes )
{
    RimSummaryPlot plot;

    auto notesField = dynamic_cast<caf::PdmField<QString>*>( plot.uiCapability()->notesField() );
    ASSERT_TRUE( notesField != nullptr );
    EXPECT_EQ( QString( "Notes" ), notesField->keyword() );
    EXPECT_EQ( RimSummaryPlot::classKeywordStatic(), notesField->ownerClass() );
    EXPECT_TRUE( notesField->uiCapability()->isUiHidden() );

    auto scriptability = notesField->capability<caf::PdmAbstractFieldScriptingCapability>();
    ASSERT_TRUE( scriptability != nullptr );
    EXPECT_EQ( QString( "Notes" ), scriptability->scriptFieldName() );

    *notesField = "Plot notes";

    std::unique_ptr<RimSummaryPlot> copy( plot.copyObject<RimSummaryPlot>() );
    ASSERT_TRUE( copy );

    auto copiedNotesField = dynamic_cast<caf::PdmField<QString>*>( copy->uiCapability()->notesField() );
    ASSERT_TRUE( copiedNotesField != nullptr );
    EXPECT_EQ( QString( "Plot notes" ), copiedNotesField->value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, SummaryMultiPlotNotes )
{
    RimSummaryMultiPlot plot;

    auto notesField = dynamic_cast<caf::PdmField<QString>*>( plot.uiCapability()->notesField() );
    ASSERT_TRUE( notesField != nullptr );
    EXPECT_EQ( QString( "Notes" ), notesField->keyword() );
    EXPECT_EQ( RimSummaryMultiPlot::classKeywordStatic(), notesField->ownerClass() );
    EXPECT_TRUE( notesField->uiCapability()->isUiHidden() );
    EXPECT_TRUE( notesField->capability<caf::PdmAbstractFieldScriptingCapability>() != nullptr );

    *notesField = "Multi plot notes";

    std::unique_ptr<RimSummaryMultiPlot> copy( plot.copyObject<RimSummaryMultiPlot>() );
    ASSERT_TRUE( copy );

    auto copiedNotesField = dynamic_cast<caf::PdmField<QString>*>( copy->uiCapability()->notesField() );
    ASSERT_TRUE( copiedNotesField != nullptr );
    EXPECT_EQ( QString( "Multi plot notes" ), copiedNotesField->value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, XmlRoundTrip )
{
    NameCheckComponentTestObject obj;
    obj.m_name.setName( "My Name" );
    obj.m_check.setCheckState( false );
    obj.m_notes.setNotes( "My Notes" );

    const QString xml = obj.writeObjectToXmlString();
    EXPECT_TRUE( xml.contains( "<Name>My Name</Name>" ) );
    EXPECT_TRUE( xml.contains( "<IsChecked>" ) );
    EXPECT_TRUE( xml.contains( "<Notes>My Notes</Notes>" ) );

    std::unique_ptr<caf::PdmObjectHandle> objFromXml(
        caf::PdmXmlObjectHandle::readUnknownObjectFromXmlString( xml, caf::PdmDefaultObjectFactory::instance(), false ) );
    auto copy = dynamic_cast<NameCheckComponentTestObject*>( objFromXml.get() );
    ASSERT_TRUE( copy );

    EXPECT_EQ( QString( "My Name" ), copy->m_name.name() );
    EXPECT_FALSE( copy->m_check.isChecked() );
    EXPECT_EQ( QString( "My Notes" ), copy->m_notes.notes() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, ObjectNotesCollectionAddAndRemove )
{
    RimObjectNotesCollection collection;
    ObjectWithoutNotes       object;

    EXPECT_TRUE( collection.noteFor( &object ) == nullptr );

    auto* note = collection.addNoteFor( &object );
    ASSERT_TRUE( note != nullptr );
    EXPECT_EQ( &object, note->targetObject() );
    EXPECT_EQ( note, collection.noteFor( &object ) );
    EXPECT_EQ( note, collection.addNoteFor( &object ) );
    EXPECT_EQ( 1u, collection.notes().size() );

    // The notes panel finds the notes through the note
    EXPECT_TRUE( note->uiCapability()->notesField() != nullptr );
    note->setNotes( "Object notes" );
    EXPECT_EQ( QString( "Object notes" ), collection.noteFor( &object )->notes() );

    collection.removeNoteFor( &object );
    EXPECT_TRUE( collection.noteFor( &object ) == nullptr );
    EXPECT_TRUE( collection.notes().empty() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, ObjectNotesCollectionRejectsObjectsWithOwnNotes )
{
    RimObjectNotesCollection collection;
    RimSummaryPlot           plot;

    EXPECT_TRUE( collection.addNoteFor( &plot ) == nullptr );
    EXPECT_TRUE( collection.addNoteFor( &collection ) == nullptr );
    EXPECT_TRUE( collection.notes().empty() );

    // Notes of objects with a notes field are read and written in the field
    EXPECT_TRUE( RimObjectNotesCollection::setNotesFor( &plot, "Plot notes" ) );
    EXPECT_EQ( QString( "Plot notes" ), RimObjectNotesCollection::notesFor( &plot ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, ObjectNotesCollectionRemovesOrphanedNotes )
{
    RimObjectNotesCollection collection;
    auto*                    keptObject    = new ObjectWithoutNotes;
    auto*                    deletedObject = new ObjectWithoutNotes;

    collection.addNoteFor( keptObject );
    collection.addNoteFor( deletedObject );
    ASSERT_EQ( 2u, collection.notes().size() );

    delete deletedObject;
    collection.removeOrphanedNotes();

    ASSERT_EQ( 1u, collection.notes().size() );
    EXPECT_EQ( keptObject, collection.notes().front()->targetObject() );

    delete keptObject;
}

//--------------------------------------------------------------------------------------------------
/// Undo commands refer to the entries by index, and would write to another entry after a removal
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, ObjectNotesCollectionClearsUndoStackWhenEntryIsRemoved )
{
    RimObjectNotesCollection collection;
    ObjectWithoutNotes       firstObject;
    ObjectWithoutNotes       secondObject;

    collection.addNoteFor( &firstObject );
    collection.addNoteFor( &secondObject );

    auto* undoStack = caf::CmdExecCommandManager::instance()->undoStack();
    ASSERT_TRUE( undoStack != nullptr );
    undoStack->push( new QUndoCommand( "Edit notes" ) );
    ASSERT_EQ( 1, undoStack->count() );

    collection.removeNoteFor( &firstObject );

    EXPECT_EQ( 0, undoStack->count() );
    EXPECT_TRUE( collection.noteFor( &secondObject ) != nullptr );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimNameCheckComponentTest, TreeItemTagForObjectsWithNotes )
{
    RimSummaryPlot plot;
    EXPECT_TRUE( RimObjectNotesCollection::treeItemTagsFor( &plot ).empty() );

    EXPECT_TRUE( RimObjectNotesCollection::setNotesFor( &plot, "  \n" ) );
    EXPECT_TRUE( RimObjectNotesCollection::treeItemTagsFor( &plot ).empty() );

    EXPECT_TRUE( RimObjectNotesCollection::setNotesFor( &plot, "Plot notes" ) );
    auto tags = RimObjectNotesCollection::treeItemTagsFor( &plot );
    ASSERT_EQ( 1u, tags.size() );
    EXPECT_TRUE( tags.front().toolTip.contains( "Plot notes" ) );
    EXPECT_FALSE( tags.front().toolTip.contains( "..." ) );

    EXPECT_TRUE( RimObjectNotesCollection::setNotesFor( &plot, "<b>" + QString( 400, 'a' ) ) );
    tags = RimObjectNotesCollection::treeItemTagsFor( &plot );
    ASSERT_EQ( 1u, tags.size() );
    EXPECT_TRUE( tags.front().toolTip.contains( "&lt;b&gt;" + QString( 297, 'a' ) + "..." ) );
    EXPECT_FALSE( tags.front().toolTip.contains( QString( 298, 'a' ) ) );

    // The limit falls between the two halves of the emoji, which must not be split
    const QString emoji = QString::fromUtf8( "\xF0\x9F\x98\x80" );
    EXPECT_TRUE( RimObjectNotesCollection::setNotesFor( &plot, QString( 299, 'a' ) + emoji ) );
    tags = RimObjectNotesCollection::treeItemTagsFor( &plot );
    ASSERT_EQ( 1u, tags.size() );
    EXPECT_TRUE( tags.front().toolTip.contains( QString( 299, 'a' ) + "..." ) );

    EXPECT_TRUE( RimObjectNotesCollection::treeItemTagsFor( nullptr ).empty() );
}
