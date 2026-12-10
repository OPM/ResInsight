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

#include "RimcWellPathEnsemble.h"

#include "RimWellPathEnsemble.h"

#include "cafPdmFieldScriptingCapability.h"

CAF_PDM_OBJECT_METHOD_SOURCE_INIT( RimWellPathEnsemble, RimcWellPathEnsemble_compute, "Compute" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimcWellPathEnsemble_compute::RimcWellPathEnsemble_compute( caf::PdmObjectHandle* self )
    : caf::PdmVoidObjectMethod( self )
{
    CAF_PDM_InitObject( "Compute",
                        "",
                        "",
                        "Compute the geo-guided well path geometry for each realization of the grid ensemble using the "
                        "current settings and default well targets. Fails if the geometry could not be computed for any realization. "
                        "The default trajectory is used for realizations where the computation fails, and the failures are logged." );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<caf::PdmObjectHandle*, QString> RimcWellPathEnsemble_compute::execute()
{
    auto* wellPath = self<RimWellPathEnsemble>();
    if ( !wellPath ) return std::unexpected( "No well path ensemble" );

    if ( auto result = wellPath->compute(); !result ) return std::unexpected( result.error() );

    return nullptr;
}
