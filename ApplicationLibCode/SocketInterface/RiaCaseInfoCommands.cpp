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

#include "RiaSocketCommand.h"

#include "RiaCaseGridInfo.h"
#include "RiaPreferences.h"
#include "RiaSelectedCellTools.h"
#include "RiaSocketServer.h"
#include "RiaSocketTools.h"

#include "RigActiveCellInfo.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"

#include "RimEclipseCase.h"

#include "Riu3dSelectionManager.h"

#include <QTcpSocket>

#include "cafAssert.h"
#include <array>

//--------------------------------------------------------------------------------------------------
/// OBSOLETE, to be deleted
//--------------------------------------------------------------------------------------------------
class RiaGetMainGridDimensions : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetMainGridDimensions" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );
        if ( !rimCase ) return true;

        // Write data back to octave: I, J, K dimensions

        std::array<size_t, 3> mainGridDimensions = { 0, 0, 0 };

        if ( rimCase->eclipseCaseData() && rimCase->eclipseCaseData()->mainGrid() )
        {
            const RigMainGrid* mainGrid = rimCase->eclipseCaseData()->mainGrid();
            mainGridDimensions          = { mainGrid->cellCountI(), mainGrid->cellCountJ(), mainGrid->cellCountK() };
        }

        socketStream << (quint64)mainGridDimensions[0] << (quint64)mainGridDimensions[1] << (quint64)mainGridDimensions[2];

        return true;
    }
};

static bool RiaGetMainGridDimensions_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetMainGridDimensions>( RiaGetMainGridDimensions::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetActiveCellInfo : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetActiveCellInfo" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );
        if ( !rimCase ) return true;

        RiaDefines::PorosityModelType porosityModel = RiaDefines::PorosityModelType::MATRIX_MODEL;

        if ( args.size() > 2 )
        {
            QString prorosityModelString = args[2];
            if ( prorosityModelString.toUpper() == "FRACTURE" )
            {
                porosityModel = RiaDefines::PorosityModelType::FRACTURE_MODEL;
            }
        }

        // Write data back to octave: columnCount, bytesPrTimestep, GridNr I J K ParentGridNr PI PJ PK CoarseBoxIdx

        if ( !( rimCase && rimCase->eclipseCaseData() && rimCase->eclipseCaseData()->mainGrid() ) )
        {
            // No data available
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        const std::array<std::vector<qint32>, 9> activeCellInfo = activeCellColumns( rimCase->eclipseCaseData(), porosityModel );

        // First write column count
        quint64 columnCount = (quint64)9;
        socketStream << columnCount;

        // then the byte-size of the size of one column
        size_t  timestepResultCount = activeCellInfo[0].size();
        quint64 timestepByteCount   = (quint64)( timestepResultCount * sizeof( qint32 ) );
        socketStream << timestepByteCount;

        for ( size_t tIdx = 0; tIdx < columnCount; ++tIdx )
        {
            RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)activeCellInfo[tIdx].data(), timestepByteCount );
        }

        return true;
    }

    // One vector per column: grid number, I, J, K, parent grid number, parent I, J, K, global coarsening box index.
    // Cell indices are 1-based in Octave, and a cell without coarsening box has box index -1.
    static std::array<std::vector<qint32>, 9> activeCellColumns( const RigEclipseCaseData* caseData, RiaDefines::PorosityModelType porosityModel )
    {
        std::array<std::vector<qint32>, 9> columns;

        if ( const RigActiveCellInfo* activeCellInfo = caseData->activeCellInfo( porosityModel ) )
        {
            for ( std::vector<qint32>& column : columns )
            {
                column.reserve( activeCellInfo->reservoirActiveCellCount() );
            }
        }

        RiaCaseGridInfo( caseData )
            .forEachActiveCell( porosityModel,
                                [&columns]( const RiaCellDescriptor& cell )
                                {
                                    columns[0].push_back( static_cast<qint32>( cell.gridIndex ) );
                                    columns[1].push_back( static_cast<qint32>( cell.ijk[0] + 1 ) );
                                    columns[2].push_back( static_cast<qint32>( cell.ijk[1] + 1 ) );
                                    columns[3].push_back( static_cast<qint32>( cell.ijk[2] + 1 ) );
                                    columns[4].push_back( static_cast<qint32>( cell.parentGridIndex ) );
                                    columns[5].push_back( static_cast<qint32>( cell.parentIjk[0] + 1 ) );
                                    columns[6].push_back( static_cast<qint32>( cell.parentIjk[1] + 1 ) );
                                    columns[7].push_back( static_cast<qint32>( cell.parentIjk[2] + 1 ) );
                                    columns[8].push_back(
                                        cell.globalCoarseningBoxIndex ? static_cast<qint32>( *cell.globalCoarseningBoxIndex + 1 ) : -1 );
                                } );

        return columns;
    }
};

