/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2019-     Equinor ASA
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
#include "RiaGrpcPropertiesService.h"

#include "RiaActiveCellPropertyReader.h"
#include "RiaGridPropertyReader.h"
#include "RiaGrpcCallbacks.h"
#include "RiaGrpcCaseService.h"
#include "RiaGrpcHelper.h"
#include "RiaPropertyCatalog.h"
#include "RiaPropertyWriter.h"
#include "RiaSelectedCellTools.h"

#include "RigActiveCellInfo.h"
#include "RigActiveCellsResultAccessor.h"
#include "RigAllGridCellsResultAccessor.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultInfo.h"
#include "RigMainGrid.h"
#include "RigResultAccessor.h"
#include "RigResultAccessorFactory.h"

#include "RimEclipseCase.h"
#include "RimEclipseResultDefinition.h"

#include "Riu3dSelectionManager.h"

#include <algorithm>
#include <optional>

using namespace rips;

#define NUM_CONCURRENT_CLIENT_TO_SERVER_STREAMS 10

//--------------------------------------------------------------------------------------------------
/// Abstract handler base class for streaming cell results to client
///
//--------------------------------------------------------------------------------------------------

class RiaCellResultsStateHandler
{
    using Status = grpc::Status;

public:
    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    RiaCellResultsStateHandler( bool clientStreamer = false )
        : m_eclipseCase( nullptr )
        , m_porosityModel( RiaDefines::PorosityModelType::MATRIX_MODEL )
        , m_streamedValueCount( 0u )
        , m_cellCount( 0u )
        , m_clientStreamer( clientStreamer )
    {
    }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    size_t totalValueCount() const { return m_cellCount; }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    size_t streamedValueCount() const { return m_streamedValueCount; }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    Status init( const PropertyRequest* request )
    {
        int caseId    = request->case_request().id();
        m_eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( caseId ) );

        if ( m_eclipseCase )
        {
            // This function will import grid geometry and result data. For this operation, only access to cell result
            // data is required.
            m_eclipseCase->ensureReservoirCaseIsOpen();
            auto caseData = m_eclipseCase->eclipseCaseData();
            if ( !caseData )
            {
                return grpc::Status( grpc::NOT_FOUND, "Eclipse case data not found" );
            }

            m_porosityModel   = static_cast<RiaDefines::PorosityModelType>( request->porosity_model() );
            auto   resultData = caseData->results( m_porosityModel );
            auto   resultType = static_cast<RiaDefines::ResultCatType>( request->property_type() );
            size_t timeStep   = static_cast<size_t>( request->time_step() );

            if ( !resultData )
            {
                return grpc::Status( grpc::NOT_FOUND, "No results for porosity model" );
            }

            m_resultAddress = RigEclipseResultAddress( resultType, QString::fromStdString( request->property_name() ) );

            auto dataType = ( request->data_type() == rips::PropertyDataType::INTEGER )
                                ? RiaDefines::ResultDataType::INTEGER
                                : RiaDefines::ResultDataType::FLOAT;
            m_resultAddress.setDataType( dataType );

            if ( !resultData->ensureKnownResultLoaded( m_resultAddress ) )
            {
                if ( !m_clientStreamer ) return grpc::Status( grpc::NOT_FOUND, "No such result" );

                if ( !RiaPropertyWriter::registerResult( *m_eclipseCase, m_porosityModel, m_resultAddress, 1 ) )
                {
                    return grpc::Status( grpc::NOT_FOUND, "Could not create the result" );
                }
            }

            if ( timeStep >= resultData->timeStepCount( m_resultAddress ) )
            {
                return grpc::Status( grpc::NOT_FOUND, "No such time step" );
            }

            if ( !initResultAccess( caseData, request->grid_index(), m_porosityModel, timeStep, m_resultAddress ) )
            {
                return grpc::Status( grpc::NOT_FOUND, "Could not open the result" );
            }

            // Equality on RigEclipseResultAddress ignores dataType, so an existing entry
            // keeps its original dataType. Patch it when overwriting from the client.
            if ( m_clientStreamer ) resultData->updateResultDataType( m_resultAddress, dataType );

            return grpc::Status::OK;
        }
        return grpc::Status( grpc::NOT_FOUND, "Couldn't find an Eclipse case matching the case Id" );
    }

    //--------------------------------------------------------------------------------------------------
    /// Client streamers need to be initialized with the encapsulated parameters
    //--------------------------------------------------------------------------------------------------
    Status init( const PropertyInputChunk* chunk )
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
    virtual Status assignStreamReply( PropertyChunk* reply ) { return endOfStreamStatus(); }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    static grpc::Status endOfStreamStatus()
    {
        return grpc::Status( grpc::OUT_OF_RANGE,
                             "We've reached the end. This is not an error but means transmission is finished" );
    }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    Status receiveStreamRequest( const PropertyInputChunk* request, ClientToServerStreamReply* reply )
    {
        if ( request->has_values() && m_writer )
        {
            const auto& values = request->values().values();
            if ( !values.empty() )
            {
                const size_t firstValueIdx = m_streamedValueCount;
                m_streamedValueCount += values.size();

                const size_t writtenCount = m_writer->write( values.data(), values.size() );

                if ( m_streamedValueCount > m_cellCount )
                {
                    return grpc::Status( grpc::OUT_OF_RANGE, "Attempting to write out of bounds" );
                }
                reply->set_accepted_value_count( static_cast<int64_t>( firstValueIdx + writtenCount ) );
                return Status::OK;
            }
        }
        return Status::OK;
    }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    void finish()
    {
        if ( m_writer ) m_writer->finish();
    }

