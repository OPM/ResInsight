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

#include "RiaStatisticsDefines.h"
#include "RifSurfaceExporter.h"
#include "RimEnsembleSurface.h"
#include "RimFileSurface.h"
#include "RimRegularSurface.h"

#include "cafSignal.h"

#include <QTemporaryDir>

#include <memory>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Counts the geometry changes reported by a surface
//--------------------------------------------------------------------------------------------------
class GeometryChangedCounter : public caf::SignalObserver
{
public:
    explicit GeometryChangedCounter( RimSurface* surface )
    {
        surface->geometryChanged.connect( this, [this]( const caf::SignalEmitter* ) { count++; } );
    }

    int count = 0;
};

//--------------------------------------------------------------------------------------------------
/// Flat surface at elevation z covering [0, 100] x [0, 100]
//--------------------------------------------------------------------------------------------------
bool writeFlatSurface( const QString& fileName, double z )
{
    const std::vector<cvf::Vec3d> vertices = { { 0.0, 0.0, z }, { 100.0, 0.0, z }, { 0.0, 100.0, z }, { 100.0, 100.0, z } };
    return RifSurfaceExporter::writeGocadTSurfFile( fileName, "surface", vertices, { 0, 1, 3, 0, 3, 2 } );
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// A statistics surface is recomputed when the source surfaces change, e.g. when the realizations are filtered
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleStatisticsSurfaceReportsRecomputedGeometry )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    auto ensemble = std::make_unique<RimEnsembleSurface>();
    for ( int i = 0; i < 2; i++ )
    {
        const QString fileName = tempDir.filePath( QString( "surface_%1.ts" ).arg( i ) );
        ASSERT_TRUE( writeFlatSurface( fileName, -1000.0 - 10.0 * i ) );

        auto fileSurface = new RimFileSurface;
        fileSurface->setFilePath( fileName );
        ensemble->addFileSurface( fileSurface );
    }

    ensemble->loadDataAndUpdate();

    auto mean = ensemble->findStatisticsSurface( RiaDefines::StatisticsType::MEAN );
    ASSERT_NE( nullptr, mean );
    ASSERT_NE( nullptr, mean->surfaceData() );

    GeometryChangedCounter counter( mean );
    ensemble->loadDataAndUpdate();
    EXPECT_EQ( 1, counter.count );
}

//--------------------------------------------------------------------------------------------------
/// The first load creates the data from the definition of the surface, and is not a geometry change
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, FirstLoadIsNotGeometryChange )
{
    RimRegularSurface surface;
    surface.setNx( 2 );
    surface.setNy( 2 );

    GeometryChangedCounter counter( &surface );

    surface.loadDataIfRequired();
    ASSERT_NE( nullptr, surface.surfaceData() );
    EXPECT_EQ( 0, counter.count );

    surface.onLoadData();
    EXPECT_EQ( 1, counter.count );
}

//--------------------------------------------------------------------------------------------------
/// A surface where the first load failed reports the geometry when a later load succeeds
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, LoadAfterFailedFirstLoadIsGeometryChange )
{
    RimRegularSurface surface;
    surface.setNx( 2 );
    surface.setNy( 2 );
    surface.setPropertyAsDepth( "Depth" );

    GeometryChangedCounter counter( &surface );

    // The depth property is missing
    surface.loadDataIfRequired();
    ASSERT_EQ( nullptr, surface.surfaceData() );
    EXPECT_EQ( 0, counter.count );

    // Still no data, so the geometry is unchanged
    surface.loadDataIfRequired();
    EXPECT_EQ( 0, counter.count );

    surface.setProperty( "Depth", { 1000.0f, 1000.0f, 1000.0f, 1000.0f } );
    surface.onLoadData();
    ASSERT_NE( nullptr, surface.surfaceData() );
    EXPECT_EQ( 1, counter.count );

    // Losing the data is also a change
    surface.setPropertyAsDepth( "Missing" );
    surface.onLoadData();
    EXPECT_EQ( nullptr, surface.surfaceData() );
    EXPECT_EQ( 2, counter.count );
}
