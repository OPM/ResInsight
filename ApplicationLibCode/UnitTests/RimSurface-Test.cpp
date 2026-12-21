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
#include "RifSurfio.h"
#include "RimEnsembleSurface.h"
#include "RimFileSurface.h"
#include "RimRegularFileSurface.h"
#include "RimRegularSurface.h"
#include "Surface/RigSurface.h"

#include "cafSignal.h"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <QThread>

#include <atomic>
#include <memory>
#include <optional>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Counts the geometry changes reported by a surface, and the changes reported outside the main thread
//--------------------------------------------------------------------------------------------------
class GeometryChangedCounter : public caf::SignalObserver
{
public:
    explicit GeometryChangedCounter( RimSurface* surface )
    {
        surface->geometryChanged.connect( this,
                                          [this]( const caf::SignalEmitter* )
                                          {
                                              count++;
                                              if ( QThread::currentThread() != QCoreApplication::instance()->thread() ) workerThreadCount++;
                                          } );
    }

    int count             = 0;
    int workerThreadCount = 0;
};

//--------------------------------------------------------------------------------------------------
/// Regular file surface counting the loads of the data
//--------------------------------------------------------------------------------------------------
class LoadCountingRegularFileSurface : public RimRegularFileSurface
{
public:
    bool onLoadData() override
    {
        loadCount++;
        return RimRegularFileSurface::onLoadData();
    }

    std::atomic<int> loadCount = 0;
};

//--------------------------------------------------------------------------------------------------
/// Flat surface at elevation z covering [0, 100] x [0, 100]
//--------------------------------------------------------------------------------------------------
bool writeFlatSurface( const QString& fileName, double z )
{
    const std::vector<cvf::Vec3d> vertices = { { 0.0, 0.0, z }, { 100.0, 0.0, z }, { 0.0, 100.0, z }, { 100.0, 100.0, z } };
    return RifSurfaceExporter::writeGocadTSurfFile( fileName, "surface", vertices, { 0, 1, 3, 0, 3, 2 } );
}

//--------------------------------------------------------------------------------------------------
/// Flat regular surface at the depth covering [-50, 150] x [-50, 150]
//--------------------------------------------------------------------------------------------------
bool writeFlatRegularSurface( const QString& fileName, float depth )
{
    const RigRegularSurfaceData
        surfaceData{ .nx = 3, .ny = 3, .originX = -50.0, .originY = -50.0, .incrementX = 100.0, .incrementY = 100.0, .rotation = 0.0 };
    return RifSurfio::exportToIrap( fileName.toStdString(), surfaceData, std::vector<float>( 9, depth ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimFileSurface* addFileSurface( RimEnsembleSurface* ensemble, const QString& fileName )
{
    auto surface = new RimFileSurface;
    surface->setFilePath( fileName );
    ensemble->addFileSurface( surface );
    return surface;
}

//--------------------------------------------------------------------------------------------------
/// Regular file surface where the values in the file are the depth, as for an imported surface
//--------------------------------------------------------------------------------------------------
RimRegularFileSurface* addRegularFileSurface( RimEnsembleSurface* ensemble, const QString& fileName )
{
    auto surface = new RimRegularFileSurface;
    surface->setFilePath( fileName );
    surface->setPropertyAsDepth( RimRegularFileSurface::propertyName() );
    ensemble->addSurface( surface );
    return surface;
}

//--------------------------------------------------------------------------------------------------
/// Ensemble of flat file surfaces, one for each elevation
//--------------------------------------------------------------------------------------------------
std::unique_ptr<RimEnsembleSurface> createEnsemble( const QTemporaryDir&          tempDir,
                                                    const std::vector<double>&    elevations,
                                                    std::vector<RimFileSurface*>* sourceSurfaces = nullptr )
{
    auto ensemble = std::make_unique<RimEnsembleSurface>();
    for ( size_t i = 0; i < elevations.size(); i++ )
    {
        const QString fileName = tempDir.filePath( QString( "surface_%1.ts" ).arg( i ) );
        if ( !writeFlatSurface( fileName, elevations[i] ) ) return nullptr;

        auto fileSurface = addFileSurface( ensemble.get(), fileName );
        if ( sourceSurfaces ) sourceSurfaces->push_back( fileSurface );
    }

    return ensemble;
}

//--------------------------------------------------------------------------------------------------
/// Elevation of the mean statistics surface at the first vertex
//--------------------------------------------------------------------------------------------------
std::optional<double> meanElevation( RimEnsembleSurface* ensemble )
{
    auto mean = ensemble->findStatisticsSurface( RiaDefines::StatisticsType::MEAN );
    if ( !mean || !mean->surfaceData() || mean->surfaceData()->vertices().empty() ) return std::nullopt;

    return mean->surfaceData()->vertices().front().z();
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// A statistics surface is recomputed when the source surfaces change, e.g. when the realizations are filtered
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleStatisticsSurfaceReportsRecomputedGeometry )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    auto ensemble = createEnsemble( tempDir, { -1000.0, -1010.0 } );
    ASSERT_NE( nullptr, ensemble );

    ensemble->loadDataAndUpdate();

    auto mean = ensemble->findStatisticsSurface( RiaDefines::StatisticsType::MEAN );
    ASSERT_NE( nullptr, mean );
    ASSERT_NE( nullptr, mean->surfaceData() );

    GeometryChangedCounter counter( mean );
    ensemble->loadDataAndUpdate();
    EXPECT_EQ( 1, counter.count );
    EXPECT_EQ( 0, counter.workerThreadCount );
}

//--------------------------------------------------------------------------------------------------
/// The source surfaces are loaded in parallel. A new statistics filter does not change them, so the source surfaces
/// are not loaded again and do not report a geometry change, which would be outside the main thread.
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleSourceSurfacesAreLoadedOnce )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    std::vector<RimFileSurface*> sourceSurfaces;
    auto                         ensemble = createEnsemble( tempDir, { -1000.0, -1010.0, -1020.0, -1030.0 }, &sourceSurfaces );
    ASSERT_NE( nullptr, ensemble );

    ensemble->loadDataAndUpdate();

    std::vector<std::unique_ptr<GeometryChangedCounter>> counters;
    std::vector<const RigSurface*>                       loadedData;
    for ( auto surface : sourceSurfaces )
    {
        ASSERT_TRUE( surface->isDataLoaded() );
        ASSERT_NE( nullptr, surface->surfaceData() );
        counters.push_back( std::make_unique<GeometryChangedCounter>( surface ) );
        loadedData.push_back( surface->surfaceData() );
    }

    ensemble->loadDataAndUpdate();

    for ( size_t i = 0; i < sourceSurfaces.size(); i++ )
    {
        EXPECT_EQ( loadedData[i], sourceSurfaces[i]->surfaceData() );
        EXPECT_EQ( 0, counters[i]->count );
    }
}

