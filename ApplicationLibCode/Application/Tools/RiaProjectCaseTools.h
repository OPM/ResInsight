/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026 Equinor ASA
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

#pragma once

#include <QString>
#include <QtGlobal>

#include <optional>
#include <vector>

class RimCase;

//--------------------------------------------------------------------------------------------------
/// Identification of a case. The type is one of SourceCase, StatisticsCase, InputCase, ResultCase
/// and GeoMechCase. The group id is -1 if the case does not belong to a case group.
//--------------------------------------------------------------------------------------------------
struct RiaCaseInfo
{
    qint64  id;
    QString name;
    QString type;
    qint64  groupId;
};

struct RiaCaseGroupInfo
{
    qint64  id;
    QString name;
};

//--------------------------------------------------------------------------------------------------
/// Lookup of the cases and case groups in the project. Shared by the Octave socket interface and the
/// gRPC interface. Must be used from the application thread.
//--------------------------------------------------------------------------------------------------
class RiaProjectCaseTools
{
public:
    static RiaCaseInfo              caseInfo( RimCase* rimCase );
    static std::vector<RiaCaseInfo> caseInfos( const std::vector<RimCase*>& cases );

    // The case set by a running script, or else the case of the active 3D view. Nullopt if there is none.
    static std::optional<int> currentCaseId();

    static std::vector<RimCase*> selectedCases();
    static std::vector<RimCase*> allCases();

    // Case groups require the analysis models of the active oil field
    static bool                                         hasAnalysisModels();
    static std::optional<std::vector<RiaCaseGroupInfo>> caseGroups();

    // The statistics cases followed by the source cases of a group. Empty if the group does not exist.
    static std::vector<RimCase*> casesInGroup( int groupId );
};
