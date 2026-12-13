/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2024-     Equinor ASA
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
#include <functional>

#include "RigEclipseResultCalculator.h"

class RigCaseCellResultsData;
class RigEclipseResultAddress;

//==================================================================================================
///
//==================================================================================================
class RigPorvSoilSgasResultCalculator : public RigEclipseResultCalculator
{
public:
    ~RigPorvSoilSgasResultCalculator() override;
    bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const override;
    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const override;
    std::vector<Dependency> dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    Scope scope() const override;

private:
    static void calculateProduct( RigCaseCellResultsData&        resultsData,
                                  const RigEclipseResultAddress& in1Addr,
                                  const RigEclipseResultAddress& in2Addr,
                                  const RigEclipseResultAddress& outAddr );
    static void calculateSum( RigCaseCellResultsData&        resultsData,
                              const RigEclipseResultAddress& in1Addr,
                              const RigEclipseResultAddress& in2Addr,
                              const RigEclipseResultAddress& outAddr );
    static void calculate( RigCaseCellResultsData&                 resultsData,
                           const RigEclipseResultAddress&          in1Addr,
                           const RigEclipseResultAddress&          in2Addr,
                           const RigEclipseResultAddress&          outAddr,
                           std::function<double( double, double )> operation );
};
