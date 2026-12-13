/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026-     Equinor ASA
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

#include "RigEclipseResultCalculator.h"

#include <QString>

#include <vector>

//==================================================================================================
/// A combined result shows the values of its components on the cell faces. It has no values of its own,
/// the values of the components are loaded when the combined result is requested.
//==================================================================================================
class RigCombinedResultCalculator : public RigEclipseResultCalculator
{
public:
    struct CombinedResult
    {
        RigEclipseResultAddress              address;
        std::vector<RigEclipseResultAddress> components;
    };

    bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const override;

    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const override;
    std::vector<Dependency> dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;

protected:
    virtual std::vector<CombinedResult> combinedResults() const = 0;

    static CombinedResult createCombinedResult( RiaDefines::ResultCatType   resultCatType,
                                                const QString&              combinedName,
                                                const std::vector<QString>& componentNames );
};

//==================================================================================================
/// TRANXYZ and MULTXYZ
//==================================================================================================
class RigCombinedStaticResultCalculator : public RigCombinedResultCalculator
{
protected:
    std::vector<CombinedResult> combinedResults() const override;
};

//==================================================================================================
/// The combined flux results for water, oil and gas
//==================================================================================================
class RigCombinedFluxResultCalculator : public RigCombinedResultCalculator
{
public:
    Scope scope() const override;

protected:
    std::vector<CombinedResult> combinedResults() const override;
};
