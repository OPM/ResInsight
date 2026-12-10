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

#pragma once

#include <QString>

class RigWellPath;
class RimEclipseCase;
class RimWellPath;

namespace RimWellPathTools
{
// Geometry of the well in the given case. Equal to wellPath->wellPathGeometry() except for a RimWellPathEnsemble,
// where the trajectory depends on the realization.
const RigWellPath* wellPathGeometry( const RimWellPath* wellPath, const RimEclipseCase* eclipseCase );

// Log a warning if the default trajectory is used for a realization of a well path ensemble, as when the geo-guided
// geometry could not be computed. Returns true if a warning was logged.
bool warnIfDefaultGeometryIsUsed( const RimWellPath* wellPath, const RimEclipseCase* eclipseCase, const QString& context );

// A lateral copies the geometry of the parent well up to the tie-in. The geometry of a well path ensemble depends on
// the realization, so a well path ensemble cannot be the parent of a lateral.
bool canHaveLaterals( const RimWellPath* wellPath );

// A well path ensemble references the grid ensemble, its data filters and its own perforation interval. These
// references are not restored when the well path is copied, so copy, paste and duplicate are not supported.
bool canBeCopied( const RimWellPath* wellPath );
} // namespace RimWellPathTools
