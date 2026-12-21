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

#include "RiaActiveCellPropertyReader.h"
#include "RiaGridPropertyReader.h"
#include "RiaPropertyCatalog.h"
#include "RiaPropertyWriter.h"
#include "RiaSelectedCellTools.h"
#include "RiaSocketCommand.h"
#include "RiaSocketDataTransfer.h"
#include "RiaSocketServer.h"
#include "RiaSocketTools.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"

#include "RimEclipseCase.h"

#include "Riu3dSelectionManager.h"
#include "RiuMainWindow.h"
#include "RiuProcessMonitor.h"

#include "cafAssert.h"

#include <optional>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Sends one frame as exactly valueCount() values. Values the reader can not provide are sent as
/// missingValue, as the client expects the size announced in the header.
//--------------------------------------------------------------------------------------------------
bool writeGridFrame( RiaSocketServer* server, RiaGridPropertyReader& reader, size_t frameIndex, double missingValue )
{
    const size_t        blockValueCount = RiaSocketDataTransfer::maximumValueCountInBlock();
    std::vector<double> values( blockValueCount );
    size_t              valueIndex      = 0;
    size_t              frameValueCount = 0;

    const auto flush = [&]() -> bool
    {
        const bool ok =
            RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)values.data(), valueIndex * sizeof( double ) );
        valueIndex = 0;
        return ok;
    };

    if ( reader.beginFrame( frameIndex ) )
    {
        size_t readCount = 0;
        while ( ( readCount = reader.read( values.data() + valueIndex, blockValueCount - valueIndex ) ) > 0 )
        {
            valueIndex += readCount;
            frameValueCount += readCount;
            if ( valueIndex >= blockValueCount && !flush() ) return false;
        }
    }

    for ( ; frameValueCount < reader.valueCount(); frameValueCount++ )
    {
        values[valueIndex++] = missingValue;
        if ( valueIndex >= blockValueCount && !flush() ) return false;
    }

    return flush();
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetActiveCellProperty : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetActiveCellProperty" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );

        QString propertyName      = args[2];
        QString porosityModelName = args[3];

        RiaDefines::PorosityModelType porosityModelEnum = RiaDefines::PorosityModelType::MATRIX_MODEL;
        if ( porosityModelName == "Fracture" )
        {
            porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        // Find the requested data

        std::optional<RiaActiveCellPropertyReader> reader;

        if ( rimCase && rimCase->eclipseCaseData() )
        {
            reader = RiaActiveCellPropertyReader::open( rimCase->results( porosityModelEnum ),
                                                        rimCase->eclipseCaseData()->activeCellInfo( porosityModelEnum ),
                                                        RigEclipseResultAddress( propertyName ),
                                                        HUGE_VAL );
        }

        // Write data back : timeStepCount, bytesPrTimestep, dataForTimestep0 ... dataForTimestepN

        if ( !reader )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "Could not find the %1 model property named: \"%2\"" ).arg( porosityModelName ).arg( propertyName ) );

            // No data available
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        // Create a list of all the requested timesteps

        std::vector<size_t> requestedTimesteps;
        bool                invalidTimeStep = false;

        if ( args.size() <= 4 )
        {
            // Select all
            for ( size_t tsIdx = 0; tsIdx < reader->frameCount(); ++tsIdx )
            {
                requestedTimesteps.push_back( tsIdx );
            }
        }
        else
        {
            bool timeStepReadError = false;
            for ( int argIdx = 4; argIdx < args.size(); ++argIdx )
            {
                bool conversionOk = false;
                int  tsIdx        = args[argIdx].toInt( &conversionOk );

                if ( !conversionOk )
                {
                    timeStepReadError = true;
                }
                else if ( tsIdx < 0 || static_cast<size_t>( tsIdx ) >= reader->frameCount() )
                {
                    invalidTimeStep = true;
                }
                else
                {
                    requestedTimesteps.push_back( static_cast<size_t>( tsIdx ) );
                }
            }

            if ( timeStepReadError )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetActiveCellProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested timesteps." ) );
            }
        }

        // The whole selection is validated before the header is written, to never promise frames that can not be sent
        if ( invalidTimeStep )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetActiveCellProperty : \n" ) +
                                      RiaSocketServer::tr( "A requested timestep does not exist." ) );

            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        // First write timestep count, then the byte-size of the result values in one timestep
        socketStream << (quint64)requestedTimesteps.size();
        socketStream << (quint64)( reader->valueCount() * sizeof( double ) );

        // Then write the data.
        const size_t        blockValueCount = RiaSocketDataTransfer::maximumValueCountInBlock();
        std::vector<double> values( blockValueCount );
        size_t              valueIndex = 0;

        for ( size_t frameIdx : requestedTimesteps )
        {
            reader->beginFrame( frameIdx );

            size_t readCount = 0;
            while ( ( readCount = reader->read( values.data() + valueIndex, blockValueCount - valueIndex ) ) > 0 )
            {
                valueIndex += readCount;
                if ( valueIndex >= blockValueCount )
                {
                    if ( !RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)values.data(), valueIndex * sizeof( double ) ) )
                    {
                        return false;
                    }

                    valueIndex = 0;
                }
            }
        }

        // Write remaining data
        if ( !RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)values.data(), valueIndex * sizeof( double ) ) )
        {
            return false;
        }

        return true;
    }
};

