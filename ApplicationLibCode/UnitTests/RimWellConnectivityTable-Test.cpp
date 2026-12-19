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

#include "RimWellConnectivityTable.h"
#include "gtest/gtest.h"

#include "cafPdmUiObjectHandle.h"

#include <QVariant>

//--------------------------------------------------------------------------------------------------
/// The buttons synchronizing the tracer selections are available when no case is selected
//--------------------------------------------------------------------------------------------------
TEST( RimWellConnectivityTable, SyncTracerSelectionWithoutCase )
{
    RimWellConnectivityTable table;

    caf::PdmUiObjectHandle* uiObject = &table;

    for ( const QString keyword : { "SyncSelectedProdInj", "SyncSelectedInjProd" } )
    {
        auto field = table.findField( keyword );
        ASSERT_NE( nullptr, field );

        uiObject->fieldChangedByUi( field, QVariant(), QVariant() );
    }
}