//--------------------------------------------------------------------------------------------------
/// A source surface where the file could not be read is not part of the statistics. A regular surface has no data,
/// and a triangulated surface has empty data.
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleStatisticsExcludeSourceSurfacesWithoutData )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    for ( const QString& missingFile : { QString( "missing.ts" ), QString( "missing.irap" ) } )
    {
        auto ensemble = std::make_unique<RimEnsembleSurface>();

        // The first source surface defines the vertices of the statistics
        const QString fileName = tempDir.filePath( missingFile );
        RimSurface*   failed   = nullptr;
        if ( missingFile.endsWith( ".irap" ) )
            failed = addRegularFileSurface( ensemble.get(), fileName );
        else
            failed = addFileSurface( ensemble.get(), fileName );

        for ( double z : { -1000.0, -1010.0 } )
        {
            const QString sourceFileName = tempDir.filePath( QString( "surface_%1.ts" ).arg( -z ) );
            ASSERT_TRUE( writeFlatSurface( sourceFileName, z ) );
            addFileSurface( ensemble.get(), sourceFileName );
        }

        ensemble->loadDataAndUpdate();

        EXPECT_TRUE( failed->isDataLoaded() );
        EXPECT_TRUE( !failed->surfaceData() || failed->surfaceData()->triangleIndices().empty() );

        const auto mean = meanElevation( ensemble.get() );
        ASSERT_TRUE( mean.has_value() ) << missingFile.toStdString();
        EXPECT_NEAR( -1005.0, *mean, 1e-3 ) << missingFile.toStdString();
    }
}

//--------------------------------------------------------------------------------------------------
/// A source surface where the load failed is loaded again on the main thread, and included in the statistics
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleSourceSurfaceIsLoadedAfterFailedLoad )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    auto ensemble = createEnsemble( tempDir, { -1000.0, -1010.0 } );
    ASSERT_NE( nullptr, ensemble );

    const QString regularFileName = tempDir.filePath( "regular.irap" );
    auto          regular         = addRegularFileSurface( ensemble.get(), regularFileName );

    ensemble->loadDataAndUpdate();
    ASSERT_TRUE( regular->isDataLoaded() );
    ASSERT_EQ( nullptr, regular->surfaceData() );
    EXPECT_NEAR( -1005.0, meanElevation( ensemble.get() ).value_or( 0.0 ), 1e-3 );

    GeometryChangedCounter counter( regular );
    ASSERT_TRUE( writeFlatRegularSurface( regularFileName, 1020.0f ) );
    ensemble->loadDataAndUpdate();

    ASSERT_NE( nullptr, regular->surfaceData() );
    EXPECT_EQ( 1, counter.count );
    EXPECT_EQ( 0, counter.workerThreadCount );
    EXPECT_NEAR( -1010.0, meanElevation( ensemble.get() ).value_or( 0.0 ), 1e-3 );
}