protected:
    //--------------------------------------------------------------------------------------------------
    /// Streams the next package of values from a reader positioned in a frame
    //--------------------------------------------------------------------------------------------------
    template <typename Reader>
    Status streamFromReader( Reader& reader, PropertyChunk* reply )
    {
        const size_t packageSize = RiaGrpcHelper::numberOfDataUnitsInPackage( sizeof( double ) );
        m_buffer.resize( packageSize );

        size_t count = reader.read( m_buffer.data(), packageSize );
        if ( count == 0u && m_streamedValueCount < m_cellCount )
        {
            // A frame without data is streamed as zeros, to deliver the announced number of values
            count = std::min( packageSize, m_cellCount - m_streamedValueCount );
            std::fill( m_buffer.begin(), m_buffer.begin() + count, 0.0 );
        }
        if ( count == 0u ) return endOfStreamStatus();

        reply->mutable_values()->Reserve( (int)count );
        for ( size_t i = 0; i < count; ++i )
        {
            reply->add_values( m_buffer[i] );
        }
        m_streamedValueCount += count;

        return grpc::Status::OK;
    }

    virtual bool initResultAccess( RigEclipseCaseData*           caseData,
                                   size_t                        gridIndex,
                                   RiaDefines::PorosityModelType porosityModel,
                                   size_t                        timeStepIndex,
                                   RigEclipseResultAddress       resVarAddr ) = 0;

protected:
    RimEclipseCase*                  m_eclipseCase;
    RiaDefines::PorosityModelType    m_porosityModel;
    size_t                           m_streamedValueCount;
    size_t                           m_cellCount;
    bool                             m_clientStreamer;
    RigEclipseResultAddress          m_resultAddress;
    std::vector<double>              m_buffer;
    std::optional<RiaPropertyWriter> m_writer;
};

class RiaActiveCellResultsStateHandler : public RiaCellResultsStateHandler
{
public:
    RiaActiveCellResultsStateHandler( bool clientStreamer = false )
        : RiaCellResultsStateHandler( clientStreamer )
    {
    }

    grpc::Status assignStreamReply( PropertyChunk* reply ) override
    {
        if ( !m_reader ) return endOfStreamStatus();

        return streamFromReader( *m_reader, reply );
    }

protected:
    bool initResultAccess( RigEclipseCaseData*           caseData,
                           size_t                        gridIndex,
                           RiaDefines::PorosityModelType porosityModel,
                           size_t                        timeStepIndex,
                           RigEclipseResultAddress       resVarAddr ) override
    {
        if ( m_clientStreamer )
        {
            m_writer = RiaPropertyWriter::openActiveCells( *m_eclipseCase, porosityModel, resVarAddr, 0.0 );
            if ( m_writer && m_writer->beginFrame( timeStepIndex ) )
            {
                m_cellCount = m_writer->valueCount();
                return true;
            }

            m_writer.reset();
            m_cellCount = 0;
            return false;
        }

        // Reading must not modify the stored result. Cells without a value are reported as zero.
        m_reader = RiaActiveCellPropertyReader::open( caseData->results( porosityModel ),
                                                      caseData->activeCellInfo( porosityModel ),
                                                      resVarAddr,
                                                      0.0 );
        if ( m_reader && m_reader->beginFrame( timeStepIndex ) )
        {
            m_cellCount = m_reader->valueCount();
            return true;
        }

        m_reader.reset();
        m_cellCount = 0;
        return false;
    }

private:
    std::optional<RiaActiveCellPropertyReader> m_reader;
};