static bool RiaGetActiveCellProperty_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetActiveCellProperty>( RiaGetActiveCellProperty::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetGridProperty : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetGridProperty" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int     caseId            = args[1].toInt();
        int     gridIdx           = args[2].toInt();
        QString propertyName      = args[3];
        QString porosityModelName = args[4];

        RimEclipseCase* rimCase = server->findReservoir( caseId );
        if ( !rimCase || !rimCase->eclipseCaseData() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the case with ID: \"%1\"" ).arg( caseId ) );

            // No data available
            socketStream << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0;
            return true;
        }

        RiaDefines::PorosityModelType porosityModelEnum = RiaDefines::PorosityModelType::MATRIX_MODEL;
        if ( porosityModelName == "Fracture" )
        {
            porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        std::optional<RiaGridPropertyReader> reader;

        if ( gridIdx < 0 || rimCase->eclipseCaseData()->gridCount() <= (size_t)gridIdx )
        {
            server->showErrorMessage( "ResInsight SocketServer: riGetGridProperty : \n"
                                      "The gridIndex \"" +
                                      QString::number( gridIdx ) + "\" does not point to an existing grid." );
        }
        else
        {
            // Cells without a value are reported as zero
            reader = RiaGridPropertyReader::open( rimCase->eclipseCaseData(),
                                                  (size_t)gridIdx,
                                                  porosityModelEnum,
                                                  RigEclipseResultAddress( propertyName ),
                                                  0.0 );
        }

        if ( !reader )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "Could not find the %1 model property named: \"%2\"" ).arg( porosityModelName ).arg( propertyName ) );

            // No data available
            socketStream << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0;
            return true;
        }

        // Create a list of all the requested time steps

        std::vector<size_t> requestedTimesteps;
        bool                invalidTimeStep = false;

        if ( args.size() <= 5 )
        {
            // Select all
            for ( size_t tsIdx = 0; tsIdx < reader->frameCount(); ++tsIdx )
            {
                requestedTimesteps.push_back( tsIdx );
            }
        }
        else
        {
            bool timeStepReadError = false;
            for ( int argIdx = 5; argIdx < args.size(); ++argIdx )
            {
                bool conversionOk = false;
                int  tsIdx        = args[argIdx].toInt( &conversionOk );

                if ( !conversionOk )
                {
                    timeStepReadError = true;
                }
                else if ( tsIdx < 0 || static_cast<size_t>( tsIdx ) >= reader->frameCount() )
                {
                    invalidTimeStep = true;
                }
                else
                {
                    requestedTimesteps.push_back( static_cast<size_t>( tsIdx ) );
                }
            }

            if ( timeStepReadError )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetGridProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested timesteps." ) );
            }
        }

        // The whole selection is validated before the header is written, to never promise frames that can not be sent
        if ( invalidTimeStep )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetGridProperty : \n" ) +
                                      RiaSocketServer::tr( "A requested timestep does not exist." ) );

            socketStream << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0;
            return true;
        }

        RigGridBase* rigGrid = rimCase->eclipseCaseData()->grid( gridIdx );

        quint64 cellCountI = (quint64)rigGrid->cellCountI();
        quint64 cellCountJ = (quint64)rigGrid->cellCountJ();
        quint64 cellCountK = (quint64)rigGrid->cellCountK();

        socketStream << cellCountI;
        socketStream << cellCountJ;
        socketStream << cellCountK;

        // Write time step count

        quint64 timestepCount = (quint64)requestedTimesteps.size();
        socketStream << timestepCount;

        for ( size_t frameIdx : requestedTimesteps )
        {
            // Cells without a value are reported as zero
            if ( !writeGridFrame( server, *reader, frameIdx, 0.0 ) ) return false;
        }

        return true;
    }
};

