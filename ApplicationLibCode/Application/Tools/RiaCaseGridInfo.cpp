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

#include "RiaCaseGridInfo.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"

#include "cafAssert.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaCaseGridInfo::RiaCaseGridInfo( const RigEclipseCaseData* caseData )
    : m_caseData( caseData )
{
    size_t globalCoarseningBoxCount = 0;
    for ( size_t gridIdx = 0; gridIdx < m_caseData->gridCount(); gridIdx++ )
    {
        m_globalCoarseningBoxIndexStart.push_back( globalCoarseningBoxCount );
        globalCoarseningBoxCount += m_caseData->grid( gridIdx )->coarseningBoxCount();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaCellDescriptor RiaCaseGridInfo::describeCell( size_t reservoirCellIndex ) const
{
    const RigCell& cell = m_caseData->mainGrid()->cell( reservoirCellIndex );
    RigGridBase*   grid = cell.hostGrid();
    CAF_ASSERT( grid != nullptr );

    RiaCellDescriptor descriptor{};
    descriptor.gridIndex = grid->gridIndex();

    if ( !grid->ijkFromCellIndex( cell.gridLocalCellIndex(), &descriptor.ijk[0], &descriptor.ijk[1], &descriptor.ijk[2] ) )
    {
        // Better to report an index than to get the returned tables skewed
        descriptor.ijk = { 0, 0, 0 };
    }

    if ( grid->isMainGrid() )
    {
        descriptor.parentGridIndex = grid->gridIndex();
        descriptor.parentIjk       = descriptor.ijk;
    }
    else
    {
        RigGridBase* parentGrid = static_cast<RigLocalGrid*>( grid )->parentGrid();
        CAF_ASSERT( parentGrid != nullptr );

        descriptor.parentGridIndex = parentGrid->gridIndex();
        if ( !parentGrid->ijkFromCellIndex( cell.parentCellIndex(), &descriptor.parentIjk[0], &descriptor.parentIjk[1], &descriptor.parentIjk[2] ) )
        {
            descriptor.parentIjk = { 0, 0, 0 };
        }
    }

    const size_t coarseningIdx = cell.coarseningBoxIndex();
    if ( coarseningIdx != cvf::UNDEFINED_SIZE_T )
    {
        descriptor.globalCoarseningBoxIndex = m_globalCoarseningBoxIndexStart[grid->gridIndex()] + coarseningIdx;
    }

    return descriptor;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaCellDescriptor> RiaCaseGridInfo::describeActiveCells( RiaDefines::PorosityModelType porosityModel ) const
{
    std::vector<RiaCellDescriptor> descriptors;

    const RigActiveCellInfo* activeCellInfo = m_caseData->activeCellInfo( porosityModel );
    if ( !activeCellInfo ) return descriptors;

    descriptors.reserve( activeCellInfo->reservoirActiveCellCount() );

    const size_t cellCount = m_caseData->mainGrid()->totalCellCount();
    for ( size_t cellIdx = 0; cellIdx < cellCount; ++cellIdx )
    {
        if ( activeCellInfo->isActive( ReservoirCellIndex( cellIdx ) ) )
        {
            descriptors.push_back( describeCell( cellIdx ) );
        }
    }

    return descriptors;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaCoarseningBox> RiaCaseGridInfo::coarseningBoxes() const
{
    std::vector<RiaCoarseningBox> boxes;

    for ( size_t gridIdx = 0; gridIdx < m_caseData->gridCount(); gridIdx++ )
    {
        const RigGridBase* grid = m_caseData->grid( gridIdx );
        for ( size_t boxIdx = 0; boxIdx < grid->coarseningBoxCount(); boxIdx++ )
        {
            RiaCoarseningBox box{};
            grid->coarseningBox( boxIdx, &box.min[0], &box.max[0], &box.min[1], &box.max[1], &box.min[2], &box.max[2] );
            boxes.push_back( box );
        }
    }

    return boxes;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::array<size_t, 3>> RiaCaseGridInfo::gridDimensions() const
{
    std::vector<const RigGridBase*> grids;
    m_caseData->allGrids( &grids );

    std::vector<std::array<size_t, 3>> dimensions;
    for ( const RigGridBase* grid : grids )
    {
        dimensions.push_back( { grid->cellCountI(), grid->cellCountJ(), grid->cellCountK() } );
    }

    return dimensions;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<std::vector<QDateTime>> RiaCaseGridInfo::timeStepDates( const RigEclipseCaseData* caseData )
{
    if ( !caseData ) return std::nullopt;

    const RigCaseCellResultsData* results = caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    if ( !results ) return std::nullopt;

    RigEclipseResultAddress addrToMaxTimeStepCountResult;
    results->maxTimeStepCount( &addrToMaxTimeStepCountResult );
    if ( !addrToMaxTimeStepCountResult.isValid() ) return std::nullopt;

    return results->timeStepDates( addrToMaxTimeStepCountResult );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<std::vector<double>> RiaCaseGridInfo::daysSinceStart( const RigEclipseCaseData* caseData )
{
    if ( !caseData ) return std::nullopt;

    const RigCaseCellResultsData* results = caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    if ( !results ) return std::nullopt;

    RigEclipseResultAddress addrToMaxTimeStepCountResult;
    results->maxTimeStepCount( &addrToMaxTimeStepCountResult );
    if ( !addrToMaxTimeStepCountResult.isValid() ) return std::nullopt;

    return results->daysSinceSimulationStart( addrToMaxTimeStepCountResult );
}
