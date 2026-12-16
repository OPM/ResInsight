#include "gtest/gtest.h"

#include "RimProject.h"
#include "RimSummaryCalculation.h"

#include "cafPdmDefaultObjectFactory.h"
#include "cafPdmXmlObjectHandle.h"

//--------------------------------------------------------------------------------------------------
// RimProject writes its fields through fieldsForExport(), so verify that notes are skipped there as well
//--------------------------------------------------------------------------------------------------
TEST( RimNotesTest, ProjectNotesAreOnlyWrittenWhenNotEmpty )
{
    RimProject project;
    EXPECT_FALSE( project.xmlCapability()->writeObjectToXmlString().contains( "<Notes>" ) );

    const QString text = QString::fromUtf16( u"# Heading\n\n**bold** <b>&amp;</b>\n\n\u00E6\u00F8\u00E5 \u65E5\u672C\u8A9E" );
    project.setNotes( text );

    const QString xml = project.xmlCapability()->writeObjectToXmlString();
    EXPECT_TRUE( xml.contains( "<Notes>" ) );

    RimProject readBack;
    readBack.xmlCapability()->readObjectFromXmlString( xml, caf::PdmDefaultObjectFactory::instance() );
    EXPECT_EQ( text, readBack.notes() );

    project.setNotes( QString() );
    EXPECT_FALSE( project.xmlCapability()->writeObjectToXmlString().contains( "<Notes>" ) );
}

//--------------------------------------------------------------------------------------------------
// Regular objects without notes must produce the same XML as before the notes field was introduced
//--------------------------------------------------------------------------------------------------
TEST( RimNotesTest, ObjectNotesAreOnlyWrittenWhenNotEmpty )
{
    RimSummaryCalculation calculation;
    EXPECT_FALSE( calculation.xmlCapability()->writeObjectToXmlString().contains( "<Notes>" ) );

    calculation.setNotes( "Some notes" );
    EXPECT_TRUE( calculation.xmlCapability()->writeObjectToXmlString().contains( "<Notes>Some notes</Notes>" ) );
}