class RiaSelectedCellResultsStateHandler : public RiaCellResultsStateHandler
{
public:
    RiaSelectedCellResultsStateHandler( bool clientStreamer = false )
        : RiaCellResultsStateHandler( clientStreamer )
    {
    }

    grpc::Status assignStreamReply( PropertyChunk* reply ) override
    {
        if ( !m_reader ) return endOfStreamStatus();

        return streamFromReader( *m_reader, reply );
    }

protected:
    bool initResultAccess( RigEclipseCaseData*           caseData,
                           size_t                        gridIndex,
                           RiaDefines::PorosityModelType porosityModel,
                           size_t                        timeStepIndex,
                           RigEclipseResultAddress       resVarAddr ) override
    {
        // Only eclipse cases are currently supported. Cells without a value are reported as zero.
        m_reader = RiaGridPropertyReader::openForCells( caseData,
                                                        RiaSelectedCellTools::eclipseCells( caseData->ownerCase() ),
                                                        porosityModel,
                                                        resVarAddr,
                                                        0.0 );
        if ( m_reader && m_reader->beginFrame( timeStepIndex ) )
        {
            m_cellCount = m_reader->valueCount();
            return true;
        }

        m_reader.reset();
        m_cellCount = 0;
        return false;
    }

private:
    std::optional<RiaGridPropertyReader> m_reader;
};

class RiaGridCellResultsStateHandler : public RiaCellResultsStateHandler
{
public:
    RiaGridCellResultsStateHandler( bool clientStreamer = false )
        : RiaCellResultsStateHandler( clientStreamer )
    {
    }