static bool RiaGetActiveCellInfo_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetActiveCellInfo>( RiaGetActiveCellInfo::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetCoarseningInfo : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetCoarseningInfo" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int argCaseGroupId = -1;

        if ( args.size() == 2 )
        {
            argCaseGroupId = args[1].toInt();
        }

        RimEclipseCase* rimCase = server->findReservoir( argCaseGroupId );
        if ( !rimCase || !rimCase->eclipseCaseData() || !rimCase->eclipseCaseData()->mainGrid() )
        {
            quint64 byteCount = 0;

            socketStream << byteCount;

            return true;
        }

        // Write data back to octave: I1, I2, J1, J2, K1, K2 for all coarsening boxes

        const std::vector<RiaCoarseningBox> boxes = RiaCaseGridInfo( rimCase->eclipseCaseData() ).coarseningBoxes();

        quint64 byteCount = boxes.size() * 6 * sizeof( qint32 );
        socketStream << byteCount;

        for ( const RiaCoarseningBox& box : boxes )
        {
            // Write 1-based coordinates for coarsening box
            socketStream << static_cast<qint32>( box.min[0] + 1 );
            socketStream << static_cast<qint32>( box.max[0] + 1 );
            socketStream << static_cast<qint32>( box.min[1] + 1 );
            socketStream << static_cast<qint32>( box.max[1] + 1 );
            socketStream << static_cast<qint32>( box.min[2] + 1 );
            socketStream << static_cast<qint32>( box.max[2] + 1 );
        }

        return true;
    }
};

static bool RiaGetCoarseningInfo_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetCoarseningInfo>( RiaGetCoarseningInfo::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetGridDimensions : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetGridDimensions" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int argCaseGroupId = -1;

        if ( args.size() == 2 )
        {
            argCaseGroupId = args[1].toInt();
        }

        RimEclipseCase* rimCase = server->findReservoir( argCaseGroupId );
        if ( !rimCase || !rimCase->eclipseCaseData() || !rimCase->eclipseCaseData()->mainGrid() )
        {
            quint64 byteCount = 0;

            socketStream << byteCount;

            return true;
        }

        // Write data back to octave: I, J, K dimensions

        const std::vector<std::array<size_t, 3>> dimensions = RiaCaseGridInfo( rimCase->eclipseCaseData() ).gridDimensions();

        quint64 byteCount = dimensions.size() * 3 * sizeof( quint64 );
        socketStream << byteCount;

        for ( const auto& gridDimensions : dimensions )
        {
            socketStream << (quint64)gridDimensions[0] << (quint64)gridDimensions[1] << (quint64)gridDimensions[2];
        }

        return true;
    }
};

static bool RiaGetGridDimensions_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetGridDimensions>( RiaGetGridDimensions::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetTimeStepDates : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetTimeStepDates" ); }
    bool           interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int argCaseGroupId = -1;

        if ( args.size() == 2 )
        {
            argCaseGroupId = args[1].toInt();
        }

        RimEclipseCase* rimCase = server->findReservoir( argCaseGroupId );

        const auto timeStepDates = RiaCaseGridInfo::timeStepDates( rimCase ? rimCase->eclipseCaseData() : nullptr );

        // Did not find any result to fetch data from, return zero data found
        if ( !timeStepDates )
        {
            quint64 timeStepCount = 0;
            quint64 byteCount     = sizeof( quint64 );

            socketStream << byteCount;
            socketStream << timeStepCount;

            return true;
        }

        quint64 timeStepCount = timeStepDates->size();
        quint64 byteCount     = sizeof( quint64 ) + 6 * timeStepCount * sizeof( qint32 );

        socketStream << byteCount;
        socketStream << timeStepCount;

        for ( const QDateTime& dateTime : *timeStepDates )
        {
            socketStream << static_cast<qint32>( dateTime.date().year() );
            socketStream << static_cast<qint32>( dateTime.date().month() );
            socketStream << static_cast<qint32>( dateTime.date().day() );
            socketStream << static_cast<qint32>( dateTime.time().hour() );
            socketStream << static_cast<qint32>( dateTime.time().minute() );
            socketStream << static_cast<qint32>( dateTime.time().second() );
        }

        return true;
    }
};

