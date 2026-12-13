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

class RimEclipseCase;

//==================================================================================================
/// Completion type of the cells intersected by well paths and completions, for each time step
//==================================================================================================
class RigCompletionTypeResultCalculator : public RigEclipseResultCalculator
{
public:
    bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const override;

    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const override;
    Scope                                scope() const override;
    QString                              progressTitle() const override;

    // Computes the values of one frame, unless the frame already has values
    static void calculateFrame( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t frameIndex );

private:
    static void triggerGeneratedPermeabilityCalculations( RimEclipseCase* eclipseCase );
};

//==================================================================================================
/// Completion type as one set of values independent of the simulation time steps, available when only
/// the grid geometry is loaded (no restart data). See issue #14127.
//==================================================================================================
class RigStaticCompletionTypeResultCalculator : public RigEclipseResultCalculator
{
public:
    bool isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const override;
    void calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const override;

    std::vector<RigEclipseResultAddress> providedResults( const RigCaseCellResultsData& resultsData ) const override;
    QString                              progressTitle() const override;
};