    grpc::Status assignStreamReply( PropertyChunk* reply ) override
    {
        if ( !m_reader ) return endOfStreamStatus();

        return streamFromReader( *m_reader, reply );
    }

protected:
    bool initResultAccess( RigEclipseCaseData*           caseData,
                           size_t                        gridIndex,
                           RiaDefines::PorosityModelType porosityModel,
                           size_t                        timeStepIndex,
                           RigEclipseResultAddress       resVarAddr ) override
    {
        if ( m_clientStreamer )
        {
            m_writer = RiaPropertyWriter::openGrid( *m_eclipseCase, gridIndex, porosityModel, resVarAddr, 0.0 );
            if ( m_writer && m_writer->beginFrame( timeStepIndex ) )
            {
                m_cellCount = m_writer->valueCount();
                return true;
            }

            m_writer.reset();
            m_cellCount = 0;
            return false;
        }

        // Cells without a value are reported as inf, but a frame without data is reported as zeros. The accessor
        // type tells them apart, as combined results have no frames of their own.
        std::optional<double> infinityReplacement;
        if ( gridIndex < caseData->gridCount() )
        {
            auto accessor = RigResultAccessorFactory::createFromResultAddress( caseData,
                                                                               gridIndex,
                                                                               porosityModel,
                                                                               timeStepIndex,
                                                                               resVarAddr );
            if ( dynamic_cast<const RigHugeValResultAccessor*>( accessor.p() ) ) infinityReplacement = 0.0;
        }

        // Reading must not modify the stored result
        m_reader = RiaGridPropertyReader::open( caseData, gridIndex, porosityModel, resVarAddr, infinityReplacement );
        if ( m_reader && m_reader->beginFrame( timeStepIndex ) )
        {
            m_cellCount = m_reader->valueCount();
            return true;
        }

        m_reader.reset();
        m_cellCount = 0;
        return false;
    }

private:
    std::optional<RiaGridPropertyReader> m_reader;
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcPropertiesService::GetAvailableProperties( grpc::ServerContext*              context,
                                                               const AvailablePropertiesRequest* request,
                                                               AvailableProperties*              reply )
{
    int             caseId      = request->case_request().id();
    RimEclipseCase* eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( caseId ) );
    if ( eclipseCase )
    {
        // This function will import grid geometry and result data. For this operation, only access to cell result
        // data is required.
        eclipseCase->ensureReservoirCaseIsOpen();
        auto caseData = eclipseCase->eclipseCaseData();
        if ( !caseData )
        {
            return grpc::Status( grpc::NOT_FOUND, "Eclipse case data not found" );
        }

        auto        porosityModel = static_cast<RiaDefines::PorosityModelType>( request->porosity_model() );
        auto        resultData    = caseData->results( porosityModel );
        auto        resultType    = static_cast<RiaDefines::ResultCatType>( request->property_type() );
        QStringList resultNames   = RiaPropertyCatalog::names( resultData, resultType );
        if ( !resultNames.empty() )
        {
            for ( QString resultName : resultNames )
            {
                reply->add_property_names( resultName.toStdString() );
            }
            return grpc::Status::OK;
        }
        return grpc::Status( grpc::NOT_FOUND, "Could not find any results matching result type" );
    }
    return grpc::Status( grpc::NOT_FOUND, "No such case" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcPropertiesService::GetActiveCellProperty( grpc::ServerContext*              context,
                                                              const PropertyRequest*            request,
                                                              PropertyChunk*                    reply,
                                                              RiaActiveCellResultsStateHandler* stateHandler )
{
    return stateHandler->assignStreamReply( reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcPropertiesService::GetSelectedCellProperty( grpc::ServerContext*                context,
                                                                const PropertyRequest*              request,
                                                                PropertyChunk*                      reply,
                                                                RiaSelectedCellResultsStateHandler* stateHandler )
{
    return stateHandler->assignStreamReply( reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcPropertiesService::GetGridProperty( grpc::ServerContext*            context,
                                                        const rips::PropertyRequest*    request,
                                                        rips::PropertyChunk*            reply,
                                                        RiaGridCellResultsStateHandler* stateHandler )
{
    return stateHandler->assignStreamReply( reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcPropertiesService::SetActiveCellProperty( grpc::ServerContext*              context,
                                                              const rips::PropertyInputChunk*   request,
                                                              rips::ClientToServerStreamReply*  reply,
                                                              RiaActiveCellResultsStateHandler* stateHandler )
{
    return stateHandler->receiveStreamRequest( request, reply );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcPropertiesService::SetGridProperty( grpc::ServerContext*             context,
                                                        const rips::PropertyInputChunk*  request,
                                                        rips::ClientToServerStreamReply* reply,
                                                        RiaGridCellResultsStateHandler*  stateHandler )
{
    return stateHandler->receiveStreamRequest( request, reply );
}
//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaGrpcCallbackInterface*> RiaGrpcPropertiesService::createCallbacks()
{
    using Self = RiaGrpcPropertiesService;

    std::vector<RiaGrpcCallbackInterface*> callbacks;
    callbacks =
        { new RiaGrpcUnaryCallback<Self, AvailablePropertiesRequest, AvailableProperties>( this,
                                                                                           &Self::GetAvailableProperties,
                                                                                           &Self::RequestGetAvailableProperties ),
          new RiaGrpcClientToServerStreamCallback<Self,
                                                  PropertyInputChunk,
                                                  ClientToServerStreamReply,
                                                  RiaActiveCellResultsStateHandler>( this,
                                                                                     &Self::SetActiveCellProperty,
                                                                                     &Self::RequestSetActiveCellProperty,
                                                                                     new RiaActiveCellResultsStateHandler(
                                                                                         true ) ),
          new RiaGrpcClientToServerStreamCallback<Self,
                                                  PropertyInputChunk,
                                                  ClientToServerStreamReply,
                                                  RiaGridCellResultsStateHandler>( this,
                                                                                   &Self::SetGridProperty,
                                                                                   &Self::RequestSetGridProperty,
                                                                                   new RiaGridCellResultsStateHandler(
                                                                                       true ) ) };

    for ( int i = 0; i < NUM_CONCURRENT_CLIENT_TO_SERVER_STREAMS; ++i )
    {
        callbacks.push_back(
            new RiaGrpcServerToClientStreamCallback<Self,
                                                    PropertyRequest,
                                                    PropertyChunk,
                                                    RiaActiveCellResultsStateHandler>( this,
                                                                                       &Self::GetActiveCellProperty,
                                                                                       &Self::RequestGetActiveCellProperty,
                                                                                       new RiaActiveCellResultsStateHandler ) );
        callbacks.push_back(
            new RiaGrpcServerToClientStreamCallback<Self,
                                                    PropertyRequest,
                                                    PropertyChunk,
                                                    RiaGridCellResultsStateHandler>( this,
                                                                                     &Self::GetGridProperty,
                                                                                     &Self::RequestGetGridProperty,
                                                                                     new RiaGridCellResultsStateHandler ) );

        callbacks.push_back(
            new RiaGrpcServerToClientStreamCallback<Self,
                                                    PropertyRequest,
                                                    PropertyChunk,
                                                    RiaSelectedCellResultsStateHandler>( this,
                                                                                         &Self::GetSelectedCellProperty,
                                                                                         &Self::RequestGetSelectedCellProperty,
                                                                                         new RiaSelectedCellResultsStateHandler ) );
    }
    return callbacks;
}

static bool RiaGrpcPropertiesService_init = RiaGrpcServiceFactory::instance()->registerCreator<RiaGrpcPropertiesService>(
    typeid( RiaGrpcPropertiesService ).hash_code() );
