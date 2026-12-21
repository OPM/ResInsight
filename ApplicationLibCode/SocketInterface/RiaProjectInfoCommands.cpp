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

#include "RiaApplication.h"
#include "RiaProjectCaseTools.h"
#include "RiaSocketServer.h"
#include "RiaSocketTools.h"

#include "RimEclipseCase.h"

#include <QDataStream>

//--------------------------------------------------------------------------------------------------
/// Writes the number of cases followed by id, name, type and group id of each case
//--------------------------------------------------------------------------------------------------
static void writeCaseInfos( QDataStream& socketStream, const std::vector<RimCase*>& cases )
{
    const std::vector<RiaCaseInfo> infos = RiaProjectCaseTools::caseInfos( cases );

    quint64 byteCount = sizeof( quint64 );
    quint64 caseCount = infos.size();

    for ( const RiaCaseInfo& info : infos )
    {
        byteCount += 2 * sizeof( qint64 );
        byteCount += info.name.size() * sizeof( QChar );
        byteCount += info.type.size() * sizeof( QChar );
    }

    socketStream << byteCount;
    socketStream << caseCount;

    for ( const RiaCaseInfo& info : infos )
    {
        socketStream << info.id;
        socketStream << info.name;
        socketStream << info.type;
        socketStream << info.groupId;
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetCurrentCase : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetCurrentCase" ); }
    bool           interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        RiaCaseInfo info{ RiaApplication::instance()->currentScriptCaseId(), QString(), QString(), -1 };

        if ( RimEclipseCase* rimCase = server->findReservoir( static_cast<int>( info.id ) ) )
        {
            info = RiaProjectCaseTools::caseInfo( rimCase );
        }

        quint64 byteCount = 2 * sizeof( qint64 );
        byteCount += info.name.size() * sizeof( QChar );
        byteCount += info.type.size() * sizeof( QChar );

        socketStream << byteCount;

        socketStream << info.id;
        socketStream << info.name;
        socketStream << info.type;
        socketStream << info.groupId;

        return true;
    }
};

static bool RiaGetCurrentCase_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetCurrentCase>( RiaGetCurrentCase::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetSelectedCases : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetSelectedCases" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        writeCaseInfos( socketStream, RiaProjectCaseTools::selectedCases() );

        return true;
    }
};

static bool RiaGetSelectedCases_init =
    RiaSocketCommandFactory::instance()->registerCreator<RiaGetSelectedCases>( RiaGetSelectedCases::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetCaseGroups : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetCaseGroups" ); }
    bool           interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        const auto groups = RiaProjectCaseTools::caseGroups();
        if ( groups )
        {
            quint64 byteCount = 0;
            for ( const RiaCaseGroupInfo& group : *groups )
            {
                byteCount += group.name.size() * sizeof( QChar );
                byteCount += sizeof( qint64 );
            }

            socketStream << (quint64)byteCount;
            socketStream << (quint64)groups->size();

            for ( const RiaCaseGroupInfo& group : *groups )
            {
                socketStream << group.name;
                socketStream << group.id;
            }
        }
        else
        {
            // ERROR
        }

        return true;
    }
};

static bool RiaGetCaseGroups_init = RiaSocketCommandFactory::instance()->registerCreator<RiaGetCaseGroups>( RiaGetCaseGroups::commandName() );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaGetCases : public RiaSocketCommand
{
public:
    static QString commandName() { return QString( "GetCases" ); }

    bool interpretCommand( RiaSocketServer* server, const QList<QByteArray>& args, QDataStream& socketStream ) override
    {
        int argCaseGroupId = -1;

        if ( args.size() == 2 )
        {
            argCaseGroupId = args[1].toInt();
        }

        if ( RiaProjectCaseTools::hasAnalysisModels() )
        {
            const std::vector<RimCase*> cases = ( argCaseGroupId == -1 ) ? RiaProjectCaseTools::allCases()
                                                                         : RiaProjectCaseTools::casesInGroup( argCaseGroupId );

            writeCaseInfos( socketStream, cases );
        }

        return true;
    }
};

static bool RiaGetCases_init = RiaSocketCommandFactory::instance()->registerCreator<RiaGetCases>( RiaGetCases::commandName() );