static bool RiaGetGridProperty_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetGridProperty>( RiaGetGridProperty::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaSetActiveCellProperty : public RiaSocketCommand
{
public:
    RiaSetActiveCellProperty()
        : m_currentReservoir( nullptr )
        , m_timeStepCountToRead( 0 )
        , m_bytesPerTimeStepToRead( 0 )
        , m_currentTimeStepNumberToRead( 0 )
        , m_invalidActiveCellCountDetected( false )
        , m_porosityModelEnum( RiaDefines::PorosityModelType::MATRIX_MODEL )
    {
    }

    static QString commandName() { return QString( "SetActiveCellProperty" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );

        QString propertyName      = args[2];
        QString porosityModelName = args[3];

        if ( porosityModelName == "Fracture" )
        {
            m_porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        // Find the requested data, Or create a set if we are setting data and it is not found

        const RigEclipseResultAddress    eclResAddr( RiaDefines::ResultCatType::GENERATED, propertyName );
        std::optional<RiaPropertyWriter> writer;

        if ( rimCase && RiaPropertyWriter::registerResult( *rimCase, m_porosityModelEnum, eclResAddr, 0 ) )
        {
            writer                = RiaPropertyWriter::openActiveCells( *rimCase, m_porosityModelEnum, eclResAddr, HUGE_VAL );
            m_currentPropertyName = propertyName;
        }

        if ( !writer )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "Could not find the %1 model property named: \"%2\"" ).arg( porosityModelName ).arg( propertyName ) );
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

        // Create a list of all the requested timesteps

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
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetActiveCellProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested timesteps." ) );
                return true;
            }
        }

        if ( m_requestedTimesteps.empty() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "No time steps specified" ).arg( porosityModelName ).arg( propertyName ) );

            return true;
        }

        m_currentReservoir = rimCase;
        m_writer           = writer;

        if ( server->currentClient()->bytesAvailable() )
        {
            return interpretMore( server, server->currentClient() );
        }

        return false;
    }

    bool interpretMore( RiaSocketServer* server, QTcpSocket* currentClient ) override
    {
        if ( m_invalidActiveCellCountDetected ) return true;

        // If nothing should be read, or we already have read everything, do nothing

        if ( ( m_timeStepCountToRead == 0 ) || ( m_currentTimeStepNumberToRead >= m_timeStepCountToRead ) ) return true;

        if ( !currentClient->bytesAvailable() ) return false;

        if ( m_timeStepCountToRead != m_requestedTimesteps.size() )
        {
            CAF_ASSERT( false );
        }

        // Check if a complete timestep is available, return and whait for readyRead() if not
        if ( currentClient->bytesAvailable() < (int)m_bytesPerTimeStepToRead ) return false;

        size_t cellCountFromOctave = m_bytesPerTimeStepToRead / sizeof( double );

        RigActiveCellInfo* activeCellInfo = m_currentReservoir->eclipseCaseData()->activeCellInfo( m_porosityModelEnum );

        size_t activeCellCountReservoir = activeCellInfo->reservoirActiveCellCount();
        size_t totalCellCount           = activeCellInfo->reservoirCellCount();

        if ( cellCountFromOctave != activeCellCountReservoir )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "The number of cells in the data coming from octave does not match the case" ) +
                                      ":\"" + m_currentReservoir->caseUserDescription() +
                                      "\"\n"
                                      "   Octave: " +
                                      QString::number( cellCountFromOctave ) +
                                      "\n"
                                      "  " +
                                      m_currentReservoir->caseUserDescription() +
                                      ": Active cell count: " + QString::number( activeCellCountReservoir ) +
                                      " Total cell count: " + QString::number( totalCellCount ) );

            cellCountFromOctave              = 0;
            m_invalidActiveCellCountDetected = true;
            currentClient->abort();

            return true;
        }

        std::vector<double> receivedValues( cellCountFromOctave );

        QDataStream socketStream( currentClient );
        socketStream.setVersion( riOctavePlugin::qtDataStreamVersion );

        // Read available complete timestepdata

        while ( ( currentClient->bytesAvailable() >= (int)m_bytesPerTimeStepToRead ) &&
                ( m_currentTimeStepNumberToRead < m_timeStepCountToRead ) )
        {
            QStringList errorMessages;
            if ( !RiaSocketDataTransfer::readBlockDataFromSocket( currentClient,
                                                                  (char*)( receivedValues.data() ),
                                                                  m_bytesPerTimeStepToRead,
                                                                  errorMessages ) )
            {
                for ( int i = 0; i < errorMessages.size(); i++ )
                {
                    server->showErrorMessage( errorMessages[i] );
                }

                currentClient->abort();
                return true;
            }

            if ( !m_writer->beginFrame( m_requestedTimesteps[m_currentTimeStepNumberToRead] ) )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                          RiaSocketServer::tr( "Could not write time step %1 of the property" )
                                              .arg( m_requestedTimesteps[m_currentTimeStepNumberToRead] ) );
                currentClient->abort();
                return true;
            }

            m_writer->write( receivedValues.data(), receivedValues.size() );

            ++m_currentTimeStepNumberToRead;
        }

        // If we have read all the data, refresh the views

        if ( m_currentTimeStepNumberToRead == m_timeStepCountToRead )
        {
            // Adjust the result data if only one time step is requested so the result behaves like a static result
            if ( m_requestedTimesteps.size() == 1 ) m_writer->makeStaticIfOnlyFirstFrameHasData();

            m_writer->finish();

            return true;
        }

        return false;
    }

