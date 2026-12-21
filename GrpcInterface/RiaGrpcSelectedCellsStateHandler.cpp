/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2019-     Equinor ASA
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
#include "RiaGrpcSelectedCellsStateHandler.h"

#include "RiaGrpcCallbacks.h"
#include "RiaGrpcHelper.h"
#include "RiaSelectedCellTools.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"

#include "RimEclipseCase.h"
#include "RimEclipseResultDefinition.h"

#include "Riu3dSelectionManager.h"

#include <array>

using namespace rips;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaGrpcSelectedCellsStateHandler::RiaGrpcSelectedCellsStateHandler()
    : m_request( nullptr )
    , m_eclipseCase( nullptr )
    , m_currentItem( 0u )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Status RiaGrpcSelectedCellsStateHandler::init( const rips::CaseRequest* request )
{
    CAF_ASSERT( request );
    m_request = request;

    RimCase* rimCase = RiaGrpcHelper::findCase( m_request->id() );
    m_eclipseCase    = dynamic_cast<RimEclipseCase*>( rimCase );

    if ( !m_eclipseCase )
    {
        return grpc::Status( grpc::NOT_FOUND, "Eclipse Case not found" );
    }

    if ( !m_eclipseCase->eclipseCaseData() || !m_eclipseCase->eclipseCaseData()->mainGrid() )
    {
        return grpc::Status( grpc::NOT_FOUND, "Eclipse Case Data not found" );
    }

    // Only eclipse cases are currently supported. The selection and the cell indices are read once, so a change
    // of selection or case does not affect a running stream.
    m_cells = RiaSelectedCellTools::eclipseCells( m_eclipseCase );

    m_ijk.clear();
    m_ijk.reserve( m_cells.size() );
    for ( const RiaGridCellRef& cellRef : m_cells )
    {
        m_ijk.push_back( RiaSelectedCellTools::ijk( m_eclipseCase->eclipseCaseData(), cellRef ) );
    }

    return grpc::Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcSelectedCellsStateHandler::assignReply( rips::SelectedCells* reply )
{
    const size_t packageSize    = RiaGrpcHelper::numberOfDataUnitsInPackage( sizeof( rips::SelectedCell ) );
    size_t       indexInPackage = 0u;
    reply->mutable_cells()->Reserve( (int)packageSize );
    for ( ; indexInPackage < packageSize && m_currentItem < m_cells.size(); ++indexInPackage, ++m_currentItem )
    {
        const RiaGridCellRef& cellRef = m_cells[m_currentItem];
        const auto&           ijk     = m_ijk[m_currentItem];

        rips::SelectedCell* cell = reply->add_cells();
        cell->set_grid_index( cellRef.gridIndex );

        // Cells outside the grid are reported with index -1
        rips::Vec3i* ijkMessage = new rips::Vec3i;
        ijkMessage->set_i( ijk ? (int)( *ijk )[0] : -1 );
        ijkMessage->set_j( ijk ? (int)( *ijk )[1] : -1 );
        ijkMessage->set_k( ijk ? (int)( *ijk )[2] : -1 );
        cell->set_allocated_ijk( ijkMessage );
    }

    if ( indexInPackage > 0u )
    {
        return Status::OK;
    }
    return Status( grpc::OUT_OF_RANGE, "We've reached the end. This is not an error but means transmission is finished" );
}
