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

#include "RigEclipseResultAddress.h"

#include "cvfStructGrid.h"
#include "cvfVector3.h"

#include <QString>

#include <array>
#include <cstddef>
#include <span>

class RigActiveCellInfo;
class RigCaseCellResultsData;
class RigCell;

//==================================================================================================
/// Tools shared by the calculators of the transmissibility results computed by ResInsight
//==================================================================================================
namespace RigTransmissibilityCalcTools
{
// The I, J and K components of the transmissibility results, in this order
inline constexpr size_t COMPONENT_COUNT = 3;

std::array<QString, COMPONENT_COUNT> transmissibilityNames();
std::array<QString, COMPONENT_COUNT> permeabilityNames();
std::array<QString, COMPONENT_COUNT> riTransmissibilityNames();
std::array<QString, COMPONENT_COUNT> riMultiplierNames();
std::array<QString, COMPONENT_COUNT> riAreaNormalizedTransmissibilityNames();

cvf::StructGridInterface::FaceType positiveFace( size_t componentIndex );

// Index of the name in the names, or COMPONENT_COUNT if not found
size_t componentIndex( const std::array<QString, COMPONENT_COUNT>& names, const QString& name );

RigEclipseResultAddress staticAddress( const QString& resultName );

// True when TRANX, TRANY and TRANZ have a result entry
bool hasCompleteTransmissibilityResults( const RigCaseCellResultsData& resultsData );

// The riTRAN and riTRANbyArea results use the connection geometry of the cell faces on a fault, and riMULT is computed
// from riTRAN. Clears the values for the cells, so they are recomputed on next use. To be called when the faults of
// the grid are changed.
void clearResultsComputedFromFaults( RigCaseCellResultsData& resultsData );

void calculateConnectionGeometry( const RigCell&                     c1,
                                  const RigCell&                     c2,
                                  std::span<const cvf::Vec3d>        nodes,
                                  cvf::StructGridInterface::FaceType faceId,
                                  cvf::Vec3d*                        faceAreaVec );

double halfCellTransmissibility( double perm, double ntg, const cvf::Vec3d& centerToFace, const cvf::Vec3d& faceAreaVec );
double newtran( double cdarchy, double mult, double halfCellTrans, double neighborHalfCellTrans );
double riMult( double transResults, double riTransResults );

// Maps a reservoir cell index to the index of the value in a result. The index is undefined for cells without a value.
using ResultIndexFunction = size_t ( * )( const RigActiveCellInfo*, size_t );

size_t directReservoirCellIndex( const RigActiveCellInfo* activeCellinfo, size_t reservoirCellIndex );
size_t reservoirActiveCellIndex( const RigActiveCellInfo* activeCellinfo, size_t reservoirCellIndex );

// The index function for a result with values for the active cells only, or for all cells
ResultIndexFunction resultIndexFunction( bool isUsingGlobalActiveIndex );
} // namespace RigTransmissibilityCalcTools
