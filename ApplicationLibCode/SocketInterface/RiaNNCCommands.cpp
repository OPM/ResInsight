/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2017 Statoil ASA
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

#include "RiaSocketCommand.h"

#include "RiaNNCTools.h"
#include "RiaPreferences.h"
#include "RiaSocketDataTransfer.h"
#include "RiaSocketServer.h"
#include "RiaSocketTools.h"

#include "RigEclipseCaseData.h"
#include "RigNNCData.h"

#include "RimEclipseCase.h"

#include "cafAssert.h"

#include <QTcpSocket>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetNNCConnections : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetNNCConnections" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );
        // Write data back to octave: columnCount, GridNr I J K GridNr I J K
        if ( !( rimCase && RiaNNCTools::hasConnectionData( rimCase->eclipseCaseData() ) ) )
        {
            // No data available
            socketStream << (quint64)0;
            return true;
        }

        RigEclipseCaseData& caseData = *rimCase->eclipseCaseData();

        const size_t connectionCount = RiaNNCTools::connectionCount( caseData );
        socketStream << (quint64)connectionCount;

        for ( size_t i = 0; i < connectionCount; ++i )
        {
            const RiaNNCConnection connection = RiaNNCTools::connection( caseData, i );

            sendCellInfo( socketStream, connection.cell1 );
            sendCellInfo( socketStream, connection.cell2 );
        }

        return true;
    }

    static void sendCellInfo( QDataStream& socketStream, const RiaNNCCell& cell )
    {
        socketStream << (qint32)cell.gridIndex;
        socketStream << (qint32)( cell.i + 1 ) << (qint32)( cell.j + 1 ) << (qint32)( cell.k + 1 );
    }
};

static bool RiaGetNNCConnections_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetNNCConnections>( RiaGetNNCConnections::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetDynamicNNCValues : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetDynamicNNCValues" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );
        // Write data back to octave: connectionCount, timeStepCount, property values
        if ( !( rimCase && RiaNNCTools::hasConnectionData( rimCase->eclipseCaseData() ) ) )
        {
            // No data available
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        QString propertyName = args[2];

        RigEclipseCaseData&                     caseData  = *rimCase->eclipseCaseData();
        const std::vector<std::vector<double>>* nncValues = RiaNNCTools::dynamicValues( caseData, propertyName );

        if ( nncValues == nullptr )
        {
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        std::vector<size_t> requestedTimeSteps;
        if ( args.size() > 3 )
        {
            bool timeStepReadError = false;
            for ( int argIdx = 3; argIdx < args.size(); ++argIdx )
            {
                bool conversionOk = false;
                int  tsIdx        = args[argIdx].toInt( &conversionOk );

                if ( conversionOk )
                {
                    requestedTimeSteps.push_back( tsIdx );
                }
                else
                {
                    timeStepReadError = true;
                }
            }

            if ( timeStepReadError )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetDynamicNNCValues : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested time steps." ) );
            }
        }
        else
        {
            for ( size_t timeStep = 0; timeStep < nncValues->size(); ++timeStep )
            {
                requestedTimeSteps.push_back( timeStep );
            }
        }

        // then the connection count and time step count.
        for ( size_t timeStep : requestedTimeSteps )
        {
            if ( timeStep >= nncValues->size() )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetDynamicNNCValues : \n" ) +
                                          RiaSocketServer::tr( "Requested time step %1 is out of range." ).arg( timeStep ) );
                socketStream << (quint64)0 << (quint64)0;
                return true;
            }
        }

        size_t connectionCount = RiaNNCTools::connectionCount( caseData );
        size_t timeStepCount   = requestedTimeSteps.size();

        for ( size_t timeStep : requestedTimeSteps )
        {
            if ( nncValues->at( timeStep ).size() != connectionCount )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetDynamicNNCValues : \n" ) +
                                          RiaSocketServer::tr( "Time step %1 does not have values for all connections." ).arg( timeStep ) );
                socketStream << (quint64)0 << (quint64)0;
                return true;
            }
        }

        socketStream << (quint64)connectionCount;
        socketStream << (quint64)timeStepCount;

        for ( size_t timeStep : requestedTimeSteps )
        {
            const std::vector<double>& timeStepValues = nncValues->at( timeStep );
            RiaSocketTools::writeBlockData( server,
                                            server->currentClient(),
                                            (const char*)timeStepValues.data(),
                                            sizeof( double ) * timeStepValues.size() );
        }

        return true;
    }
};