private:
    RimEclipseCase*                  m_currentReservoir;
    std::optional<RiaPropertyWriter> m_writer;
    QString                          m_currentPropertyName;
    std::vector<size_t>              m_requestedTimesteps;
    RiaDefines::PorosityModelType    m_porosityModelEnum;

    quint64 m_timeStepCountToRead;
    quint64 m_bytesPerTimeStepToRead;
    size_t  m_currentTimeStepNumberToRead;

    bool m_invalidActiveCellCountDetected;
};

static bool RiaSetActiveCellProperty_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaSetActiveCellProperty>( RiaSetActiveCellProperty::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaSetGridProperty : public RiaSocketCommand
{
public:
    RiaSetGridProperty()
        : m_currentReservoir( nullptr )
        , m_currentGridIndex( cvf::UNDEFINED_SIZE_T )
        , m_timeStepCountToRead( 0 )
        , m_bytesPerTimeStepToRead( 0 )
        , m_currentTimeStepNumberToRead( 0 )
        , m_invalidDataDetected( false )
        , m_porosityModelEnum( RiaDefines::PorosityModelType::MATRIX_MODEL )
    {
    }

    static QString commandName() { return QString( "SetGridProperty" ); }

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

        m_currentGridIndex        = args[2].toInt();
        QString propertyName      = args[3];
        QString porosityModelName = args[4];

        if ( porosityModelName == "Fracture" )
        {
            m_porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        RigGridBase* grid = rimCase->eclipseCaseData()->grid( m_currentGridIndex );
        if ( !grid )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the grid index : %1" ).arg( m_currentGridIndex ) );
            return true;
        }

        // Read header
        if ( server->currentClient()->bytesAvailable() < (int)sizeof( quint64 ) * 5 )
        {
            return true;
        }

        quint64 cellCountI = 0;
        quint64 cellCountJ = 0;
        quint64 cellCountK = 0;
        socketStream >> cellCountI;
        socketStream >> cellCountJ;
        socketStream >> cellCountK;

        if ( grid->cellCountI() != cellCountI || grid->cellCountJ() != cellCountJ || grid->cellCountK() != cellCountK )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "Destination grid size do not match incoming grid size for grid index : %1" ).arg( m_currentGridIndex ) );
            return true;
        }

        socketStream >> m_timeStepCountToRead;
        socketStream >> m_bytesPerTimeStepToRead;

        if ( m_timeStepCountToRead == 0 || m_bytesPerTimeStepToRead == 0 )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Zero data to read for " ) + ":\"" + rimCase->caseUserDescription() + "\"\n" );

            return true;
        }

        const RigEclipseResultAddress    resAddr( RiaDefines::ResultCatType::GENERATED, propertyName );
        std::optional<RiaPropertyWriter> writer;

        if ( RiaPropertyWriter::registerResult( *rimCase, m_porosityModelEnum, resAddr, 0 ) )
        {
            writer                = RiaPropertyWriter::openGrid( *rimCase, m_currentGridIndex, m_porosityModelEnum, resAddr, HUGE_VAL );
            m_currentPropertyName = propertyName;
        }

        if ( !writer )
        {
            server->showErrorMessage(
                RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                RiaSocketServer::tr( "Could not find the %1 model property named: \"%2\"" ).arg( porosityModelName ).arg( propertyName ) );
            return true;
        }

        // Create a list of all the requested timesteps

        m_requestedTimesteps.clear();

        if ( args.size() <= 5 )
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
            for ( int argIdx = 5; argIdx < args.size(); ++argIdx )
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
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetActiveCellProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested timesteps." ) );
                return true;
            }
        }

        if ( m_requestedTimesteps.empty() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "No time steps specified" ).arg( porosityModelName ).arg( propertyName ) );

            return true;
        }

        m_currentReservoir = rimCase;
        m_writer           = writer;

        if ( server->currentClient()->bytesAvailable() )
        {
            return interpretMore( server, server->currentClient() );
        }

        return false;
    }

    bool interpretMore( RiaSocketServer* server, QTcpSocket* currentClient ) override
    {
        if ( m_invalidDataDetected )
        {
            RiuMainWindow::instance()->processMonitor()->addStringToLog( "[ResInsight SocketServer] > True \n" );
            return true;
        }

        // If nothing should be read, or we already have read everything, do nothing

        if ( ( m_timeStepCountToRead == 0 ) || ( m_currentTimeStepNumberToRead >= m_timeStepCountToRead ) ) return true;

        if ( !currentClient->bytesAvailable() ) return false;

        RigGridBase* grid = m_currentReservoir->eclipseCaseData()->grid( m_currentGridIndex );
        if ( !grid )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) + RiaSocketServer::tr( "No grid found" ) +
                                      ":\"" + m_currentReservoir->caseUserDescription() + "\"\n" );

            m_invalidDataDetected = true;
            currentClient->abort(); // Hmmm... should we not let the server handle this ?

            return true;
        }

        if ( m_timeStepCountToRead != m_requestedTimesteps.size() )
        {
            CAF_ASSERT( false );
        }

        // Check if a complete timestep is available, return and wait for readyRead() if not
        if ( currentClient->bytesAvailable() < (int)m_bytesPerTimeStepToRead ) return false;

        size_t cellCountFromOctave = m_bytesPerTimeStepToRead / sizeof( double );

        if ( cellCountFromOctave != grid->cellCount() )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Mismatch between expected and received data. Expected : %1, Received : %2" )
                                          .arg( grid->cellCount() )
                                          .arg( cellCountFromOctave ) );

            m_invalidDataDetected = true;
            currentClient->abort();
            return true;
        }

        while ( ( currentClient->bytesAvailable() >= (int)m_bytesPerTimeStepToRead ) &&
                ( m_currentTimeStepNumberToRead < m_timeStepCountToRead ) )
        {
            // Read a single time step with data

            std::vector<double> doubleValues( cellCountFromOctave );

            QStringList errorMessages;
            if ( !RiaSocketDataTransfer::readBlockDataFromSocket( currentClient,
                                                                  (char*)( doubleValues.data() ),
                                                                  m_bytesPerTimeStepToRead,
                                                                  errorMessages ) )
            {
                for ( int i = 0; i < errorMessages.size(); i++ )
                {
                    server->showErrorMessage( errorMessages[i] );
                }

                currentClient->abort();
                return true;
            }

            if ( !m_writer->beginFrame( m_requestedTimesteps[m_currentTimeStepNumberToRead] ) )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                          RiaSocketServer::tr( "Could not write time step %1 of the property" )
                                              .arg( m_requestedTimesteps[m_currentTimeStepNumberToRead] ) );
                m_invalidDataDetected = true;
                currentClient->abort();
                return true;
            }

            m_writer->write( doubleValues.data(), doubleValues.size() );

            ++m_currentTimeStepNumberToRead;
        }

        // If we have read all the data, refresh the views

        if ( m_currentTimeStepNumberToRead == m_timeStepCountToRead )
        {
            // Adjust the result data if only one time step is requested so the result behaves like a static result
            if ( m_requestedTimesteps.size() == 1 ) m_writer->makeStaticIfOnlyFirstFrameHasData();

            m_writer->finish();

            return true;
        }

        return false;
    }

