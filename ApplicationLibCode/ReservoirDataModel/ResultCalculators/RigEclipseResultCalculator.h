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

#include <cstddef>
#include <vector>

class RigCaseCellResultsData;

//==================================================================================================
///
//==================================================================================================
class RigEclipseResultCalculator
{
public:
    // How the values of a result are organized, and thereby when they have to be (re)computed
    enum class Scope
    {
        STATIC, // One set of values
        ALL_TIME_STEPS, // One set of values per time step, all computed in one go
        SINGLE_TIME_STEP // One set of values per time step, computed on request for one time step
    };

    struct Dependency
    {
        RigEclipseResultAddress address;
        bool                    isRequired = true;
    };

    RigEclipseResultCalculator( RigCaseCellResultsData& resultsData );
    virtual ~RigEclipseResultCalculator();

    virtual void checkAndCreatePlaceholderEntry( const RigEclipseResultAddress& resVarAddr );
    virtual bool isMatching( const RigEclipseResultAddress& resVarAddr ) const                = 0;
    virtual void calculate( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) = 0;

    // Results this calculator wants a placeholder entry for in the current case. Entries are created
    // only if missing, and are flagged as computed by ResInsight.
    virtual std::vector<RigEclipseResultAddress> providedResults() const;

    // Results that are loaded before calculate() is called for resVarAddr. A missing required
    // dependency skips the calculation.
    virtual std::vector<Dependency> dependencies( const RigEclipseResultAddress& resVarAddr ) const;

    virtual Scope scope() const;

protected:
    RigCaseCellResultsData* m_resultsData;
};
