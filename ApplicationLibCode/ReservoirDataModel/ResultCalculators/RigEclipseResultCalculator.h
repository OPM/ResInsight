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
class RigEclipseCaseData;

//==================================================================================================
/// Base class for the results computed by ResInsight
///
/// TODO: Some calculators also write values for the non-neighbor connections directly to RigNNCData (riTRANXYZ,
/// riMULTXYZ, riTRANXYZbyArea and the Allan results). These values are not known to RigCaseCellResultsData, so
/// they are not covered by the data-present check or by the invalidation of dependent results. Refactor
/// RigNNCData so the results for the non-neighbor connections can be handled as outputs of a calculator.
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

    // Calculators are stateless, and one instance is shared by all cases. The results data they operate on is
    // passed to each call.
    // The time step index is used by calculators with scope SINGLE_TIME_STEP, and is 0 for the other scopes.
    virtual bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const = 0;
    virtual void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const = 0;

    // Results this calculator wants a placeholder entry for in the current case. Entries are created
    // only if missing, and are flagged as computed by ResInsight.
    virtual std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const;

    // Results that are loaded before calculate() is called for resVarAddr. A missing required
    // dependency skips the calculation.
    virtual std::vector<Dependency> dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const;

    virtual Scope scope() const;

    // Title of the progress shown when the result is computed for all time steps. No progress is shown if empty.
    virtual QString progressTitle() const;

protected:
    // Access to the values stored in RigCaseCellResultsData. The calculators use these functions, and are not
    // friends of RigCaseCellResultsData.
    //
    // Creating an entry can move the values of all results. Call ensureOutputEntries() for all the results computed
    // by the calculator before taking references to input or output values.

    // Finds or creates the entries. A created entry is flagged as computed by ResInsight.
    static void ensureOutputEntries( RigCaseCellResultsData& resultsData, const std::vector<RigEclipseResultAddress>& addresses );

    // The values for all time steps of a result computed by the calculator. The entry is created if missing.
    static std::vector<std::vector<double>>& outputTimeSteps( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& address );

    // The values for one time step of a result computed by the calculator. The time step is allocated if missing.
    static std::vector<double>&
        outputValues( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& address, size_t timeStepIndex = 0 );

    // The values for one time step of an input, or nullptr if the result has no values for the time step. The input
    // must be loaded, either as a dependency or by the calculator.
    static const std::vector<double>*
        inputValues( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& address, size_t timeStepIndex = 0 );

    static const RigEclipseCaseData* eclipseCaseData( const RigCaseCellResultsData& resultsData );
    static RigEclipseCaseData*       eclipseCaseData( RigCaseCellResultsData& resultsData );
};