static bool RiaGetTimeStepDates_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetTimeStepDates>( RiaGetTimeStepDates::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetTimeStepDays : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetTimeStepDays" ); }
    bool           interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int argCaseGroupId = -1;

        if ( args.size() == 2 )
        {
            argCaseGroupId = args[1].toInt();
        }

        RimEclipseCase* rimCase = server->findReservoir( argCaseGroupId );

        const auto daysSinceSimulationStart = RiaCaseGridInfo::daysSinceStart( rimCase ? rimCase->eclipseCaseData() : nullptr );

        // Did not find any result to fetch data from, return zero data found
        if ( !daysSinceSimulationStart )
        {
            quint64 timeStepCount = 0;
            quint64 byteCount     = sizeof( quint64 );

            socketStream << byteCount;
            socketStream << timeStepCount;

            return true;
        }

        quint64 timeStepCount = daysSinceSimulationStart->size();
        quint64 byteCount     = sizeof( quint64 ) + timeStepCount * sizeof( qint32 );

        socketStream << byteCount;
        socketStream << timeStepCount;

        for ( double day : *daysSinceSimulationStart )
        {
            socketStream << day;
        }

        return true;
    }
};

static bool RiaGetTimeStepDays_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetTimeStepDays>( RiaGetTimeStepDays::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetSelectedCells : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetSelectedCells" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        // findCaseFromArgs only returns RimEclipseCase, so geomech cases are not supported because of this.
        // The rest of the function supports geomech cases, so using a findCaseFromArgs that supports geomech
        // cases is the only change needed to add geomech support.
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );
        if ( !rimCase ) return true;

        // Write data back to octave: column count, bytes per column, caseId, gridNumber, cellI, cellJ, cellK

        std::array<std::vector<qint32>, 5> selectedCellInfo;
        getSelectedCells( rimCase, selectedCellInfo[0], selectedCellInfo[1], selectedCellInfo[2], selectedCellInfo[3], selectedCellInfo[4] );

        // First write column count
        quint64 columnCount = 5;
        socketStream << columnCount;

        // then the byte-size of the size of one column
        quint64 columnByteCount = (quint64)( selectedCellInfo[0].size() * sizeof( qint32 ) );
        socketStream << columnByteCount;

        // Write back table data
        for ( size_t tIdx = 0; tIdx < columnCount; ++tIdx )
        {
            RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)selectedCellInfo[tIdx].data(), columnByteCount );
        }

        return true;
    }

    static void getSelectedCells( const RimEclipseCase* reservoirCase,
                                  std::vector<qint32>&  caseNumber,
                                  std::vector<qint32>&  gridNumber,
                                  std::vector<qint32>&  cellI,
                                  std::vector<qint32>&  cellJ,
                                  std::vector<qint32>&  cellK )
    {
        for ( const RiaGridCellRef& cell : RiaSelectedCellTools::eclipseCells( reservoirCase ) )
        {
            // Cells outside the grid are not reported
            auto ijk = RiaSelectedCellTools::ijk( reservoirCase->eclipseCaseData(), cell );
            if ( !ijk ) continue;

            caseNumber.push_back( static_cast<qint32>( reservoirCase->caseId() ) );
            gridNumber.push_back( static_cast<qint32>( cell.gridIndex ) );
            cellI.push_back( static_cast<qint32>( ( *ijk )[0] + 1 ) ); // NB: 1-based index in Octave
            cellJ.push_back( static_cast<qint32>( ( *ijk )[1] + 1 ) );
            cellK.push_back( static_cast<qint32>( ( *ijk )[2] + 1 ) );
        }
    }
};

static bool RiaGetSelectedCells_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetSelectedCells>( RiaGetSelectedCells::commandName() );
