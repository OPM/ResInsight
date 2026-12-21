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

#include "RiaCellGeometry.h"
#include "RiaPreferences.h"
#include "RiaSocketServer.h"
#include "RiaSocketTools.h"

#include "RigActiveCellInfo.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"

#include "RimEclipseCase.h"

#include "cafAssert.h"

#include <QTcpSocket>

#include <array>

namespace
{
//--------------------------------------------------------------------------------------------------
/// The reservoir cells for the active cell values, in the order of the values returned by the active
/// cell property commands. Cells sharing a result index (coarsening) are only included once.
//--------------------------------------------------------------------------------------------------
std::vector<ReservoirCellIndex> activeCellsWithUniqueResultIndex( const RigActiveCellInfo* activeCellInfo )
{
    std::vector<ReservoirCellIndex> cells;
    if ( !activeCellInfo ) return cells;

    const size_t      activeCellCount = activeCellInfo->reservoirActiveCellCount();
    std::vector<bool> resultIndexUsed( activeCellCount, false );

    for ( ReservoirCellIndex cell : activeCellInfo->activeReservoirCellIndices() )
    {
        if ( cells.size() >= activeCellCount ) break;

        const size_t resultIdx = activeCellInfo->cellResultIndex( cell ).value();
        if ( resultIdx == cvf::UNDEFINED_SIZE_T ) continue;

        if ( resultIdx >= resultIndexUsed.size() ) resultIndexUsed.resize( resultIdx + 1, false );
        if ( resultIndexUsed[resultIdx] ) continue;

        resultIndexUsed[resultIdx] = true;
        cells.push_back( cell );
    }

    return cells;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetCellCenters : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetCellCenters" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase      = RiaSocketTools::findCaseFromArgs( server, args );
        size_t          argGridIndex = args[2].toUInt();

        if ( !rimCase || !rimCase->eclipseCaseData() || ( argGridIndex >= rimCase->eclipseCaseData()->gridCount() ) )
        {
            // No data available
            socketStream << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0;
            return true;
        }

        RigGridBase* rigGrid = rimCase->eclipseCaseData()->grid( argGridIndex );

        quint64 cellCount  = (quint64)rigGrid->cellCount();
        quint64 cellCountI = (quint64)rigGrid->cellCountI();
        quint64 cellCountJ = (quint64)rigGrid->cellCountJ();
        quint64 cellCountK = (quint64)rigGrid->cellCountK();

        socketStream << cellCount;
        socketStream << cellCountI;
        socketStream << cellCountJ;
        socketStream << cellCountK;

        size_t  doubleValueCount = cellCount * 3;
        quint64 byteCount        = doubleValueCount * sizeof( double );
        socketStream << byteCount;

        // This structure is supposed to be received by Octave using a NDArray. The ordering of this loop is
        // defined by the ordering of the receiving NDArray
        //
        // See riGetCellCenters
        //
        //  dim_vector dv;
        //  dv.resize(4);
        //  dv(0) = cellCountI;
        //  dv(1) = cellCountJ;
        //  dv(2) = cellCountK;
        //  dv(3) = 3;

        size_t              blockByteCount = cellCount * sizeof( double );
        std::vector<double> doubleValues( blockByteCount );

        for ( int coordIdx = 0; coordIdx < 3; coordIdx++ )
        {
            quint64 valueIndex = 0;

            for ( size_t k = 0; k < cellCountK; k++ )
            {
                for ( size_t j = 0; j < cellCountJ; j++ )
                {
                    for ( size_t i = 0; i < cellCountI; i++ )
                    {
                        size_t     gridLocalCellIndex = rigGrid->cellIndexFromIJK( i, j, k );
                        cvf::Vec3d center             = RiaCellGeometry::center( *rigGrid, gridLocalCellIndex );

                        doubleValues[valueIndex++] = center[coordIdx];
                    }
                }
            }

            CAF_ASSERT( valueIndex == cellCount );

            RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)doubleValues.data(), blockByteCount );
        }

        return true;
    }
};

