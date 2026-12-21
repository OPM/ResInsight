/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2020-     Equinor ASA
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
//////////////////////////////////////////////////////////////////////////////////
#include "RiaGrpcNNCPropertiesService.h"

#include "RiaGrpcCallbacks.h"
#include "RiaGrpcCaseService.h"
#include "RiaGrpcHelper.h"
#include "RiaNNCTools.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultInfo.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"

#include "RimEclipseCase.h"
#include "RimEclipseCellColors.h"
#include "RimEclipseInputCase.h"
#include "RimEclipseInputProperty.h"
#include "RimEclipseInputPropertyCollection.h"
#include "RimEclipseView.h"
#include "RimIntersectionCollection.h"

using namespace rips;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaNNCConnectionsStateHandler::RiaNNCConnectionsStateHandler()
    : m_request( nullptr )
    , m_eclipseCase( nullptr )
    , m_currentIdx( 0u )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCConnectionsStateHandler::init( const rips::CaseRequest* request )
{
    CAF_ASSERT( request );
    m_request = request;

    RimCase* rimCase = RiaGrpcHelper::findCase( m_request->id() );
    m_eclipseCase    = dynamic_cast<RimEclipseCase*>( rimCase );

    if ( !( m_eclipseCase && m_eclipseCase->eclipseCaseData() && m_eclipseCase->eclipseCaseData()->mainGrid() ) )
    {
        return grpc::Status( grpc::NOT_FOUND, "Eclipse Case not found" );
    }

    return grpc::Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
rips::Vec3i* createConnectionVec3i( const RiaNNCCell& cell )
{
    rips::Vec3i* vec = new rips::Vec3i;
    vec->set_i( cell.i );
    vec->set_j( cell.j );
    vec->set_k( cell.k );

    return vec;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCConnectionsStateHandler::assignReply( rips::NNCConnections* reply )
{
    RigEclipseCaseData& caseData = *m_eclipseCase->eclipseCaseData();

    size_t       connectionCount = RiaNNCTools::connectionCount( caseData );
    const size_t packageSize     = RiaGrpcHelper::numberOfDataUnitsInPackage( sizeof( rips::NNCConnection ) );
    size_t       indexInPackage  = 0u;
    reply->mutable_connections()->Reserve( (int)packageSize );
    for ( ; indexInPackage < packageSize && m_currentIdx < connectionCount; ++indexInPackage )
    {
        const RiaNNCConnection connection = RiaNNCTools::connection( caseData, m_currentIdx );

        NNCConnection* nncConnection = reply->add_connections();
        nncConnection->set_allocated_cell1( createConnectionVec3i( connection.cell1 ) );
        nncConnection->set_allocated_cell2( createConnectionVec3i( connection.cell2 ) );
        nncConnection->set_cell_grid_index1( connection.cell1.gridIndex );
        nncConnection->set_cell_grid_index2( connection.cell2.gridIndex );

        m_currentIdx++;
    }

    if ( indexInPackage > 0u )
    {
        return Status::OK;
    }
    return Status( grpc::OUT_OF_RANGE, "We've reached the end. This is not an error but means transmission is finished" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcNNCPropertiesService::GetNNCConnections( grpc::ServerContext*           context,
                                                             const rips::CaseRequest*       request,
                                                             rips::NNCConnections*          reply,
                                                             RiaNNCConnectionsStateHandler* stateHandler )
{
    return stateHandler->assignReply( reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaNNCValuesStateHandler::RiaNNCValuesStateHandler()
    : m_request( nullptr )
    , m_eclipseCase( nullptr )
    , m_currentIdx( 0u )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCValuesStateHandler::init( const rips::NNCValuesRequest* request )
{
    CAF_ASSERT( request );
    m_request = request;

    RimCase* rimCase = RiaGrpcHelper::findCase( m_request->case_id() );
    m_eclipseCase    = dynamic_cast<RimEclipseCase*>( rimCase );

    if ( !( m_eclipseCase && m_eclipseCase->eclipseCaseData() && m_eclipseCase->eclipseCaseData()->mainGrid() ) )
    {
        return grpc::Status( grpc::NOT_FOUND, "Eclipse Case not found" );
    }

    return grpc::Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCValuesStateHandler::assignReply( rips::NNCValues* reply )
{
    RigEclipseCaseData& caseData = *m_eclipseCase->eclipseCaseData();

    QString                   propertyName = QString::fromStdString( m_request->property_name() );
    RigNNCData::NNCResultType propertyType = static_cast<RigNNCData::NNCResultType>( m_request->property_type() );
    size_t                    timeStep     = m_request->time_step();

    const size_t connectionCount = RiaNNCTools::connectionCount( caseData );

    const std::vector<double>* nncValues = RiaNNCTools::values( caseData, propertyType, propertyName, timeStep );
    if ( !nncValues || ( nncValues->empty() && connectionCount > 0 ) )
    {
        return Status( grpc::NOT_FOUND, "No values found" );
    }

    const size_t valueCount     = std::min( connectionCount, nncValues->size() );
    const size_t packageSize    = RiaGrpcHelper::numberOfDataUnitsInPackage( sizeof( double ) );
    size_t       indexInPackage = 0u;
    reply->mutable_values()->Reserve( (int)packageSize );
    for ( ; indexInPackage < packageSize && m_currentIdx < valueCount; ++indexInPackage )
    {
        reply->add_values( nncValues->at( m_currentIdx ) );
        m_currentIdx++;
    }

    if ( indexInPackage > 0u )
    {
        return Status::OK;
    }
    return Status( grpc::OUT_OF_RANGE, "We've reached the end. This is not an error but means transmission is finished" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcNNCPropertiesService::GetNNCValues( grpc::ServerContext*          context,
                                                        const rips::NNCValuesRequest* request,
                                                        rips::NNCValues*              reply,
                                                        RiaNNCValuesStateHandler*     stateHandler )
{
    return stateHandler->assignReply( reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcNNCPropertiesService::GetAvailableNNCProperties( grpc::ServerContext*    context,
                                                                     const CaseRequest*      request,
                                                                     AvailableNNCProperties* reply )
{
    RimEclipseCase* eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( request->id() ) );
    if ( eclipseCase && RiaNNCTools::hasConnectionData( eclipseCase->eclipseCaseData() ) )
    {
        for ( const RiaNNCProperty& nncProperty : RiaNNCTools::properties( *eclipseCase->eclipseCaseData() ) )
        {
            AvailableNNCProperty* property = reply->add_properties();
            property->set_name( nncProperty.name.toStdString() );
            property->set_property_type( static_cast<NNCPropertyType>( nncProperty.type ) );
        }

        return grpc::Status::OK;
    }
    return grpc::Status( grpc::NOT_FOUND, "No such case" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaNNCInputValuesStateHandler::RiaNNCInputValuesStateHandler( bool )
    : m_eclipseCase( nullptr )
    , m_streamedValueCount( 0u )
    , m_cellCount( 0u )
    , m_timeStep( 0u )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCInputValuesStateHandler::init( const NNCValuesInputRequest* request )
{
    int caseId    = request->case_id();
    m_eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( caseId ) );

    if ( m_eclipseCase && m_eclipseCase->eclipseCaseData() && m_eclipseCase->eclipseCaseData()->mainGrid() )
    {
        if ( request->time_step() < 0 )
        {
            return grpc::Status( grpc::INVALID_ARGUMENT, "The time step must not be negative" );
        }

        auto caseData      = m_eclipseCase->eclipseCaseData();
        auto porosityModel = static_cast<RiaDefines::PorosityModelType>( request->porosity_model() );
        m_timeStep         = request->time_step();
        m_propertyName     = QString::fromStdString( request->property_name() );

        if ( !RiaNNCTools::registerGeneratedProperty( *m_eclipseCase, porosityModel, m_propertyName ) )
        {
            return grpc::Status( grpc::NOT_FOUND,
                                 "No results for porosity model, or the name is used by a native property." );
        }

        RiaNNCTools::generatedValuesForWriting( *caseData, m_propertyName, m_timeStep );
        m_cellCount = RiaNNCTools::connectionCount( *caseData );

        return Status::OK;
    }

    return grpc::Status( grpc::NOT_FOUND, "Couldn't find an Eclipse case matching the case Id" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCInputValuesStateHandler::init( const rips::NNCValuesChunk* chunk )
{
    if ( chunk->has_params() )
    {
        return init( &( chunk->params() ) );
    }
    return grpc::Status( grpc::INVALID_ARGUMENT, "Need to have PropertyRequest parameters in first message" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaNNCInputValuesStateHandler::receiveStreamRequest( const NNCValuesChunk*      request,
                                                                  ClientToServerStreamReply* reply )
{
    if ( request->has_values() )
    {
        auto values = request->values().values();
        if ( !values.empty() )
        {
            RigNNCData* nncData = m_eclipseCase->eclipseCaseData()->mainGrid()->nncData();

            std::vector<std::vector<double>>* resultsToAdd =
                nncData->generatedConnectionScalarResultByName( m_propertyName );

            size_t currentCellIdx = m_streamedValueCount;
            m_streamedValueCount += values.size();

            for ( int i = 0; i < values.size() && currentCellIdx < m_cellCount; ++i, ++currentCellIdx )
            {
                resultsToAdd->at( m_timeStep )[currentCellIdx] = values[i];
            }

            if ( m_streamedValueCount > m_cellCount )
            {
                return grpc::Status( grpc::OUT_OF_RANGE, "Attempting to write out of bounds" );
            }
            reply->set_accepted_value_count( static_cast<int64_t>( currentCellIdx ) );
            return Status::OK;
        }
    }
    return Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaNNCInputValuesStateHandler::totalValueCount() const
{
    return m_cellCount;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaNNCInputValuesStateHandler::streamedValueCount() const
{
    return m_streamedValueCount;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaNNCInputValuesStateHandler::finish()
{
    if ( m_eclipseCase != nullptr )
    {
        RiaNNCTools::completeWriting( *m_eclipseCase, m_propertyName );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcNNCPropertiesService::SetNNCValues( grpc::ServerContext*             context,
                                                        const rips::NNCValuesChunk*      chunk,
                                                        rips::ClientToServerStreamReply* reply,
                                                        RiaNNCInputValuesStateHandler*   stateHandler )
{
    return stateHandler->receiveStreamRequest( chunk, reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaGrpcCallbackInterface*> RiaGrpcNNCPropertiesService::createCallbacks()
{
    using Self = RiaGrpcNNCPropertiesService;

    std::vector<RiaGrpcCallbackInterface*> callbacks;
    callbacks =
        { new RiaGrpcUnaryCallback<Self, CaseRequest, AvailableNNCProperties>( this,
                                                                               &Self::GetAvailableNNCProperties,
                                                                               &Self::RequestGetAvailableNNCProperties ),
          new RiaGrpcServerToClientStreamCallback<Self,
                                                  CaseRequest,
                                                  rips::NNCConnections,
                                                  RiaNNCConnectionsStateHandler>( this,
                                                                                  &Self::GetNNCConnections,
                                                                                  &Self::RequestGetNNCConnections,
                                                                                  new RiaNNCConnectionsStateHandler ),
          new RiaGrpcServerToClientStreamCallback<Self,
                                                  NNCValuesRequest,
                                                  rips::NNCValues,
                                                  RiaNNCValuesStateHandler>( this,
                                                                             &Self::GetNNCValues,
                                                                             &Self::RequestGetNNCValues,
                                                                             new RiaNNCValuesStateHandler ),

          new RiaGrpcClientToServerStreamCallback<Self,
                                                  NNCValuesChunk,
                                                  ClientToServerStreamReply,
                                                  RiaNNCInputValuesStateHandler>( this,
                                                                                  &Self::SetNNCValues,
                                                                                  &Self::RequestSetNNCValues,
                                                                                  new RiaNNCInputValuesStateHandler(
                                                                                      true ) ) };

    return callbacks;
}

static bool RiaGrpcNNCPropertiesService_init =
    RiaGrpcServiceFactory::instance()->registerCreator<RiaGrpcNNCPropertiesService>(
        typeid( RiaGrpcNNCPropertiesService ).hash_code() );