private:
    RimEclipseCase*                  m_currentReservoir;
    std::optional<RiaPropertyWriter> m_writer;
    size_t                           m_currentGridIndex;
    QString                          m_currentPropertyName;
    std::vector<size_t>              m_requestedTimesteps;
    RiaDefines::PorosityModelType    m_porosityModelEnum;

    quint64 m_timeStepCountToRead;
    quint64 m_bytesPerTimeStepToRead;
    size_t  m_currentTimeStepNumberToRead;

    bool m_invalidDataDetected;
};

static bool RiaSetGridProperty_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaSetGridProperty>( RiaSetGridProperty::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetPropertyNames : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetPropertyNames" ); }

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

        QString                       porosityModelName = args[2];
        RiaDefines::PorosityModelType porosityModelEnum = RiaDefines::PorosityModelType::MATRIX_MODEL;

        if ( porosityModelName == "Fracture" )
        {
            porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        std::vector<QString> propNames;
        std::vector<QString> propTypes;

        RigCaseCellResultsData* results = rimCase->eclipseCaseData()->results( porosityModelEnum );

        for ( RiaDefines::ResultCatType resType : RiaPropertyCatalog::listedCategories() )
        {
            const QString typeName = octaveCategoryName( resType );
            for ( const QString& name : RiaPropertyCatalog::names( results, resType ) )
            {
                propNames.push_back( name );
                propTypes.push_back( typeName );
            }
        }

        quint64 byteCount = sizeof( quint64 );
        quint64 propCount = propNames.size();

        for ( size_t rtIdx = 0; rtIdx < propCount; rtIdx++ )
        {
            byteCount += propNames[rtIdx].size() * sizeof( QChar );
            byteCount += propTypes[rtIdx].size() * sizeof( QChar );
        }

        socketStream << byteCount;
        socketStream << propCount;

        for ( size_t rtIdx = 0; rtIdx < propCount; rtIdx++ )
        {
            socketStream << propNames[rtIdx];
            socketStream << propTypes[rtIdx];
        }

        return true;
    }

private:
    static QString octaveCategoryName( RiaDefines::ResultCatType category )
    {
        switch ( category )
        {
            case RiaDefines::ResultCatType::DYNAMIC_NATIVE:
                return "DynamicNative";
            case RiaDefines::ResultCatType::SOURSIMRL:
                return "SourSimRL";
            case RiaDefines::ResultCatType::STATIC_NATIVE:
                return "StaticNative";
            case RiaDefines::ResultCatType::GENERATED:
                return "Generated";
            case RiaDefines::ResultCatType::INPUT_PROPERTY:
                return "Input";
            case RiaDefines::ResultCatType::INJECTION_FLOODING:
                return "Injection Flooding";
            default:
                return QString();
        }
    }
};

