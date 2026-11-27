/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025     Equinor ASA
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

#include "RimcGridView.h"

#include "RiaApplication.h"
#include "RiaCameraTools.h"
#include "RiaKeyValueStoreUtil.h"
#include "RiaViewRedrawScheduler.h"

#include "RicExportContourMapToTextFeature.h"

#include "Polygons/RimPolygon.h"
#include "Polygons/RimPolygonInViewCollection.h"
#include "Rim3dPropertiesInterface.h"
#include "Rim3dView.h"
#include "Rim3dViewCameraOperations.h"
#include "RimCase.h"
#include "RimEclipseCase.h"
#include "RimEclipseView.h"
#include "RimGeoMechCase.h"
#include "RimGeoMechView.h"
#include "RimGridView.h"
#include "Surfaces/RimSurface.h"
#include "Surfaces/RimSurfaceInViewCollection.h"

#include "Riu3DMainWindowTools.h"
#include "RiuViewer.h"

#include "cafPdmFieldScriptingCapability.h"

#include "cvfArray.h"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <cmath>

namespace
{
const double  defaultTimeoutSeconds = 5.0;
const QString timeoutDescription = "Seconds to wait for pending display model updates and redraws to finish before an error is reported. "
                                   "Use -1 to return immediately without waiting (asynchronous update)";

//--------------------------------------------------------------------------------------------------
/// A negative timeout (-1) means asynchronous update: return without waiting.
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> validateTimeout( double timeoutSeconds )
{
    if ( !std::isfinite( timeoutSeconds ) || timeoutSeconds == 0.0 || ( timeoutSeconds < 0.0 && timeoutSeconds != -1.0 ) )
    {
        return std::unexpected( "Timeout must be a positive number of seconds, or -1 for asynchronous update." );
    }

    return {};
}

//--------------------------------------------------------------------------------------------------
/// Flush scheduled display model updates and pump the event loop until nothing more is scheduled for
/// the view, then render once more so that the camera and the image are final.
/// A negative timeout (-1) means asynchronous update: return without waiting.
/// The timeout must be validated by the caller using validateTimeout() before any changes are made.
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> waitForViewToSettle( Rim3dView* view, double timeoutSeconds )
{
    if ( timeoutSeconds < 0.0 ) return nullptr;

    // The event loop is pumped below, which can delete the view (e.g. if the project is closed)
    caf::PdmPointer<Rim3dView> viewPointer( view );
    const QString              viewName = view->name();

    QElapsedTimer timer;
    timer.start();
    const double timeoutMs = timeoutSeconds * 1000.0;

    auto* scheduler = RiaViewRedrawScheduler::instance();
    do
    {
        // Do not force redraws while updates are blocked (e.g. during case import), as the data can be partly loaded
        if ( !scheduler->isUpdateBlocked() ) scheduler->performScheduledUpdates();

        // User input is excluded so that the wait has no side effects on the GUI state. Requests from the script
        // are not processed recursively, see RiaGrpcApplicationInterface::processRequests.
        QCoreApplication::processEvents( QEventLoop::ExcludeUserInputEvents );

        if ( viewPointer.isNull() ) return std::unexpected( QString( "View '%1' was deleted while waiting for updates." ).arg( viewName ) );

        if ( scheduler->hasScheduledView( viewPointer ) && static_cast<double>( timer.elapsed() ) > timeoutMs )
        {
            return std::unexpected( QString( "View '%1' did not finish updating within %2 seconds." ).arg( viewName ).arg( timeoutSeconds ) );
        }
    } while ( scheduler->hasScheduledView( viewPointer ) );

    if ( auto* viewer = viewPointer->viewer() ) viewer->repaint();

    return nullptr;
}
} // namespace

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimEclipseView, RimcGridView_visibleCellsInternal, "visible_cells_internal" );
CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, RimcGridView_setPolygonVisible, "set_polygon_visible" );
CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, RimcGridView_setSurfaceVisible, "set_surface_visible" );
CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, RimcGridView_setSurfaceProperty, "set_surface_property" );
CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, RimcGridView_setGridCellsVisible, "set_grid_cells_visible" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcGridView_setGridCellsVisible::RimcGridView_setGridCellsVisible( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set Grid Cells Visible", "", "", "Show or hide the grid cells in this view" );

    CAF_PDM_InitScriptableField( &m_visible, "Visible", true, "Visible" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcGridView_setGridCellsVisible::execute()
{
    auto* gridView = dynamic_cast<RimGridView*>( self<Rim3dView>() );
    if ( !gridView )
    {
        return std::unexpected( QString( "This view does not have grids." ) );
    }

    gridView->showGridCells( m_visible() );
    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcGridView_visibleCellsInternal::RimcGridView_visibleCellsInternal( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Visible Cells Internal", "", "", "Visible Cells Internal" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_visibilityKey, "VisibilityKey", "" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_timeStep, "TimeStep", "" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcGridView_visibleCellsInternal::execute()
{
    auto gridView = self<RimGridView>();
    if ( !gridView )
    {
        return std::unexpected( QString( "Grid view is null." ) );
    }

    if ( m_visibilityKey().isEmpty() )
    {
        return std::unexpected( QString( "Visibility key is empty." ) );
    }

    // Get the cell visibility array
    cvf::ref<cvf::UByteArray> visibleCells = gridView->currentTotalCellVisibility();

    if ( visibleCells.isNull() )
    {
        return std::unexpected( QString( "Failed to get cell visibility data." ) );
    }

    // Convert cvf::UByteArray to int32 values where 1 = visible, 0 = invisible
    std::vector<int32_t> visibilityValues;
    visibilityValues.reserve( visibleCells->size() );
    for ( size_t i = 0; i < visibleCells->size(); ++i )
    {
        visibilityValues.push_back( ( *visibleCells )[i] ? 1 : 0 );
    }

    // Store the visibility data in the key-value store
    auto keyValueStore = RiaApplication::instance()->keyValueStore();
    RiaKeyValueStoreUtil::setValues( *keyValueStore, m_visibilityKey().toStdString(), visibilityValues );

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcGridView_setPolygonVisible::RimcGridView_setPolygonVisible( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set Polygon Visible", "", "", "Set polygon visibility in this view" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_polygon, "Polygon", "Polygon" );
    CAF_PDM_InitScriptableField( &m_visible, "Visible", true, "Visible" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcGridView_setPolygonVisible::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view )
    {
        return std::unexpected( QString( "No view is available." ) );
    }

    if ( !m_polygon() )
    {
        return std::unexpected( QString( "Polygon is null." ) );
    }

    auto* collection = view->polygonInViewCollection();
    if ( !collection || !collection->setPolygonVisible( m_polygon(), m_visible() ) )
    {
        return std::unexpected( QString( "Polygon '%1' is not available in this view." ).arg( m_polygon()->name() ) );
    }

    view->scheduleCreateDisplayModelAndRedraw();
    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcGridView_setSurfaceVisible::RimcGridView_setSurfaceVisible( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set Surface Visible", "", "", "Set surface visibility in this view" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_surface, "Surface", "Surface" );
    CAF_PDM_InitScriptableField( &m_visible, "Visible", true, "Visible" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcGridView_setSurfaceVisible::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view )
    {
        return std::unexpected( QString( "No view is available." ) );
    }

    if ( !m_surface() )
    {
        return std::unexpected( QString( "Surface is null." ) );
    }

    auto* collection = view->surfaceInViewCollection();
    if ( !collection || !collection->setSurfaceVisible( m_surface(), m_visible() ) )
    {
        return std::unexpected( QString( "Surface '%1' is not available in this view." ).arg( m_surface()->fullName() ) );
    }

    view->scheduleCreateDisplayModelAndRedraw();
    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcGridView_setSurfaceProperty::RimcGridView_setSurfaceProperty( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set Surface Property", "", "", "Set the surface property shown in this view" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_surface, "Surface", "Surface" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_propertyName, "PropertyName", "Property Name" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcGridView_setSurfaceProperty::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view )
    {
        return std::unexpected( QString( "No view is available." ) );
    }

    if ( !m_surface() )
    {
        return std::unexpected( QString( "Surface is null." ) );
    }

    auto* collection = view->surfaceInViewCollection();
    if ( !collection )
    {
        return std::unexpected( QString( "Surface '%1' is not available in this view." ).arg( m_surface()->fullName() ) );
    }

    auto result = collection->setSurfaceProperty( m_surface(), m_propertyName() );
    if ( !result ) return std::unexpected( result.error() );

    view->scheduleCreateDisplayModelAndRedraw();
    return nullptr;
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_clone, "clone" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_clone::Rim3dView_clone( caf::PdmObjectHandle* self )
    : caf::PdmObjectCreationMethod( self )
{
    CAF_PDM_InitObject( "Clone View", "", "", "Clone the view and add the copy to the same case" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_clone::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    Rim3dView* newView = nullptr;
    if ( auto* eclipseView = dynamic_cast<RimEclipseView*>( view ) )
    {
        RimEclipseCase* eclipseCase = eclipseView->eclipseCase();
        if ( !eclipseCase ) return std::unexpected( "The view has no case." );

        RimEclipseView* newEclipseView = eclipseCase->createCopyAndAddView( eclipseView );
        newEclipseView->loadDataAndUpdate();
        eclipseCase->updateConnectedEditors();
        newView = newEclipseView;
    }
    else if ( auto* geoMechView = dynamic_cast<RimGeoMechView*>( view ) )
    {
        RimGeoMechCase* geoMechCase = geoMechView->geoMechCase();
        if ( !geoMechCase ) return std::unexpected( "The view has no case." );

        RimGeoMechView* newGeoMechView = geoMechCase->createCopyAndAddView( geoMechView );
        newGeoMechView->loadDataAndUpdate();
        geoMechCase->updateConnectedEditors();
        newView = newGeoMechView;
    }

    if ( !newView ) return std::unexpected( QString( "Could not clone view '%1'" ).arg( view->name() ) );

    Riu3DMainWindowTools::setExpanded( newView );
    return newView;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString Rim3dView_clone::classKeywordReturnedType() const
{
    return Rim3dView::classKeywordStatic();
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_setTimeStep, "setTimeStep" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_setTimeStep::Rim3dView_setTimeStep( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set Time Step", "", "", "Set the current time step of the view" );

    CAF_PDM_InitScriptableField( &m_timeStep, "TimeStep", 0, "Time Step", "", "", "Zero-based time step index" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void Rim3dView_setTimeStep::setTimeStep( int timeStep )
{
    m_timeStep = timeStep;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_setTimeStep::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    RimCase* rimCase = view->ownerCase();
    if ( !rimCase ) return std::unexpected( "The view has no case." );

    const int maxTimeStep = static_cast<int>( rimCase->timeStepStrings().size() ) - 1;
    if ( m_timeStep() < 0 || m_timeStep() > maxTimeStep )
    {
        return std::unexpected( QString( "Time step %1 is out of range [0, %2] for case '%3'" )
                                    .arg( m_timeStep() )
                                    .arg( maxTimeStep )
                                    .arg( rimCase->caseUserDescription() ) );
    }

    view->setCurrentTimeStepAndUpdate( m_timeStep() );
    view->createDisplayModelAndRedraw();

    return nullptr;
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_setCamera, "setCamera" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_setCamera::Rim3dView_setCamera( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set Camera",
                        "",
                        "",
                        "Orbit the camera around the center of the view (point of interest) with the given azimuth, tilt and zoom" );

    CAF_PDM_InitScriptableField( &m_azimuth,
                                 "Azimuth",
                                 0.0,
                                 "Azimuth",
                                 "",
                                 "",
                                 "Compass bearing of the viewing direction in degrees, from 0 to 360 (0 = looking north, 90 = "
                                 "looking east)" );
    m_azimuth.setRange( 0.0, 360.0 );

    CAF_PDM_InitScriptableField( &m_tilt,
                                 "Tilt",
                                 0.0,
                                 "Tilt",
                                 "",
                                 "",
                                 "Angle in degrees between the viewing direction and straight down, from 0 to 180 (0 = looking "
                                 "down, 90 = horizontal)" );
    m_tilt.setRange( 0.0, 180.0 );

    CAF_PDM_InitScriptableField( &m_zoom,
                                 "Zoom",
                                 1.0,
                                 "Zoom",
                                 "",
                                 "",
                                 "Zoom factor from 0.001 to 1000 relative to the current distance to the center of the view. 1 "
                                 "keeps the distance, larger values move the camera closer" );
    m_zoom.setRange( 0.001, 1000.0 );

    CAF_PDM_InitScriptableField( &m_timeout, "Timeout", defaultTimeoutSeconds, "Timeout", "", "", timeoutDescription );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_setCamera::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    if ( auto valid = validateTimeout( m_timeout() ); !valid ) return std::unexpected( valid.error() );
    // The field ranges do not reject NaN
    if ( !std::isfinite( m_azimuth() ) || !std::isfinite( m_tilt() ) || !std::isfinite( m_zoom() ) )
    {
        return std::unexpected( "Azimuth, tilt and zoom must be finite numbers." );
    }

    if ( !view->viewer() ) return std::unexpected( QString( "View '%1' has no viewer." ).arg( view->name() ) );

    const auto orientation = RiaCameraTools::fromAzimuthAndTilt( m_azimuth(), m_tilt() );
    if ( !Rim3dViewCameraOperations::orbitPointOfInterest( *view, orientation.direction, orientation.up, m_zoom() ) )
    {
        return std::unexpected( QString( "View '%1' has no camera to move." ).arg( view->name() ) );
    }

    return waitForViewToSettle( view, m_timeout() );
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_setViewFrom, "setViewFrom" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_setViewFrom::Rim3dView_setViewFrom( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set View From", "", "", "Look at the center of the model from a standard side, like the View From commands in the GUI" );

    CAF_PDM_InitScriptableField( &m_viewFrom,
                                 "ViewFrom",
                                 caf::AppEnum<RiaDefines::ViewFrom>( RiaDefines::ViewFrom::TOP ),
                                 "View From",
                                 "",
                                 "",
                                 "The side to look at the model from. NORTH means viewed from the north, looking south" );

    CAF_PDM_InitScriptableField( &m_timeout, "Timeout", defaultTimeoutSeconds, "Timeout", "", "", timeoutDescription );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_setViewFrom::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    if ( auto valid = validateTimeout( m_timeout() ); !valid ) return std::unexpected( valid.error() );
    if ( !view->viewer() ) return std::unexpected( QString( "View '%1' has no viewer." ).arg( view->name() ) );

    const auto orientation = RiaCameraTools::fromViewFrom( m_viewFrom() );
    if ( !Rim3dViewCameraOperations::setViewDirectionAndFit( *view, orientation.direction, orientation.up, 1.0 ) )
    {
        return std::unexpected( QString( "View '%1' has no model to look at." ).arg( view->name() ) );
    }

    return waitForViewToSettle( view, m_timeout() );
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_zoomAll, "zoomAll" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_zoomAll::Rim3dView_zoomAll( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Zoom All", "", "", "Move the camera so that the whole model is visible" );

    CAF_PDM_InitScriptableField( &m_timeout, "Timeout", defaultTimeoutSeconds, "Timeout", "", "", timeoutDescription );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_zoomAll::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    if ( auto valid = validateTimeout( m_timeout() ); !valid ) return std::unexpected( valid.error() );
    if ( !view->viewer() ) return std::unexpected( QString( "View '%1' has no viewer." ).arg( view->name() ) );

    view->zoomAll();

    return waitForViewToSettle( view, m_timeout() );
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_flyToObject, "flyToObject" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_flyToObject::Rim3dView_flyToObject( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Fly To Object", "", "", "Move the camera to an object, like Fly to Object in the GUI" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_object,
                                          "Object",
                                          "Object",
                                          "",
                                          "",
                                          "Object to fly to, such as a surface, a simulation well, a fracture or a perforation interval" );

    CAF_PDM_InitScriptableField( &m_timeout, "Timeout", defaultTimeoutSeconds, "Timeout", "", "", timeoutDescription );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_flyToObject::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    if ( auto valid = validateTimeout( m_timeout() ); !valid ) return std::unexpected( valid.error() );
    if ( !m_object() ) return std::unexpected( "No object is given." );

    auto* boundingBoxProvider = dynamic_cast<Rim3dPropertiesInterface*>( m_object() );
    if ( !boundingBoxProvider ) return std::unexpected( "The object does not have a bounding box to fly to." );

    const auto boundingBox = boundingBoxProvider->boundingBoxInDomainCoords();
    if ( !boundingBox.isValid() ) return std::unexpected( "The object has no valid bounding box." );

    if ( !view->viewer() ) return std::unexpected( QString( "View '%1' has no viewer." ).arg( view->name() ) );

    if ( !Rim3dViewCameraOperations::flyToBoundingBox( *view, boundingBox ) )
    {
        return std::unexpected( QString( "View '%1' could not fly to the object." ).arg( view->name() ) );
    }

    return waitForViewToSettle( view, m_timeout() );
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_waitForUpdates, "waitForUpdates" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_waitForUpdates::Rim3dView_waitForUpdates( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Wait For Updates", "", "", "Wait until pending display model updates and redraws of the view are finished" );

    CAF_PDM_InitScriptableField( &m_timeout, "Timeout", defaultTimeoutSeconds, "Timeout", "", "", timeoutDescription );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_waitForUpdates::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    if ( auto valid = validateTimeout( m_timeout() ); !valid ) return std::unexpected( valid.error() );
    return waitForViewToSettle( view, m_timeout() );
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( Rim3dView, Rim3dView_exportContourMapToText, "exportContourMapToText" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Rim3dView_exportContourMapToText::Rim3dView_exportContourMapToText( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Export Contour Map To Text", "", "", "Export the contour map of a contour map view to a text file" );

    CAF_PDM_InitScriptableField( &m_exportFileName, "ExportFileName", QString(), "Export File Name", "", "", "Full path of the file to write" );
    CAF_PDM_InitScriptableField( &m_exportLocalCoordinates,
                                 "ExportLocalCoordinates",
                                 false,
                                 "Export Local Coordinates",
                                 "",
                                 "",
                                 "Export local coordinates instead of UTM" );
    CAF_PDM_InitScriptableField( &m_undefinedValueLabel,
                                 "UndefinedValueLabel",
                                 QString( "NaN" ),
                                 "Undefined Value Label",
                                 "",
                                 "",
                                 "Text written for undefined values" );
    CAF_PDM_InitScriptableField( &m_excludeUndefinedValues, "ExcludeUndefinedValues", false, "Exclude Undefined Values", "", "", "Skip undefined values" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> Rim3dView_exportContourMapToText::execute()
{
    auto* view = self<Rim3dView>();
    if ( !view ) return std::unexpected( "No view is available." );

    if ( m_exportFileName().isEmpty() ) return std::unexpected( "No export file name specified." );

    auto result = RicExportContourMapToTextFeature::exportContourMapToText( view,
                                                                            m_exportFileName(),
                                                                            m_exportLocalCoordinates(),
                                                                            m_undefinedValueLabel(),
                                                                            m_excludeUndefinedValues() );
    if ( !result ) return std::unexpected( result.error() );

    return nullptr;
}
