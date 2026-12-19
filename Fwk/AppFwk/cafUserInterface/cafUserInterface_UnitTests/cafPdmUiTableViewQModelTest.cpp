
#include "gtest/gtest.h"

#include "cafPdmChildArrayField.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmUiTableViewQModel.h"

#include <QModelIndex>

using namespace caf;

class TableRowObject : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    TableRowObject()
    {
        CAF_PDM_InitObject( "TableRowObject" );
        CAF_PDM_InitField( &m_value, "Value", 1.0, "Value" );
    }

    caf::PdmField<double> m_value;
};
CAF_PDM_SOURCE_INIT( TableRowObject, "TableRowObject" );

class TableContainerObject : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    TableContainerObject()
    {
        CAF_PDM_InitObject( "TableContainerObject" );
        CAF_PDM_InitFieldNoDefault( &m_rows, "Rows", "Rows" );
    }

    caf::PdmChildArrayField<TableRowObject*> m_rows;
};
CAF_PDM_SOURCE_INIT( TableContainerObject, "TableContainerObject" );

//--------------------------------------------------------------------------------------------------
/// An invalid model index has row and column set to -1, and must not be used to index the child array
//--------------------------------------------------------------------------------------------------
TEST( PdmUiTableViewQModelTest, InvalidModelIndex )
{
    TableContainerObject container;
    container.m_rows.push_back( new TableRowObject );

    PdmUiTableViewQModel model( nullptr );
    model.setArrayFieldAndBuildEditors( &container.m_rows, "" );

    EXPECT_EQ( 1, model.rowCount() );

    QModelIndex invalidIndex;
    EXPECT_FALSE( invalidIndex.isValid() );

    EXPECT_EQ( nullptr, model.getField( invalidIndex ) );
    EXPECT_EQ( nullptr, model.pdmObjectForRow( invalidIndex.row() ) );
}

//--------------------------------------------------------------------------------------------------
/// A view can hold on to a model index for a row whose object is deleted before the model is reset,
/// and asks for the data of that index when committing an open editor
//--------------------------------------------------------------------------------------------------
TEST( PdmUiTableViewQModelTest, DataForDeletedRow )
{
    TableContainerObject container;
    container.m_rows.push_back( new TableRowObject );

    PdmUiTableViewQModel model( nullptr );
    model.setArrayFieldAndBuildEditors( &container.m_rows, "" );

    QModelIndex index = model.index( 0, 0 );
    ASSERT_TRUE( index.isValid() );
    EXPECT_TRUE( model.data( index, Qt::EditRole ).isValid() );

    container.m_rows.deleteChildren();

    for ( int role : { Qt::DisplayRole, Qt::EditRole, Qt::ForegroundRole, Qt::CheckStateRole, Qt::ToolTipRole } )
    {
        EXPECT_FALSE( model.data( index, role ).isValid() );
    }
}
