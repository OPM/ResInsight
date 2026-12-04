/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026-     Equinor ASA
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

#include "RicExportContourMapToIrapFeature.h"

#include "RiaApplication.h"
#include "RiaLogging.h"

#include "RicExportContourMapToTextFeature.h"

#include "RifSurfio.h"

#include "ContourMap/RigContourMapProjection.h"
#include "ContourMap/RimContourMapProjection.h"
#include "ContourMap/RimEclipseContourMapView.h"
#include "RimGeoMechContourMapView.h"

#include "Riu3DMainWindowTools.h"
#include "RiuFileDialogTools.h"

#include "cafUtils.h"

#include <QAction>
#include <QFileInfo>
#include <QMessageBox>

#include <cmath>
#include <limits>

CAF_CMD_SOURCE_INIT( RicExportContourMapToIrapFeature, "RicExportContourMapToIrapFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportContourMapToIrapFeature::isCommandEnabled() const
{
    auto [eclipseContourMap, geoMechContourMap] = RicExportContourMapToTextFeature::findContourMapView();

    return eclipseContourMap || geoMechContourMap;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportContourMapToIrapFeature::onActionTriggered( bool isChecked )
{
    auto [eclipseContourMap, geoMechContourMap] = RicExportContourMapToTextFeature::findContourMapView();

    Rim3dView* view = nullptr;
    QString    contourMapName;
    if ( eclipseContourMap )
    {
        view           = eclipseContourMap;
        contourMapName = eclipseContourMap->createAutoName();
    }
    else if ( geoMechContourMap )
    {
        view           = geoMechContourMap;
        contourMapName = geoMechContourMap->createAutoName();
    }

    if ( !view ) return;

    RiaApplication* app        = RiaApplication::instance();
    const QString   defaultDir = app->lastUsedDialogDirectoryWithFallbackToProjectFolder( "CONTOUR_EXPORT" );

    const QString irapFilter           = "IRAP Classic (*.irap)";
    const QString griFilter            = "IRAP Binary (*.gri)";
    const QString fileExtensionFilter  = irapFilter + ";;" + griFilter;
    const QString defaultFileBaseName  = caf::Utils::makeValidFileBasename( contourMapName );
    const QString defaultAbsFileName   = caf::Utils::constructFullFileName( defaultDir, defaultFileBaseName, ".irap" );
    QString       selectedFileTypeName = irapFilter;

    QString fileName =
        RiuFileDialogTools::getSaveFileName( nullptr, "Export Contour Map to IRAP", defaultAbsFileName, fileExtensionFilter, &selectedFileTypeName );
    if ( fileName.isEmpty() ) return;

    // Make sure the file extension matches the selected format, as the extension decides the format
    const QString suffix = QFileInfo( fileName ).suffix().toLower();
    if ( suffix != "irap" && suffix != "gri" )
    {
        fileName += ( selectedFileTypeName == griFilter ) ? ".gri" : ".irap";

        // The overwrite check in the file dialog was done for the name without extension
        if ( QFileInfo::exists( fileName ) )
        {
            const auto answer = QMessageBox::question( Riu3DMainWindowTools::mainWindowWidget(),
                                                       "Export Contour Map to IRAP",
                                                       QString( "%1 already exists.\nDo you want to replace it?" ).arg( fileName ) );
            if ( answer != QMessageBox::Yes ) return;
        }
    }

    app->setLastUsedDialogDirectory( "CONTOUR_EXPORT", QFileInfo( fileName ).absolutePath() );

    auto result = exportContourMapToIrap( view, fileName );
    if ( result )
    {
        RiaLogging::info( QString( "Exported contour map to: %1" ).arg( fileName ).toStdString() );
    }
    else
    {
        RiaLogging::error( result.error().toStdString() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportContourMapToIrapFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Export Contour Map to IRAP..." );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> RicExportContourMapToIrapFeature::exportContourMapToIrap( Rim3dView* view, const QString& exportFileName )
{
    RimContourMapProjection* contourMapProjection = nullptr;
    if ( auto eclipseContourMap = dynamic_cast<RimEclipseContourMapView*>( view ) )
    {
        contourMapProjection = eclipseContourMap->contourMapProjection();
    }
    else if ( auto geoMechContourMap = dynamic_cast<RimGeoMechContourMapView*>( view ) )
    {
        contourMapProjection = geoMechContourMap->contourMapProjection();
    }
    else
    {
        return std::unexpected( "The view is not a contour map view" );
    }

    if ( !contourMapProjection ) return std::unexpected( "The contour map view has no projection" );

    // Make sure the results for the current time step are available, as they can be cleared when the view is not updated
    contourMapProjection->generateResultsIfNecessary( view->currentTimeStep() );

    const RigContourMapProjection* mapProjection = contourMapProjection->mapProjection();
    if ( !mapProjection ) return std::unexpected( "The contour map has no data to export" );

    const cvf::Vec2ui numVerticesIJ = mapProjection->numberOfVerticesIJ();
    if ( numVerticesIJ.x() < 2 || numVerticesIJ.y() < 2 ) return std::unexpected( "The contour map has no data to export" );

    const std::vector<double> xPositions = mapProjection->xVertexPositions();
    const std::vector<double> yPositions = mapProjection->yVertexPositions();
    const cvf::Vec3d          origin     = mapProjection->origin3d();

    RigRegularSurfaceData gridData;
    gridData.nx         = static_cast<int>( numVerticesIJ.x() );
    gridData.ny         = static_cast<int>( numVerticesIJ.y() );
    gridData.originX    = origin.x();
    gridData.originY    = origin.y();
    gridData.incrementX = xPositions.back() / ( gridData.nx - 1 );
    gridData.incrementY = yPositions.back() / ( gridData.ny - 1 );
    gridData.rotation   = 0.0;

    // Values are stored with x running fastest (index = j * nx + i). Undefined values in the contour map are infinite,
    // and are exported as NaN which is written as the undefined value of the IRAP format.
    const std::string fileName = exportFileName.toStdString();

    const bool isBinary = QFileInfo( exportFileName ).suffix().compare( "gri", Qt::CaseInsensitive ) == 0;

    try
    {
        // valueAtVertex() throws if the vertex results have not been computed
        std::vector<float> values( static_cast<size_t>( gridData.nx ) * gridData.ny );
        for ( int j = 0; j < gridData.ny; j++ )
        {
            for ( int i = 0; i < gridData.nx; i++ )
            {
                const double value = mapProjection->valueAtVertex( i, j );

                values[static_cast<size_t>( j ) * gridData.nx + i] = std::isfinite( value ) ? static_cast<float>( value )
                                                                                            : std::numeric_limits<float>::quiet_NaN();
            }
        }

        const bool ok = isBinary ? RifSurfio::exportToGri( fileName, gridData, values )
                                 : RifSurfio::exportToIrap( fileName, gridData, values );
        if ( ok ) return {};
    }
    catch ( const std::exception& e )
    {
        return std::unexpected( QString( "Failed to export contour map to: %1 (%2)" ).arg( exportFileName ).arg( e.what() ) );
    }

    return std::unexpected( QString( "Failed to export contour map to: %1" ).arg( exportFileName ) );
}
