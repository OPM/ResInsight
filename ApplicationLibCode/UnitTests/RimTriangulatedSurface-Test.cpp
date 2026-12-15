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
//  See the GNU General Public License at <http://www.gnu.org/licenses/gpl.html>
//  for more details.
//
/////////////////////////////////////////////////////////////////////////////////

#include "gtest/gtest.h"

#include "RifSurfaceExporter.h"
#include "RimTriangulatedSurface.h"

#include <QTemporaryDir>

//--------------------------------------------------------------------------------------------------
/// A surface that has only a file path, as after a project load, loads its data on first access
//--------------------------------------------------------------------------------------------------
TEST( RimTriangulatedSurface, AccessorsLoadUnloadedDataFromFile )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );
    const QString fileName = tempDir.filePath( "surface.ts" );

    const std::vector<cvf::Vec3d> vertices  = { { 0.0, 0.0, -10.0 }, { 1.0, 0.0, -11.0 }, { 0.0, 1.0, -12.0 } };
    const std::vector<unsigned>   triangles = { 0, 1, 2 };
    ASSERT_TRUE( RifSurfaceExporter::writeGocadTSurfFile( fileName, "surface", vertices, triangles, { "Prop" }, { { 1.0f, 2.0f, 3.0f } } ) );

    RimTriangulatedSurface surface;
    surface.setSurfaceFilePath( fileName );

    surface.ensureLoaded();
    auto [loadedVertices, loadedTriangles] = surface.geometry();
    ASSERT_EQ( vertices.size(), loadedVertices.size() );
    EXPECT_DOUBLE_EQ( -11.0, loadedVertices[1].z() );
    EXPECT_EQ( triangles, loadedTriangles );

    RimTriangulatedSurface propertySurface;
    propertySurface.setSurfaceFilePath( fileName );
    propertySurface.ensureLoaded();
    EXPECT_EQ( vertices.size(), propertySurface.vertexCount() );
    EXPECT_EQ( std::vector<QString>{ "Prop" }, propertySurface.propertyNames() );
    EXPECT_EQ( ( std::vector<float>{ 1.0f, 2.0f, 3.0f } ), propertySurface.getProperty( "Prop" ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimTriangulatedSurface, GeometryIsEmptyWithoutDataOrFile )
{
    RimTriangulatedSurface surface;
    EXPECT_TRUE( surface.geometry().first.empty() );
    EXPECT_EQ( 0u, surface.vertexCount() );
}