//--------------------------------------------------------------------------------------------------
/// A source surface where the first load failed is not loaded again by the same update
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleSourceSurfaceIsLoadedOnceByFailedFirstLoad )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    auto ensemble = createEnsemble( tempDir, { -1000.0, -1010.0 } );
    ASSERT_NE( nullptr, ensemble );

    // The surface has no data when the file is missing
    auto failed = new LoadCountingRegularFileSurface;
    failed->setFilePath( tempDir.filePath( "missing.irap" ) );
    failed->setPropertyAsDepth( RimRegularFileSurface::propertyName() );
    ensemble->addSurface( failed );

    ensemble->loadDataAndUpdate();
    EXPECT_TRUE( failed->isDataLoaded() );
    EXPECT_EQ( nullptr, failed->surfaceData() );
    EXPECT_EQ( 1, failed->loadCount );

    // Retried by the next update
    ensemble->loadDataAndUpdate();
    EXPECT_EQ( 2, failed->loadCount );
}

//--------------------------------------------------------------------------------------------------
/// A triangulated source surface where the file could not be read has empty data. It is loaded again by the next
/// update, and reports the geometry when the file can be read.
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleSourceSurfaceWithEmptyDataIsLoadedAgain )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    auto ensemble = createEnsemble( tempDir, { -1000.0, -1010.0 } );
    ASSERT_NE( nullptr, ensemble );

    const QString fileName = tempDir.filePath( "late.ts" );
    auto          late     = addFileSurface( ensemble.get(), fileName );

    ensemble->loadDataAndUpdate();
    ASSERT_TRUE( late->isDataLoaded() );
    ASSERT_FALSE( late->hasGeometry() );
    EXPECT_NEAR( -1005.0, meanElevation( ensemble.get() ).value_or( 0.0 ), 1e-3 );

    // Still no geometry, which is not a geometry change
    GeometryChangedCounter counter( late );
    ensemble->loadDataAndUpdate();
    EXPECT_FALSE( late->hasGeometry() );
    EXPECT_EQ( 0, counter.count );

    ASSERT_TRUE( writeFlatSurface( fileName, -1020.0 ) );
    ensemble->loadDataAndUpdate();

    EXPECT_TRUE( late->hasGeometry() );
    EXPECT_EQ( 1, counter.count );
    EXPECT_EQ( 0, counter.workerThreadCount );
    EXPECT_NEAR( -1010.0, meanElevation( ensemble.get() ).value_or( 0.0 ), 1e-3 );
}

//--------------------------------------------------------------------------------------------------
/// The statistics surfaces do not keep the previous geometry when no source surface has data
//--------------------------------------------------------------------------------------------------
TEST( RimSurface, EnsembleStatisticsAreClearedWithoutSourceData )
{
    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    auto                                ensemble = std::make_unique<RimEnsembleSurface>();
    std::vector<RimRegularFileSurface*> sourceSurfaces;
    for ( float depth : { 1000.0f, 1010.0f } )
    {
        const QString fileName = tempDir.filePath( QString( "regular_%1.irap" ).arg( depth ) );
        ASSERT_TRUE( writeFlatRegularSurface( fileName, depth ) );
        sourceSurfaces.push_back( addRegularFileSurface( ensemble.get(), fileName ) );
    }

    ensemble->loadDataAndUpdate();
    EXPECT_NEAR( -1005.0, meanElevation( ensemble.get() ).value_or( 0.0 ), 1e-3 );

    auto mean = ensemble->findStatisticsSurface( RiaDefines::StatisticsType::MEAN );
    ASSERT_NE( nullptr, mean );
    GeometryChangedCounter counter( mean );

    // The depth property is missing, so the source surfaces lose their data
    for ( auto surface : sourceSurfaces )
    {
        surface->setPropertyAsDepth( "Missing" );
        surface->onLoadData();
        ASSERT_EQ( nullptr, surface->surfaceData() );
    }

    ensemble->loadDataAndUpdate();

    EXPECT_EQ( nullptr, ensemble->statisticsSurface() );
    EXPECT_EQ( nullptr, mean->surfaceData() );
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
