#include "cafPdmObject.h"

#include "cafPdmUiFieldHandle.h"

using namespace caf;

CAF_PDM_ABSTRACT_SOURCE_INIT( PdmObject, "PdmObjectBase" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject::PdmObject()
    : PdmObjectHandle()
    , PdmXmlObjectHandle( this, false )
    , PdmUiObjectHandle( this, false )
{
    CAF_PDM_InitObject( "Base PDM Object", "", "", "The Abstract Base Class for the Project Data Model" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString caf::PdmObject::notes() const
{
    return m_notes ? m_notes->v() : QString();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void caf::PdmObject::setNotes( const QString& notes )
{
    if ( !m_notes && notes.isEmpty() ) return;

    notesField();
    *m_notes = notes;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* caf::PdmObject::notesField()
{
    if ( !m_notes )
    {
        m_notes = std::make_unique<PdmField<QString>>();

        CAF_PDM_InitFieldNoDefault( m_notes.get(), "Notes", "Notes" );
        m_notes->uiCapability()->setUiHidden( true );
        m_notes->xmlCapability()->setSkipWriteIfEmpty( true );
    }

    return m_notes.get();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool caf::PdmObject::isNotesHolder() const
{
    return m_isNotesHolder;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void caf::PdmObject::setNotesHolder( bool enable )
{
    m_isNotesHolder = enable;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject* caf::PdmObject::notesHolder() const
{
    for ( PdmObjectHandle* candidate = const_cast<PdmObject*>( this ); candidate; )
    {
        auto* pdmObject = dynamic_cast<PdmObject*>( candidate );
        if ( pdmObject && pdmObject->isNotesHolder() ) return pdmObject;

        auto* parentField = candidate->parentField();
        candidate         = parentField ? parentField->ownerObject() : nullptr;
    }

    return const_cast<PdmObject*>( this );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* caf::PdmObject::createFieldOnDemand( const QString& keyword )
{
    if ( keyword == "Notes" ) return notesField();

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObjectHandle* PdmObject::doCopyObject() const
{
    if ( !xmlCapability() ) return nullptr;

    return xmlCapability()->copyByXmlSerialization( caf::PdmDefaultObjectFactory::instance() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmObject::addFieldUiNoDefault( PdmFieldHandle* field, const QString& keyword, PdmUiItemInfo* fieldDescription )
{
    addField( field, keyword );

    PdmUiFieldHandle* uiFieldHandle = field->uiCapability();
    if ( uiFieldHandle )
    {
        uiFieldHandle->setUiItemInfo( fieldDescription );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmObject::firstAncestorOrThisFromClassKeyword( const QString& classKeyword, PdmObject*& ancestor ) const
{
    ancestor = nullptr;

    // Check if this matches the type
    if ( this->inheritsClassWithKeyword( classKeyword ) )
    {
        ancestor = const_cast<PdmObject*>( this );
        return;
    }

    // Search parents for first type match

    PdmObject*      parent      = nullptr;
    PdmFieldHandle* parentField = this->parentField();
    if ( parentField ) parent = dynamic_cast<PdmObject*>( parentField->ownerObject() );

    while ( parent != nullptr )
    {
        if ( parent->inheritsClassWithKeyword( classKeyword ) )
        {
            ancestor = parent;
            return;
        }
        // Get next level parent

        PdmFieldHandle* nextParentField = parent->parentField();
        if ( nextParentField )
        {
            parent = dynamic_cast<PdmObject*>( nextParentField->ownerObject() );
        }
        else
        {
            parent = nullptr;
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmObject::descendantsIncludingThisFromClassKeyword( const QString&           classKeyword,
                                                          std::vector<PdmObject*>& descendants ) const
{
    if ( this->inheritsClassWithKeyword( classKeyword ) )
    {
        descendants.push_back( const_cast<PdmObject*>( this ) );
    }

    std::vector<PdmFieldHandle*> fields = this->fields();
    for ( auto f : fields )
    {
        std::vector<PdmObjectHandle*> fieldChildren = f->children();
        for ( auto child : fieldChildren )
        {
            PdmObject* pdmObjectChild = dynamic_cast<PdmObject*>( child );
            if ( pdmObjectChild )
            {
                pdmObjectChild->descendantsIncludingThisFromClassKeyword( classKeyword, descendants );
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmObject::childrenFromClassKeyword( const QString& classKeyword, std::vector<PdmObject*>& children ) const
{
    std::vector<PdmFieldHandle*> fields = this->fields();
    for ( auto f : fields )
    {
        std::vector<PdmObjectHandle*> childObjects = f->children();
        for ( auto childObject : childObjects )
        {
            PdmObject* pdmObjectChild = dynamic_cast<PdmObject*>( childObject );
            if ( pdmObjectChild && pdmObjectChild->matchesClassKeyword( classKeyword ) )
            {
                children.push_back( pdmObjectChild );
            }
        }
    }
}
