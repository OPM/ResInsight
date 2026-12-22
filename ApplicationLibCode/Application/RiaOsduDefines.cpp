/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2024- Equinor ASA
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

#include "RiaOsduDefines.h"

#include <QDir>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaOsduDefines::osduFieldKind()
{
    // Accept all 1.x versions, as records can be upgraded on the server. A search for an outdated version returns no hits and no error.
    // Field 1.1.0 only adds properties compared to 1.0.0:
    //   data.SpatialLocation.AsIngestedCoordinates.VerticalUnitID
    //   data.TechnicalAssurances
    return "osdu:wks:master-data--Field:1.*.*";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaOsduDefines::osduWellKind()
{
    return "osdu:wks:master-data--Well:1.*.*";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaOsduDefines::osduWellboreKind()
{
    return "osdu:wks:master-data--Wellbore:1.*.*";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaOsduDefines::osduWellboreTrajectoryKind()
{
    return "osdu:wks:work-product-component--WellboreTrajectory:1.*.*";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaOsduDefines::osduWellLogKind()
{
    return "osdu:wks:work-product-component--WellLog:1.*.*";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaOsduDefines::tokenPath()
{
    QString homePath = QDir::homePath();
    return homePath + "/.resinsight/osdu_token.json";
}
