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

#include "RimcTriangulatedSurface.h"

#include "KeyValueStore/RiaKeyValueStoreUtil.h"
#include "RiaApplication.h"

#include "RimSurfaceCollection.h"
#include "RimTriangulatedSurface.h"
#include "RimcDataContainerString.h"

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"

#include <QRegularExpression>

#include <cstdint>

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimTriangulatedSurface, RimcTriangulatedSurface_setGeometryFromKeys, "SetGeometryFromKeys" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcTriangulatedSurface_setGeometryFromKeys::RimcTriangulatedSurface_setGeometryFromKeys( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set geometry from keys", "", "", "Set geometry from keys." );

    CAF_PDM_InitScriptableFieldNoDefault( &m_verticesKey, "VerticesKey", "", "", "", "Key for x, y and depth of each vertex (float64)" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_trianglesKey, "TrianglesKey", "", "", "", "Key for three vertex indices per triangle (uint32)" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcTriangulatedSurface_setGeometryFromKeys::execute()
{
    RimTriangulatedSurface* surface = self<RimTriangulatedSurface>();
    if ( !surface ) return std::unexpected( "No surface found" );

    if ( m_verticesKey().isEmpty() || m_trianglesKey().isEmpty() )
        return std::unexpected( "VerticesKey and TrianglesKey must be non-empty." );

    auto keyValueStore = RiaApplication::instance()->keyValueStore();

    std::vector<double>   vertexValues   = RiaKeyValueStoreUtil::getValues<double>( *keyValueStore, m_verticesKey().toStdString() );
    std::vector<uint32_t> triangleValues = RiaKeyValueStoreUtil::getValues<uint32_t>( *keyValueStore, m_trianglesKey().toStdString() );

    keyValueStore->remove( m_verticesKey().toStdString() );
    keyValueStore->remove( m_trianglesKey().toStdString() );

    if ( vertexValues.empty() || vertexValues.size() % 3 != 0 )
        return std::unexpected( "Invalid vertices. Must be a non-empty list of x, y and depth values (float64)." );
    if ( triangleValues.empty() || triangleValues.size() % 3 != 0 )
        return std::unexpected( "Invalid triangles. Must be a non-empty list of three vertex indices per triangle (uint32)." );

    std::vector<cvf::Vec3d> vertices;
    for ( size_t i = 0; i < vertexValues.size(); i += 3 )
    {
        // Depth is positive downwards
        vertices.emplace_back( vertexValues[i], vertexValues[i + 1], -vertexValues[i + 2] );
    }

    std::vector<unsigned> triangleIndices;
    for ( uint32_t value : triangleValues )
    {
        if ( value >= vertices.size() )
            return std::unexpected(
                QString( "Invalid triangle index %1. Valid range: [0-%2]" ).arg( value ).arg( static_cast<int>( vertices.size() ) - 1 ) );

        triangleIndices.push_back( value );
    }

    surface->setGeometry( vertices, triangleIndices );
    surface->onLoadData();

    if ( auto coll = surface->firstAncestorOrThisOfType<RimSurfaceCollection>() )
    {
        coll->updateUiIconFromToggleField();
        coll->updateViews();
    }

    return nullptr;
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimTriangulatedSurface, RimcTriangulatedSurface_getGeometryToKeys, "GetGeometryToKeys" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcTriangulatedSurface_getGeometryToKeys::RimcTriangulatedSurface_getGeometryToKeys( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Get geometry to keys", "", "", "Get geometry to keys." );

    CAF_PDM_InitScriptableFieldNoDefault( &m_verticesKey, "VerticesKey", "", "", "", "Key for x, y and depth of each vertex (float64)" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_trianglesKey, "TrianglesKey", "", "", "", "Key for three vertex indices per triangle (uint32)" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcTriangulatedSurface_getGeometryToKeys::execute()
{
    RimTriangulatedSurface* surface = self<RimTriangulatedSurface>();
    if ( !surface ) return std::unexpected( "No surface found" );

    if ( m_verticesKey().isEmpty() || m_trianglesKey().isEmpty() )
        return std::unexpected( "VerticesKey and TrianglesKey must be non-empty." );

    surface->ensureLoaded();
    auto [vertices, triangleIndices] = surface->geometry();

    if ( vertices.empty() || triangleIndices.empty() ) return std::unexpected( "Surface has no geometry." );

    std::vector<double> vertexValues;
    vertexValues.reserve( vertices.size() * 3 );
    for ( const auto& vertex : vertices )
    {
        // Depth is positive downwards, the stored z is negative downwards
        vertexValues.push_back( vertex.x() );
        vertexValues.push_back( vertex.y() );
        vertexValues.push_back( -vertex.z() );
    }

    std::vector<uint32_t> triangleValues( triangleIndices.begin(), triangleIndices.end() );

    auto keyValueStore = RiaApplication::instance()->keyValueStore();
    RiaKeyValueStoreUtil::setValues( *keyValueStore, m_verticesKey().toStdString(), vertexValues );
    RiaKeyValueStoreUtil::setValues( *keyValueStore, m_trianglesKey().toStdString(), triangleValues );

    return nullptr;
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimTriangulatedSurface, RimcTriangulatedSurface_setPropertyFromKey, "SetPropertyFromKey" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcTriangulatedSurface_setPropertyFromKey::RimcTriangulatedSurface_setPropertyFromKey( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Set property from key", "", "", "Set property from key." );

    CAF_PDM_InitScriptableFieldNoDefault( &m_name, "Name", "", "", "", "Name" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_valueKey, "ValueKey", "", "", "", "Key Value" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcTriangulatedSurface_setPropertyFromKey::execute()
{
    RimTriangulatedSurface* surface = self<RimTriangulatedSurface>();
    if ( !surface ) return std::unexpected( "No surface found" );

    auto keyValueStore = RiaApplication::instance()->keyValueStore();

    std::vector<float> values = RiaKeyValueStoreUtil::getValues<float>( *keyValueStore, m_valueKey().toStdString() );
    keyValueStore->remove( m_valueKey().toStdString() );

    if ( values.empty() ) return std::unexpected( "Found unexpected empty property." );

    surface->ensureLoaded();
    if ( values.size() != surface->vertexCount() )
        return std::unexpected( "Failed to set property: incorrect dimensions. Must be one value per vertex." );

    // Property names are written space separated to the GOCAD TSurf file, so a name with a space would not read back
    if ( m_name().isEmpty() || m_name().contains( QRegularExpression( "\\s" ) ) )
        return std::unexpected( QString( "Invalid property name '%1'. Property names can not be empty or contain spaces." ).arg( m_name() ) );

    surface->setProperty( m_name, values );

    surface->onLoadData();

    if ( auto coll = surface->firstAncestorOrThisOfType<RimSurfaceCollection>() )
    {
        coll->updateUiIconFromToggleField();
        coll->updateViews();
    }

    return nullptr;
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimTriangulatedSurface, RimcTriangulatedSurface_getPropertyToKey, "GetPropertyToKey" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcTriangulatedSurface_getPropertyToKey::RimcTriangulatedSurface_getPropertyToKey( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Get property to key", "", "", "Get property to key." );

    CAF_PDM_InitScriptableFieldNoDefault( &m_name, "Name", "", "", "", "Name" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_valueKey, "ValueKey", "", "", "", "Key Value" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcTriangulatedSurface_getPropertyToKey::execute()
{
    RimTriangulatedSurface* surface = self<RimTriangulatedSurface>();
    if ( !surface ) return std::unexpected( "No surface found" );

    surface->ensureLoaded();
    std::vector<float> values = surface->getProperty( m_name );
    if ( values.empty() ) return std::unexpected( QString( "Property '%1' not found." ).arg( m_name() ) );

    auto keyValueStore = RiaApplication::instance()->keyValueStore();
    RiaKeyValueStoreUtil::setValues( *keyValueStore, m_valueKey().toStdString(), values );

    return nullptr;
}

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimTriangulatedSurface, RimcTriangulatedSurface_propertyNames, "PropertyNames" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcTriangulatedSurface_propertyNames::RimcTriangulatedSurface_propertyNames( caf::PdmObjectHandle* self )
    : PdmObjectMethod( self, PdmObjectMethod::NullPointerType::NULL_IS_INVALID, PdmObjectMethod::ResultType::PERSISTENT_FALSE )
{
    CAF_PDM_InitObject( "Property Names", "", "", "Property Names." );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcTriangulatedSurface_propertyNames::execute()
{
    RimTriangulatedSurface* surface = self<RimTriangulatedSurface>();
    if ( !surface ) return std::unexpected( "No surface found" );

    surface->ensureLoaded();

    auto dataObject            = new RimcDataContainerString();
    dataObject->m_stringValues = surface->propertyNames();

    return dataObject;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimcTriangulatedSurface_propertyNames::classKeywordReturnedType() const
{
    return RimcDataContainerString::classKeywordStatic();
}
