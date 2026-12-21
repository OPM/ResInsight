/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2020-     Equinor ASA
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
//////////////////////////////////////////////////////////////////////////////////
#include "RiaGrpcSimulationWellService.h"

#include "RiaGrpcCallbacks.h"
#include "RiaGrpcHelper.h"
#include "RiaSimWellInfo.h"

#include "RigEclipseCaseData.h"
#include "RigGridBase.h"
#include "RigMainGrid.h"
#include "Well/RigEclipseWellLogExtractor.h"
#include "Well/RigSimWellData.h"
#include "Well/RigWellPath.h"
#include "Well/RigWellResultFrame.h"
#include "Well/RigWellResultPoint.h"

#include "RimCase.h"
#include "RimEclipseCase.h"

#include "cvfCollection.h"

using namespace rips;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcSimulationWellService::GetSimulationWellStatus( grpc::ServerContext*               context,
                                                                    const rips::SimulationWellRequest* request,
                                                                    rips::SimulationWellStatus*        reply )

{
    RimEclipseCase* eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( request->case_id() ) );
    if ( !eclipseCase )
    {
        return grpc::Status( grpc::NOT_FOUND, "Case not found" );
    }

    // First find the well result for the correct well
    cvf::ref<RigSimWellData> currentWellResult = findWellResult( eclipseCase, request->well_name() );
    if ( currentWellResult.isNull() )
    {
        return grpc::Status( grpc::NOT_FOUND, "Well not found" );
    }

    const RiaSimWellStatus status =
        RiaSimWellInfo::status( *currentWellResult, static_cast<size_t>( request->timestep() ) );

    reply->set_well_type( status.type.toStdString() );
    reply->set_is_open( status.isOpen );

    return grpc::Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcSimulationWellService::GetSimulationWellCells( grpc::ServerContext*               context,
                                                                   const rips::SimulationWellRequest* request,
                                                                   rips::SimulationWellCellInfoArray* reply )
{
    RimEclipseCase* eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( request->case_id() ) );
    if ( !eclipseCase )
    {
        return grpc::Status( grpc::NOT_FOUND, "Case not found" );
    }

    // First find the well result for the correct well
    cvf::ref<RigSimWellData> currentWellResult = findWellResult( eclipseCase, request->well_name() );
    if ( currentWellResult.isNull() )
    {
        return grpc::Status( grpc::NOT_FOUND, "Well not found" );
    }

    for ( const RiaSimWellCell& cell : RiaSimWellInfo::cells( *eclipseCase->eclipseCaseData(),
                                                              *currentWellResult,
                                                              static_cast<size_t>( request->timestep() ) ) )
    {
        rips::SimulationWellCellInfo* cellInfo = reply->add_data();

        Vec3i* ijk = new Vec3i;
        ijk->set_i( cell.i );
        ijk->set_j( cell.j );
        ijk->set_k( cell.k );

        cellInfo->set_allocated_ijk( ijk );
        cellInfo->set_grid_index( cell.gridIndex );
        cellInfo->set_is_open( cell.isOpen );
        cellInfo->set_branch_id( cell.branchId );
        cellInfo->set_segment_id( cell.segmentId );
    }

    return grpc::Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcSimulationWellService::GetPerfLength( grpc::ServerContext*               context,
                                                          const rips::SimulationWellRequest* request,
                                                          rips::SimulationWellPerfLength*    reply )
{
    RimEclipseCase* eclipseCase = dynamic_cast<RimEclipseCase*>( RiaGrpcHelper::findCase( request->case_id() ) );
    if ( !eclipseCase || !eclipseCase->eclipseCaseData() )
    {
        return grpc::Status( grpc::NOT_FOUND, "Case not found or invalid." );
    }

    cvf::ref<RigSimWellData> currentWellResult = findWellResult( eclipseCase, request->well_name() );
    if ( currentWellResult.isNull() )
    {
        return grpc::Status( grpc::NOT_FOUND, "Well not found" );
    }

    // check that the well is open and has valid cells for the requested timestep
    size_t tsIdx = static_cast<size_t>( request->timestep() );
    if ( !currentWellResult->hasWellResult( tsIdx ) || !currentWellResult->isOpen( tsIdx ) ||
         !currentWellResult->hasAnyValidCells( tsIdx ) )
    {
        reply->set_accumulated_length( 0.0 );
        return grpc::Status::OK;
    }

    auto wellPaths = eclipseCase->eclipseCaseData()->simulationWellBranches( QString::fromStdString( request->well_name() ),
                                                                             true /*incl cell centers*/,
                                                                             true /*auto detect branches*/ );
    auto   mainGrid   = eclipseCase->mainGrid();
    double perfLength = 0.0;

    for ( auto wellPath : wellPaths )
    {
        auto extractor =
            std::make_unique<RigEclipseWellLogExtractor>( eclipseCase->eclipseCaseData(), wellPath, request->well_name() );

        for ( const auto& info : extractor->cellIntersectionInfosAlongWellPath() )
        {
            size_t localCellIndex = 0;

            auto   localGrid = mainGrid->gridAndGridLocalIdxFromGlobalCellIdx( info.globCellIndex, &localCellIndex );
            size_t gridIndex = localGrid->gridId();

            auto wResCell =
                currentWellResult->wellResultFrame( tsIdx )->findResultCellWellHeadExcluded( gridIndex, localCellIndex );

            if ( wResCell.isValid() && wResCell.isOpen() )
            {
                perfLength += info.endMD - info.startMD;
            }
        }
    }

    reply->set_accumulated_length( perfLength );
    return grpc::Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::ref<RigSimWellData> RiaGrpcSimulationWellService::findWellResult( const RimEclipseCase* eclipseCase,
                                                                       const std::string&    wellName )
{
    if ( !eclipseCase->eclipseCaseData() ) return cvf::ref<RigSimWellData>();

    return RiaSimWellInfo::findWell( *eclipseCase->eclipseCaseData(), QString::fromStdString( wellName ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaGrpcCallbackInterface*> RiaGrpcSimulationWellService::createCallbacks()
{
    using Self = RiaGrpcSimulationWellService;

    return { new RiaGrpcUnaryCallback<Self, SimulationWellRequest, SimulationWellStatus>( this,
                                                                                          &Self::GetSimulationWellStatus,
                                                                                          &Self::RequestGetSimulationWellStatus ),
             new RiaGrpcUnaryCallback<Self, SimulationWellRequest, SimulationWellCellInfoArray>( this,
                                                                                                 &Self::GetSimulationWellCells,
                                                                                                 &Self::RequestGetSimulationWellCells ),
             new RiaGrpcUnaryCallback<Self, SimulationWellRequest, SimulationWellPerfLength>( this,
                                                                                              &Self::GetPerfLength,
                                                                                              &Self::RequestGetPerfLength ) };
}

static bool RiaGrpcSimulationWellService_init =
    RiaGrpcServiceFactory::instance()->registerCreator<RiaGrpcSimulationWellService>(
        typeid( RiaGrpcSimulationWellService ).hash_code() );
