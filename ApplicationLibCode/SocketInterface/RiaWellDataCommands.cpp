/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2011-     Statoil ASA
//  Copyright (C) 2013-     Ceetron Solutions AS
//  Copyright (C) 2011-2012 Ceetron AS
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

#include "RiaSimWellInfo.h"
#include "RiaSocketCommand.h"
#include "RiaSocketServer.h"
#include "RiaSocketTools.h"

#include "RigEclipseCaseData.h"
#include "RigGridBase.h"
#include "Well/RigSimWellData.h"
#include "Well/RigWellResultFrame.h"
#include "Well/RigWellResultPoint.h"

#include "RimEclipseCase.h"

#include "cvfCollection.h"

#include <QTcpSocket>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetWellNames : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetWellNames" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int             caseId  = args[1].toInt();
        RimEclipseCase* rimCase = server->findReservoir( caseId );
        if ( !rimCase )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the case with ID : \"%1\"" ).arg( caseId ) );

            return true;
        }

        std::vector<QString> wellNames;
        if ( rimCase->eclipseCaseData() )
        {
            wellNames = RiaSimWellInfo::wellNames( *rimCase->eclipseCaseData() );
        }

        quint64 byteCount = sizeof( quint64 );
        quint64 wellCount = wellNames.size();

        for ( size_t wIdx = 0; wIdx < wellCount; wIdx++ )
        {
            byteCount += wellNames[wIdx].size() * sizeof( QChar );
        }

        socketStream << byteCount;
        socketStream << wellCount;

        for ( size_t wIdx = 0; wIdx < wellCount; wIdx++ )
        {
            socketStream << wellNames[wIdx];
        }

        return true;
    }
};

static bool RiaGetWellNames_init = RiaSocketCommandFactory::instance()->registerCreator<RiaGetWellNames>( RiaGetWellNames::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetWellStatus : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetWellStatus" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int     caseId   = args[1].toInt();
        QString wellName = args[2];

        RimEclipseCase* rimCase = server->findReservoir( caseId );
        if ( !rimCase )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the case with ID : \"%1\"" ).arg( caseId ) );

            return true;
        }

        // Create a list of all the requested time steps

        std::vector<size_t> requestedTimesteps;
        // First find the well result for the correct well

        cvf::ref<RigSimWellData> currentWellResult;
        if ( rimCase->eclipseCaseData() )
        {
            currentWellResult = RiaSimWellInfo::findWell( *rimCase->eclipseCaseData(), wellName );
        }

        if ( currentWellResult.isNull() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the well with name : \"%1\"" ).arg( wellName ) );

            return true;
        }

        if ( args.size() <= 3 )
        {
            // Select all timesteps.

            for ( size_t tsIdx = 0; tsIdx < currentWellResult->m_resultTimeStepIndexToWellTimeStepIndex.size(); ++tsIdx )
            {
                requestedTimesteps.push_back( tsIdx );
            }
        }
        else
        {
            bool timeStepReadError = false;
            for ( int argIdx = 3; argIdx < args.size(); ++argIdx )
            {
                bool conversionOk = false;
                int  tsIdx        = args[argIdx].toInt( &conversionOk );

                if ( conversionOk )
                {
                    requestedTimesteps.push_back( tsIdx );
                }
                else
                {
                    timeStepReadError = true;
                }
            }

            if ( timeStepReadError )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetGridProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested timesteps." ) );
            }
        }

        std::vector<QString> wellTypes;
        std::vector<qint32>  wellStatuses;

        for ( size_t tsIdx = 0; tsIdx < requestedTimesteps.size(); ++tsIdx )
        {
            // The status is looked up by the position in the request, not by the requested time step
            const RiaSimWellStatus status = RiaSimWellInfo::status( *currentWellResult, tsIdx );

            wellTypes.push_back( status.type );
            wellStatuses.push_back( status.isOpen ? 1 : 0 );
        }

        quint64 byteCount     = sizeof( quint64 );
        quint64 timeStepCount = wellTypes.size();

        for ( size_t tsIdx = 0; tsIdx < timeStepCount; tsIdx++ )
        {
            byteCount += wellTypes[tsIdx].size() * sizeof( QChar );
            byteCount += sizeof( qint32 );
        }

        socketStream << byteCount;
        socketStream << timeStepCount;

        for ( size_t tsIdx = 0; tsIdx < timeStepCount; tsIdx++ )
        {
            socketStream << wellTypes[tsIdx];
            socketStream << wellStatuses[tsIdx];
        }

        return true;
    }
};

static bool RiaGetWellStatus_init = RiaSocketCommandFactory::instance()->registerCreator<RiaGetWellStatus>( RiaGetWellStatus::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetWellCells : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetWellCells" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int     caseId      = args[1].toInt();
        QString wellName    = args[2];
        size_t  timeStepIdx = args[3].toInt() - 1; // Interpret timeStepIdx from octave as 1-based

        RimEclipseCase* rimCase = server->findReservoir( caseId );
        if ( !rimCase )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the case with ID : \"%1\"" ).arg( caseId ) );

            socketStream << (quint64)0;
            return true;
        }

        cvf::ref<RigSimWellData> currentWellResult;
        if ( rimCase->eclipseCaseData() )
        {
            currentWellResult = RiaSimWellInfo::findWell( *rimCase->eclipseCaseData(), wellName );
        }

        if ( currentWellResult.isNull() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the well with name : \"%1\"" ).arg( wellName ) );

            socketStream << (quint64)0;
            return true;
        }

        if ( !currentWellResult->hasWellResult( timeStepIdx ) )
        {
            socketStream << (quint64)0;
            return true;
        }

        const std::vector<RiaSimWellCell> wellCells = RiaSimWellInfo::cells( *rimCase->eclipseCaseData(), *currentWellResult, timeStepIdx );

        quint64 byteCount = sizeof( quint64 );
        quint64 cellCount = wellCells.size();

        byteCount += cellCount * ( 7 * sizeof( qint32 ) );

        socketStream << byteCount;
        socketStream << cellCount;

        for ( const RiaSimWellCell& cell : wellCells )
        {
            socketStream << static_cast<qint32>( cell.i + 1 ); // NB: 1-based index in Octave
            socketStream << static_cast<qint32>( cell.j + 1 );
            socketStream << static_cast<qint32>( cell.k + 1 );
            socketStream << static_cast<qint32>( cell.gridIndex );
            socketStream << static_cast<qint32>( cell.isOpen ? 1 : 0 );
            socketStream << static_cast<qint32>( cell.branchId );
            socketStream << static_cast<qint32>( cell.segmentId );
        }

        return true;
    }
};

static bool RiaGetWellCells_init = RiaSocketCommandFactory::instance()->registerCreator<RiaGetWellCells>( RiaGetWellCells::commandName() );
