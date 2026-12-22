/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025- Equinor ASA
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

#include "RifRmsWellPathReader.h"

#include "Completions/RimSegmentCollection.h"
#include "RiaTestDataDirectory.h"
#include "RifWellPathImporter.h"
#include "RimFileWellPath.h"
#include "RimWellPathCollection.h"

static const QString TEST_DATA_DIRECTORY = QString( "%1/RifRmsWellPathReader/" ).arg( TEST_DATA_DIR );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RifRmsWellPathReader, ReadFromFile )
{
    QString filePath = TEST_DATA_DIRECTORY + "55_33-1.rmswell";
    auto    wellData = RifRmsWellPathReader::readWellData( filePath );
    EXPECT_EQ( wellData.m_name, QString( "55_33-1" ) );

    auto wellPath = wellData.m_wellPathGeometry;
    ASSERT_TRUE( wellPath.notNull() );

    ASSERT_TRUE( wellPath->hasDatumElevation() );
    EXPECT_DOUBLE_EQ( 25.0, wellPath->datumElevation() );
    EXPECT_EQ( 4647u, wellPath->wellPathPoints().size() );
    EXPECT_EQ( 4647u, wellPath->measuredDepths().size() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RifRmsWellPathReader, ReadFromFileWithSpaceInName )
{
    QString filePath = TEST_DATA_DIRECTORY + "well_with_space.rmswell";
    auto    wellData = RifRmsWellPathReader::readWellData( filePath );
    EXPECT_EQ( wellData.m_name, QString( "55 33-1" ) );
    EXPECT_EQ( RiaDefines::EclipseUnitSystem::UNITS_UNKNOWN, wellData.m_unitSystem );

    auto wellPath = wellData.m_wellPathGeometry;
    ASSERT_TRUE( wellPath.notNull() );

    ASSERT_TRUE( wellPath->hasDatumElevation() );
    EXPECT_DOUBLE_EQ( 25.0, wellPath->datumElevation() );
    EXPECT_EQ( 2u, wellPath->wellPathPoints().size() );
    EXPECT_EQ( 2u, wellPath->measuredDepths().size() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RifRmsWellPathReader, UnitSystemFromFileIsAssignedToWellPath )
{
    // Use field units, as metric is the default unit system of a well path
    RimWellPathCollection collection;
    RifWellPathImporter   importer;
    QString               errorMessage;

    auto* wellPath = new RimFileWellPath; // Owned by the collection
    wellPath->setFilepath( TEST_DATA_DIRECTORY + "well_field_units.rmswell" );
    ASSERT_TRUE( wellPath->readWellPathFile( &errorMessage, &importer, true ) );
    EXPECT_EQ( RiaDefines::EclipseUnitSystem::UNITS_FIELD, wellPath->unitSystemFromFile() );

    // Applied when added, also without any case to deduce the unit system from
    collection.addWellPath( wellPath );
    EXPECT_EQ( RiaDefines::EclipseUnitSystem::UNITS_FIELD, wellPath->unitSystem() );

    // Reading the file again, as on project load, must not change the unit system or reset user settings
    wellPath->setUnitSystem( RiaDefines::EclipseUnitSystem::UNITS_METRIC );
    wellPath->segmentCollection()->setLinerDiameter( 0.25 );
    ASSERT_TRUE( wellPath->readWellPathFile( &errorMessage, &importer, false ) );
    EXPECT_EQ( RiaDefines::EclipseUnitSystem::UNITS_METRIC, wellPath->unitSystem() );
    EXPECT_DOUBLE_EQ( 0.25, wellPath->segmentCollection()->linerDiameter() );
}