static bool RiaGetPropertyNames_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetPropertyNames>( RiaGetPropertyNames::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetGridPropertyForSelectedCells : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetGridPropertyForSelectedCells" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );
        if ( !rimCase ) return true;

        QString propertyName = args[2];

        RiaDefines::PorosityModelType porosityModel = RiaDefines::PorosityModelType::MATRIX_MODEL;

        if ( args.size() > 3 )
        {
            QString prorosityModelString = args[3];
            if ( prorosityModelString.toUpper() == "FRACTURE" )
            {
                porosityModel = RiaDefines::PorosityModelType::FRACTURE_MODEL;
            }
        }

        // Cells without a value keep their raw value
        std::optional<RiaGridPropertyReader> reader = RiaGridPropertyReader::openForCells( rimCase->eclipseCaseData(),
                                                                                           RiaSelectedCellTools::eclipseCells( rimCase ),
                                                                                           porosityModel,
                                                                                           RigEclipseResultAddress( propertyName ),
                                                                                           std::nullopt );
        if ( !reader )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: \n" ) +
                                      RiaSocketServer::tr( "Could not find the property named: \"%1\"" ).arg( propertyName ) );

            // No data available
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        std::vector<size_t> requestedTimesteps;
        bool                invalidTimeStep = false;
        if ( args.size() < 5 )
        {
            // Select all
            for ( size_t tsIdx = 0; tsIdx < reader->frameCount(); ++tsIdx )
            {
                requestedTimesteps.push_back( tsIdx );
            }
        }
        else
        {
            bool timeStepReadError = false;
            for ( int argIdx = 4; argIdx < args.size(); ++argIdx )
            {
                bool conversionOk = false;
                int  tsIdx        = args[argIdx].toInt( &conversionOk );

                if ( !conversionOk )
                {
                    timeStepReadError = true;
                }
                else if ( tsIdx < 0 || static_cast<size_t>( tsIdx ) >= reader->frameCount() )
                {
                    invalidTimeStep = true;
                }
                else
                {
                    requestedTimesteps.push_back( static_cast<size_t>( tsIdx ) );
                }
            }

            if ( timeStepReadError )
            {
                server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetGridProperty : \n" ) +
                                          RiaSocketServer::tr( "An error occurred while interpreting the requested time steps." ) );
            }
        }

        // The whole selection is validated before the header is written, to never promise frames that can not be sent
        if ( invalidTimeStep )
        {
            server->showErrorMessage( RiaSocketServer::tr( "ResInsight SocketServer: riGetGridProperty : \n" ) +
                                      RiaSocketServer::tr( "A requested timestep does not exist." ) );

            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        // First write column count
        quint64 timestepCount = (quint64)requestedTimesteps.size();
        socketStream << timestepCount;

        // then the byte-size of the size of one column
        quint64 timestepByteCount = (quint64)( reader->valueCount() * sizeof( double ) );
        socketStream << timestepByteCount;

        for ( size_t frameIdx : requestedTimesteps )
        {
            // Cells without a value keep their raw value
            if ( !writeGridFrame( server, *reader, frameIdx, HUGE_VAL ) ) return false;
        }

        return true;
    }
};

static bool RiaGetGridPropertyForSelectedCells_init = RiaSocketCommandFactory::instance()->registerCreator<RiaGetGridPropertyForSelectedCells>(
    RiaGetGridPropertyForSelectedCells::commandName() );
