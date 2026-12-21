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

#include "RiaPropertyCatalog.h"

#include "RigCaseCellResultsData.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaDefines::ResultCatType> RiaPropertyCatalog::listedCategories()
{
    return {
        RiaDefines::ResultCatType::DYNAMIC_NATIVE,
        RiaDefines::ResultCatType::SOURSIMRL,
        RiaDefines::ResultCatType::STATIC_NATIVE,
        RiaDefines::ResultCatType::GENERATED,
        RiaDefines::ResultCatType::INPUT_PROPERTY,
#ifdef USE_HDF5
        RiaDefines::ResultCatType::INJECTION_FLOODING,
#endif
    };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RiaPropertyCatalog::names( const RigCaseCellResultsData* results, RiaDefines::ResultCatType category )
{
    if ( !results ) return {};

    return results->resultNames( category );
}
