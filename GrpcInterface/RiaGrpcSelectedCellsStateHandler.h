/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025     Equinor ASA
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
#pragma once

#include "Case.grpc.pb.h"

#include "RiaGridPropertyReader.h"
#include "RiaGrpcServiceInterface.h"

#include <array>
#include <optional>
#include <vector>

namespace rips
{
class CaseRequest;
} // namespace rips

class RimEclipseCase;

//==================================================================================================
//
// State handler for streaming of selected cells
//
//==================================================================================================
class RiaGrpcSelectedCellsStateHandler
{
    using Status = grpc::Status;

public:
    RiaGrpcSelectedCellsStateHandler();

    Status init( const rips::CaseRequest* request );
    Status assignReply( rips::SelectedCells* reply );

protected:
    const rips::CaseRequest*                          m_request;
    RimEclipseCase*                                   m_eclipseCase;
    std::vector<RiaGridCellRef>                       m_cells;
    std::vector<std::optional<std::array<size_t, 3>>> m_ijk;
    size_t                                            m_currentItem;
};
