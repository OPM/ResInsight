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

#pragma once

//==================================================================================================
/// How the values of a result computed by ResInsight are organized, and thereby when they have to be
/// (re)computed
//==================================================================================================
enum class RigEclipseResultScope
{
    STATIC, // One set of values
    ALL_TIME_STEPS, // One set of values per time step, all computed in one go
    SINGLE_TIME_STEP // One set of values per time step, computed one time step at a time
};
