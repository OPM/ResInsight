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

#include "RiaDefines.h"

#include <QStringList>

#include <vector>

class RigCaseCellResultsData;

//--------------------------------------------------------------------------------------------------
/// Discovery of the cell properties available in a case. Shared by the Octave socket interface and
/// the gRPC interface.
//--------------------------------------------------------------------------------------------------
class RiaPropertyCatalog
{
public:
    // The result categories that are listed when all properties are requested, in listing order
    static std::vector<RiaDefines::ResultCatType> listedCategories();

    // Names of the results in one category. Empty if there are no results.
    static QStringList names( const RigCaseCellResultsData* results, RiaDefines::ResultCatType category );
};
