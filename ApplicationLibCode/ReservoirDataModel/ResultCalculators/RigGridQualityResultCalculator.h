/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include <cstddef>

#include "RigEclipseResultCalculator.h"

#include <QString>

#include <map>
#include <set>
#include <tuple>

class RigCell;
class RigActiveCellInfo;

//==================================================================================================
///
//==================================================================================================
class RigGridQualityResultCalculator : public RigEclipseResultCalculator
{
public:
    ~RigGridQualityResultCalculator() override;
    bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const override;
    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const override;

    static void                                 calculateResults( RigCaseCellResultsData* data );
    static std::vector<RigEclipseResultAddress> createQcResultAddresses();

    using ResultEntry = std::set<std::tuple<size_t, size_t, size_t>>;

    static std::map<QString, ResultEntry> cellStatistics( RigCaseCellResultsData* data,
                                                          double                  sideAngleMax,
                                                          double                  sideAngleMin,
                                                          double                  topAngleMax,
                                                          double                  topAngleMin,
                                                          double                  maxPillarDeviation );

    static QStringList inactiveNncCellStatistics( RigCaseCellResultsData* data );
    static QStringList noCommonAreaNNCStatistics( RigCaseCellResultsData* data );

private:
    static int faulted( const RigCell& cell );
    static int negativeThickness( const RigCell& cell );
    static int isIsolated( const RigCell& cell, const RigActiveCellInfo* activeCellInfo );
    static int hasGapBelow( const RigCell& cell );

    static RigEclipseResultAddress createDoubleAddress( QString resultName );
    static RigEclipseResultAddress createIntegerAddress( QString resultName,
                                                         RiaDefines::ResultCatType resultType = RiaDefines::ResultCatType::QUALITY_CONTROL );
};
