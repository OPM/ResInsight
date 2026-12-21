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

#include "cvfObject.h"

#include <QString>

#include <vector>

class RigEclipseCaseData;
class RigSimWellData;

//--------------------------------------------------------------------------------------------------
/// The type is one of NotDefined, Producer, OilInjector, WaterInjector and GasInjector
//--------------------------------------------------------------------------------------------------
struct RiaSimWellStatus
{
    QString type;
    bool    isOpen;
};

//--------------------------------------------------------------------------------------------------
/// A cell connected to a simulation well. All indices are 0-based.
//--------------------------------------------------------------------------------------------------
struct RiaSimWellCell
{
    size_t i;
    size_t j;
    size_t k;
    size_t gridIndex;
    bool   isOpen;
    int    branchId;
    int    segmentId;
};

//--------------------------------------------------------------------------------------------------
/// Simulation well data as exposed to scripting interfaces. Shared by the Octave socket interface and
/// the gRPC interface.
//--------------------------------------------------------------------------------------------------
class RiaSimWellInfo
{
public:
    static std::vector<QString>     wellNames( const RigEclipseCaseData& caseData );
    static cvf::ref<RigSimWellData> findWell( const RigEclipseCaseData& caseData, const QString& wellName );

    // Time step index is the index of the result time steps. Wells without data at the time step are
    // reported as NotDefined and closed.
    static RiaSimWellStatus status( const RigSimWellData& well, size_t timeStepIndex );

    // Cells of all branches at the time step. Empty if the well has no data at the time step.
    static std::vector<RiaSimWellCell> cells( const RigEclipseCaseData& caseData, const RigSimWellData& well, size_t timeStepIndex );
};