static bool RiaGetDynamicNNCValues_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetDynamicNNCValues>( RiaGetDynamicNNCValues::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetStaticNNCValues : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetStaticNNCValues" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase      = RiaSocketTools::findCaseFromArgs( server, args );
        QString         propertyName = args[2];

        // Write data back to octave: connectionCount, property values
        if ( !( rimCase && RiaNNCTools::hasConnectionData( rimCase->eclipseCaseData() ) ) )
        {
            // No data available
            socketStream << (quint64)0;
            return true;
        }

        RigEclipseCaseData&        caseData  = *rimCase->eclipseCaseData();
        const std::vector<double>* nncValues = RiaNNCTools::values( caseData, RigNNCData::NNCResultType::NNC_STATIC, propertyName, 0 );

        if ( nncValues == nullptr )
        {
            socketStream << (quint64)0;
            return true;
        }

        // connection count
        size_t connectionCount = RiaNNCTools::connectionCount( caseData );
        socketStream << (quint64)connectionCount;

        RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)nncValues->data(), sizeof( double ) * nncValues->size() );

        return true;
    }
};

static bool RiaGetStaticNNCValues_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetStaticNNCValues>( RiaGetStaticNNCValues::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetNNCPropertyNames : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetNNCPropertyNames" ); }

    static QString typeName( RigNNCData::NNCResultType type )
    {
        switch ( type )
        {
            case RigNNCData::NNCResultType::NNC_DYNAMIC:
                return "DynamicNative";
            case RigNNCData::NNCResultType::NNC_STATIC:
                return "StaticNative";
            case RigNNCData::NNCResultType::NNC_GENERATED:
                return "Generated";
        }
        return {};
    }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );

        if ( !( rimCase && RiaNNCTools::hasConnectionData( rimCase->eclipseCaseData() ) ) )
        {
            // No data available
            socketStream << (quint64)0;
            return true;
        }

        const std::vector<RiaNNCProperty> properties = RiaNNCTools::properties( *rimCase->eclipseCaseData() );

        std::vector<QString> propertyTypes;
        std::vector<QString> propertyNames;

        for ( const RiaNNCProperty& property : properties )
        {
            propertyNames.push_back( property.name );
            propertyTypes.push_back( typeName( property.type ) );
        }

        qint64 byteCount = 0;

        for ( size_t ptIdx = 0; ptIdx < propertyNames.size(); ++ptIdx )
        {
            byteCount += propertyNames[ptIdx].size() * sizeof( QChar );
            byteCount += propertyTypes[ptIdx].size() * sizeof( QChar );
        }

        // Byte count
        socketStream << byteCount;

        // Parameter count
        socketStream << (quint64)propertyNames.size();

        for ( size_t ptIdx = 0; ptIdx < propertyNames.size(); ++ptIdx )
        {
            socketStream << propertyNames[ptIdx];
            socketStream << propertyTypes[ptIdx];
        }

        return true;
    }
};

