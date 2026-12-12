/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2023-     Equinor ASA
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

#include "RigEclipseResultAddress.h"
#include "RigEclipseResultScope.h"

#include <QString>

#include <cstddef>
#include <vector>

class RigCaseCellResultsData;

//==================================================================================================
///
//==================================================================================================
class RigEclipseResultCalculator
{
public:
    using Scope = RigEclipseResultScope;

    struct Dependency
    {
        RigEclipseResultAddress address;
        bool                    isRequired = true;
    };

    virtual ~RigEclipseResultCalculator();

    // Calculators are stateless. The results data they operate on is passed to each call.
    // The time step index is used by calculators with scope SINGLE_TIME_STEP, and is 0 for the other scopes.
    virtual bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const = 0;
    //
    // TODO: Some calculators also write values for the non-neighbor connections directly to RigNNCData (riTRANXYZ,
    // riMULTXYZ, riTRANXYZbyArea and the Allan results). These values are not known to RigCaseCellResultsData, so
    // they are not covered by the data-present check or by the invalidation of dependent results. Refactor
    // RigNNCData so the results for the non-neighbor connections can be handled as outputs of a calculator.
    virtual void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) = 0;

    // Results this calculator wants a placeholder entry for in the current case. Entries are created
    // only if missing, and are flagged as computed by ResInsight.
    virtual std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const;

    // Results that are loaded before calculate() is called for resVarAddr. A missing required
    // dependency skips the calculation.
    virtual std::vector<Dependency> dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const;

    virtual Scope scope() const;

    // Title of the progress shown when the result is computed for all time steps. No progress is shown if empty.
    virtual QString progressTitle() const;
};