static bool RiaGetCellCenters_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetCellCenters>( RiaGetCellCenters::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetActiveCellCenters : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetActiveCellCenters" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );

        QString porosityModelName;
        porosityModelName = args[2];

        RiaDefines::PorosityModelType porosityModelEnum = RiaDefines::PorosityModelType::MATRIX_MODEL;
        if ( porosityModelName.toUpper() == "FRACTURE" )
        {
            porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        if ( !rimCase || !rimCase->eclipseCaseData() )
        {
            // No data available
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        const RigEclipseCaseData& caseData       = *rimCase->eclipseCaseData();
        const RigActiveCellInfo*  activeCellInfo = caseData.activeCellInfo( porosityModelEnum );
        const RigMainGrid*        mainGrid       = caseData.mainGrid();

        const std::vector<ReservoirCellIndex> activeCells = activeCellsWithUniqueResultIndex( activeCellInfo );

        size_t activeCellCount  = activeCells.size();
        size_t doubleValueCount = activeCellCount * 3;

        socketStream << (quint64)activeCellCount;
        quint64 byteCount = doubleValueCount * sizeof( double );
        socketStream << byteCount;

        // This structure is supposed to be received by Octave using a NDArray. The ordering of this loop is
        // defined by the ordering of the receiving NDArray
        //
        // See riGetActiveCellCenters
        //
        //  dim_vector dv;
        //  dv.resize(2);
        //  dv(0) = coordCount;
        //  dv(1) = 3;

        size_t              blockByteCount = activeCellCount * sizeof( double );
        std::vector<double> doubleValues( blockByteCount );

        for ( int coordIdx = 0; coordIdx < 3; coordIdx++ )
        {
            quint64 valueIndex = 0;

            for ( ReservoirCellIndex reservoirCellIndex : activeCells )
            {
                const cvf::Vec3d center = RiaCellGeometry::center( *mainGrid, reservoirCellIndex.value() );

                doubleValues[valueIndex++] = center[coordIdx];
            }

            CAF_ASSERT( valueIndex == activeCellCount );
            RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)doubleValues.data(), blockByteCount );
        }

        return true;
    }
};

static bool RiaGetActiveCellCenters_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetActiveCellCenters>( RiaGetActiveCellCenters::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetCellCorners : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetCellCorners" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase      = RiaSocketTools::findCaseFromArgs( server, args );
        size_t          argGridIndex = args[2].toUInt();

        if ( !rimCase || !rimCase->eclipseCaseData() || ( argGridIndex >= rimCase->eclipseCaseData()->gridCount() ) )
        {
            // No data available
            socketStream << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0 << (quint64)0;
            return true;
        }

        RigGridBase* rigGrid = rimCase->eclipseCaseData()->grid( argGridIndex );

        quint64 cellCount  = (quint64)rigGrid->cellCount();
        quint64 cellCountI = (quint64)rigGrid->cellCountI();
        quint64 cellCountJ = (quint64)rigGrid->cellCountJ();
        quint64 cellCountK = (quint64)rigGrid->cellCountK();

        size_t  doubleValueCount = cellCount * 3 * 8;
        quint64 byteCount        = doubleValueCount * sizeof( double );

        socketStream << cellCount;
        socketStream << cellCountI;
        socketStream << cellCountJ;
        socketStream << cellCountK;
        socketStream << byteCount;

        // This structure is supposed to be received by Octave using a NDArray. The ordering of this loop is
        // defined by the ordering of the receiving NDArray
        //
        // See riGetCellCorners
        //
        //  dim_vector dv;
        //  dv.resize(5);
        //  dv(0) = cellCountI;
        //  dv(1) = cellCountJ;
        //  dv(2) = cellCountK;
        //  dv(3) = 8;
        //  dv(4) = 3;

        size_t              blockByteCount = cellCount * sizeof( double );
        std::vector<double> doubleValues( blockByteCount );

        for ( int coordIdx = 0; coordIdx < 3; coordIdx++ )
        {
            for ( size_t cornerIdx = 0; cornerIdx < 8; cornerIdx++ )
            {
                quint64 valueIndex = 0;

                for ( size_t k = 0; k < cellCountK; k++ )
                {
                    for ( size_t j = 0; j < cellCountJ; j++ )
                    {
                        for ( size_t i = 0; i < cellCountI; i++ )
                        {
                            size_t gridLocalCellIndex = rigGrid->cellIndexFromIJK( i, j, k );

                            const auto cornerVerts =
                                RiaCellGeometry::corners( *rigGrid, gridLocalCellIndex, RiaCellGeometry::CornerOrder::ReservoirSimulator );
                            doubleValues[valueIndex++] = cornerVerts[cornerIdx][coordIdx];
                        }
                    }
                }

                CAF_ASSERT( valueIndex == cellCount );

                RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)doubleValues.data(), blockByteCount );
            }
        }

        return true;
    }
};