static bool RiaGetNNCPropertyNames_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetNNCPropertyNames>( RiaGetNNCPropertyNames::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaSetNNCProperty : public RiaSocketCommand
{
public:
    RiaSetNNCProperty()
        : m_currentReservoir( nullptr )
        , m_timeStepCountToRead( 0 )
        , m_bytesPerTimeStepToRead( 0 )
        , m_currentTimeStepNumberToRead( 0 )
        , m_invalidConnectionCountDetected( false )
        , m_porosityModelEnum( RiaDefines::PorosityModelType::MATRIX_MODEL )
    {
    }

    static QString commandName() { return QString( "SetNNCProperty" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );

        QString propertyName = args[2];

        // Find the requested data, or create a set if we are setting data and it is not found
        if ( !( rimCase && rimCase->eclipseCaseData() && rimCase->eclipseCaseData()->mainGrid() ) )
        {
            QString caseId = args[1];
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find case with id %1" ).arg( caseId ) );
            return true;
        }

        // If we have not read the header and there are data enough: Read it.
        // Do nothing if we have not enough data
        if ( m_timeStepCountToRead == 0 || m_bytesPerTimeStepToRead == 0 )
        {
            if ( server->currentClient()->bytesAvailable() < (int)sizeof( quint64 ) * 2 ) return true;

            socketStream >> m_timeStepCountToRead;
            socketStream >> m_bytesPerTimeStepToRead;
        }

        if ( !RiaNNCTools::registerGeneratedProperty( *rimCase, m_porosityModelEnum, propertyName ) )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "Could not create the property \"%1\". Native NNC properties can not be overwritten." ).arg( propertyName ) );
            return true;
        }

        // Create a list of all the requested time steps
        m_requestedTimesteps.clear();

        if ( args.size() <= 4 )
        {
            // Select all
            for ( size_t tsIdx = 0; tsIdx < m_timeStepCountToRead; ++tsIdx )
            {
                m_requestedTimesteps.push_back( tsIdx );
            }
        }
        else
        {
            bool timeStepReadError = false;
            for ( int argIdx = 4; argIdx < args.size(); ++argIdx )
            {
                bool conversionOk = false;
                int  tsIdx        = args[argIdx].toInt( &conversionOk );

                if ( conversionOk && tsIdx >= 0 )
                {
                    m_requestedTimesteps.push_back( tsIdx );
                }
                else
                {
                    timeStepReadError = true;
                }
            }

            if ( timeStepReadError )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riSetNNCProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested time steps." ) );
            }
        }

        if ( m_requestedTimesteps.empty() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "No time steps specified" ) );

            return true;
        }

        m_currentReservoir    = rimCase;
        m_currentPropertyName = propertyName;

        if ( server->currentClient()->bytesAvailable() )
        {
            return interpretMore( server, server->currentClient() );
        }

        return false;
    }

    bool interpretMore( RiaSocketServer* server, QTcpSocket* currentClient ) override
    {
        if ( m_invalidConnectionCountDetected ) return true;

        // If nothing should be read, or we already have read everything, do nothing
        if ( ( m_timeStepCountToRead == 0 ) || ( m_currentTimeStepNumberToRead >= m_timeStepCountToRead ) ) return true;

        if ( !currentClient->bytesAvailable() ) return false;

        if ( m_timeStepCountToRead != m_requestedTimesteps.size() )
        {
            CAF_ASSERT( false );
        }

        // Check if a complete timestep is available, return and whait for readyRead() if not
        if ( currentClient->bytesAvailable() < (int)m_bytesPerTimeStepToRead ) return false;

        RigEclipseCaseData& caseData = *m_currentReservoir->eclipseCaseData();

        size_t connectionCountFromOctave = m_bytesPerTimeStepToRead / sizeof( double );
        size_t connectionCount           = RiaNNCTools::connectionCount( caseData );

        if ( connectionCountFromOctave != connectionCount )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "The number of connections in the data coming from octave "
                                     "does not match the case: '%1'\n" )
                    .arg( m_currentReservoir->caseUserDescription() ) +
                RiaSocketServer::tr( "   Octave: %1\n" ).arg( connectionCountFromOctave ) +
                RiaSocketServer::tr( "  %1: Connection count: %2" ).arg( m_currentReservoir->caseUserDescription() ).arg( connectionCount ) );

            m_invalidConnectionCountDetected = true;
            currentClient->abort();

            return true;
        }

        QDataStream socketStream( currentClient );
        socketStream.setVersion( riOctavePlugin::qtDataStreamVersion );

        // Read available complete time step data
        while ( ( currentClient->bytesAvailable() >= (int)m_bytesPerTimeStepToRead ) &&
                ( m_currentTimeStepNumberToRead < m_timeStepCountToRead ) )
        {
            double* internalMatrixData =
                RiaNNCTools::generatedValuesForWriting( caseData, m_currentPropertyName, m_requestedTimesteps[m_currentTimeStepNumberToRead] )
                    ->data();

            QStringList errorMessages;
            if ( !RiaSocketDataTransfer::readBlockDataFromSocket( currentClient, (char*)( internalMatrixData ), m_bytesPerTimeStepToRead, errorMessages ) )
            {
                for ( int i = 0; i < errorMessages.size(); i++ )
                {
                    server->showErrorMessage( errorMessages[i] );
                }

                currentClient->abort();
                return true;
            }
            ++m_currentTimeStepNumberToRead;
        }

        // If we have read all the data, refresh the views

        if ( m_currentTimeStepNumberToRead == m_timeStepCountToRead )
        {
            RiaNNCTools::completeWriting( *m_currentReservoir, m_currentPropertyName );

            return true;
        }

        return false;
    }

private:
    RimEclipseCase*               m_currentReservoir;
    QString                       m_currentPropertyName;
    std::vector<size_t>           m_requestedTimesteps;
    RiaDefines::PorosityModelType m_porosityModelEnum;

    quint64 m_timeStepCountToRead;
    quint64 m_bytesPerTimeStepToRead;
    size_t  m_currentTimeStepNumberToRead;

    bool m_invalidConnectionCountDetected;
};

static bool RiaSetNNCProperty_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaSetNNCProperty>( RiaSetNNCProperty::commandName() );
