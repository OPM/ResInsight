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

#include <cstddef>

#include "RigEclipseResultCalculator.h"

class RigCaseCellResultsData;
class RigEclipseResultAddress;

//==================================================================================================
/// Decodes the AQUIFERN bitmask into riAQUIFERN (lowest aquifer number). The number of aquifers of a cell is
/// decoded, but is not available as a result. See AquiferNumberDecoding.md.
//==================================================================================================
class RigAquiferNumberResultCalculator : public RigEclipseResultCalculator
{
public:
    struct DecodedAquifers
    {
        int lowestAquiferNumber = 0; // 0 when no aquifer, negative for a numerical aquifer cell
        int aquiferCount        = 0;
    };

    ~RigAquiferNumberResultCalculator() override;
    bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const override;
    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const override;
    std::vector<Dependency> dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;

    static DecodedAquifers decode( double aquifernValue );
};