static bool RiaGetCellCorners_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetCellCorners>( RiaGetCellCorners::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetActiveCellCorners : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetActiveCellCorners" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RimEclipseCase* rimCase = RiaSocketTools::findCaseFromArgs( server, args );

        QString porosityModelName;
        porosityModelName = args[2];

        RiaDefines::PorosityModelType porosityModelEnum = RiaDefines::PorosityModelType::MATRIX_MODEL;
        if ( porosityModelName.toUpper() == "FRACTURE" )
        {
            porosityModelEnum = RiaDefines::PorosityModelType::FRACTURE_MODEL;
        }

        if ( !rimCase || !rimCase->eclipseCaseData() )
        {
            // No data available
            socketStream << (quint64)0 << (quint64)0;
            return true;
        }

        const RigEclipseCaseData& caseData       = *rimCase->eclipseCaseData();
        const RigActiveCellInfo*  activeCellInfo = caseData.activeCellInfo( porosityModelEnum );
        const RigMainGrid*        mainGrid       = caseData.mainGrid();

        const std::vector<ReservoirCellIndex> activeCells = activeCellsWithUniqueResultIndex( activeCellInfo );

        size_t activeCellCount  = activeCells.size();
        size_t doubleValueCount = activeCellCount * 3 * 8;

        socketStream << (quint64)activeCellCount;
        quint64 byteCount = doubleValueCount * sizeof( double );
        socketStream << byteCount;

        // This structure is supposed to be received by Octave using a NDArray. The ordering of this loop is
        // defined by the ordering of the receiving NDArray
        //
        // See riGetCellCorners
        //
        //  dim_vector dv;
        //  dv.resize(3);
        //  dv(0) = coordCount;
        //  dv(1) = 8;
        //  dv(2) = 3;

        size_t              blockByteCount = activeCellCount * sizeof( double );
        std::vector<double> doubleValues( blockByteCount );

        for ( int coordIdx = 0; coordIdx < 3; coordIdx++ )
        {
            for ( size_t cornerIdx = 0; cornerIdx < 8; cornerIdx++ )
            {
                quint64 valueIndex = 0;

                for ( ReservoirCellIndex reservoirCellIndex : activeCells )
                {
                    const auto cornerVerts =
                        RiaCellGeometry::corners( *mainGrid, reservoirCellIndex.value(), RiaCellGeometry::CornerOrder::ReservoirSimulator );
                    doubleValues[valueIndex++] = cornerVerts[cornerIdx][coordIdx];
                }

                CAF_ASSERT( valueIndex == activeCellCount );

                RiaSocketTools::writeBlockData( server, server->currentClient(), (const char*)doubleValues.data(), blockByteCount );
            }
        }

        return true;
    }
};

static bool RiaGetActiveCellCorners_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetActiveCellCorners>( RiaGetActiveCellCorners::commandName() );
