/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RimWorkflowDictBinding.h"
#include "RimWorkflowTaskInput.h"

#include "cafPdmUiPropertyView.h"

#include <QApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QPushButton>
#include <QTableView>

namespace
{
QPushButton* findButton( QWidget* parent, const QString& text )
{
    for ( auto* button : parent->findChildren<QPushButton*>() )
    {
        if ( button->isVisible() && button->text() == text ) return button;
    }
    return nullptr;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// The table of a dict field is shown in the property editor of the task, so adding and removing rows
/// must rebuild the table. Stale Remove buttons pointed to deleted rows and crashed when pressed.
//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowDictBinding, AddAndRemoveRowsUpdatesTable )
{
    const QJsonObject fieldSchema{ { "name", "files" },
                                   { "type", "object" },
                                   { "dict_value_type", "path" },
                                   { "default", QJsonObject{ { "grid", "/data/grid.roff" } } } };

    RimWorkflowTaskInput input;
    input.buildFromSchema( QJsonArray{ fieldSchema } );
    auto* binding = dynamic_cast<RimWorkflowDictBinding*>( input.items()[0] );
    ASSERT_TRUE( binding );

    caf::PdmUiPropertyView view;
    view.showProperties( &input );
    view.show();
    QApplication::processEvents();

    auto* table = view.findChild<QTableView*>();
    ASSERT_TRUE( table );
    EXPECT_EQ( 1, table->model()->rowCount() );

    auto* addButton = findButton( &view, "Add Entry to files" );
    ASSERT_TRUE( addButton );
    addButton->click();
    QApplication::processEvents();
    EXPECT_EQ( 2u, binding->entries().size() );
    EXPECT_EQ( 2, table->model()->rowCount() );

    for ( size_t remaining : { 1u, 0u } )
    {
        auto* removeButton = findButton( table, "Remove" );
        ASSERT_TRUE( removeButton );
        emit removeButton->pressed();
        QApplication::processEvents();
        EXPECT_EQ( remaining, binding->entries().size() );
        EXPECT_EQ( static_cast<int>( remaining ), table->model()->rowCount() );
    }
}
