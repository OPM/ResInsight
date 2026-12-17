#include "NotesTestObject.h"

#include "cafPdmUiOrdering.h"

CAF_PDM_SOURCE_INIT( NotesTestObject, "NotesTestObject" );
CAF_PDM_SOURCE_INIT( NotesTestObjectCustomOrdering, "NotesTestObjectCustomOrdering" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
NotesTestObject::NotesTestObject()
{
    CAF_PDM_InitObject( "Notes Test Object" );
    setNotesHolder( true );

    CAF_PDM_InitField( &m_name, "Name", QString( "Object with notes" ), "Name" );
    CAF_PDM_InitField( &m_value, "Value", 1, "Value" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
NotesTestObjectCustomOrdering::NotesTestObjectCustomOrdering()
{
    CAF_PDM_InitObject( "Notes Test Object (custom ordering)" );
    setNotesHolder( true );

    CAF_PDM_InitField( &m_name, "Name", QString( "Object with notes and custom ordering" ), "Name" );
    CAF_PDM_InitField( &m_value, "Value", 2, "Value" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void NotesTestObjectCustomOrdering::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    auto group = uiOrdering.addNewGroup( "Group" );
    group->add( &m_name );
    group->add( &m_value );

    uiOrdering.skipRemainingFields( false );
}
