/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RimWellPathTools.h"

#include "RiaLogging.h"

#include "RimEclipseCase.h"
#include "RimWellPath.h"
#include "RimWellPathEnsemble.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigWellPath* RimWellPathTools::wellPathGeometry( const RimWellPath* wellPath, const RimEclipseCase* eclipseCase )
{
    if ( !wellPath ) return nullptr;

    if ( auto ensemble = dynamic_cast<const RimWellPathEnsemble*>( wellPath ) )
    {
        return ensemble->realizationGeometry( eclipseCase );
    }

    return wellPath->wellPathGeometry();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathTools::warnIfDefaultGeometryIsUsed( const RimWellPath* wellPath, const RimEclipseCase* eclipseCase, const QString& context )
{
    auto ensemble = dynamic_cast<const RimWellPathEnsemble*>( wellPath );
    if ( !ensemble || !eclipseCase ) return false;

    auto reason = ensemble->defaultGeometryReason( eclipseCase );
    if ( !reason ) return false;

    RiaLogging::warning( QString( "%1: Well path ensemble '%2' uses the default trajectory for '%3'. %4" )
                             .arg( context, ensemble->name(), eclipseCase->caseUserDescription(), *reason )
                             .toStdString() );
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathTools::canHaveLaterals( const RimWellPath* wellPath )
{
    return wellPath && dynamic_cast<const RimWellPathEnsemble*>( wellPath ) == nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathTools::canBeCopied( const RimWellPath* wellPath )
{
    return wellPath && dynamic_cast<const RimWellPathEnsemble*>( wellPath ) == nullptr;
}
