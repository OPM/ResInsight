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

#include "RiaSimWellInfo.h"

#include "RigEclipseCaseData.h"
#include "RigGridBase.h"
#include "Well/RigSimWellData.h"
#include "Well/RigWellResultFrame.h"
#include "Well/RigWellResultPoint.h"

#include "cvfCollection.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<QString> RiaSimWellInfo::wellNames( const RigEclipseCaseData& caseData )
{
    std::vector<QString> names;
    for ( const auto& well : caseData.wellResults() )
    {
        names.push_back( well->m_wellName );
    }
    return names;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::ref<RigSimWellData> RiaSimWellInfo::findWell( const RigEclipseCaseData& caseData, const QString& wellName )
{
    for ( const auto& well : caseData.wellResults() )
    {
        if ( well->m_wellName == wellName ) return well;
    }

    return cvf::ref<RigSimWellData>();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaSimWellStatus RiaSimWellInfo::status( const RigSimWellData& well, size_t timeStepIndex )
{
    RiaSimWellStatus status{ "NotDefined", false };

    if ( !well.hasWellResult( timeStepIndex ) ) return status;

    const RigWellResultFrame* frame = well.wellResultFrame( timeStepIndex );
    switch ( frame->productionType() )
    {
        case RiaDefines::WellProductionType::PRODUCER:
            status.type = "Producer";
            break;
        case RiaDefines::WellProductionType::OIL_INJECTOR:
            status.type = "OilInjector";
            break;
        case RiaDefines::WellProductionType::WATER_INJECTOR:
            status.type = "WaterInjector";
            break;
        case RiaDefines::WellProductionType::GAS_INJECTOR:
            status.type = "GasInjector";
            break;
        default:
            break;
    }

    status.isOpen = frame->isOpen();
    return status;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaSimWellCell> RiaSimWellInfo::cells( const RigEclipseCaseData& caseData, const RigSimWellData& well, size_t timeStepIndex )
{
    std::vector<RiaSimWellCell> result;

    if ( !well.hasWellResult( timeStepIndex ) ) return result;

    std::vector<const RigGridBase*> grids;
    caseData.allGrids( &grids );

    for ( const auto& branch : well.wellResultFrame( timeStepIndex )->wellResultBranches() )
    {
        for ( const RigWellResultPoint& point : branch.branchResultPoints() )
        {
            if ( !point.isCell() ) continue;

            const size_t gridIndex = point.gridIndex();
            if ( gridIndex >= grids.size() ) continue;

            size_t i = 0;
            size_t j = 0;
            size_t k = 0;
            if ( !grids[gridIndex]->ijkFromCellIndex( point.cellIndex(), &i, &j, &k ) ) continue;

            result.push_back( { i, j, k, gridIndex, point.isOpen(), point.branchId(), point.segmentId() } );
        }
    }

    return result;
}
