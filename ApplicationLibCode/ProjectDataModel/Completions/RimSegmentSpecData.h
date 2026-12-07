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
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
//  FOR A PARTICULAR PURPOSE.
//
//  See the GNU General Public License at <http://www.gnu.org/licenses/gpl.html>
//  for more details.
//
/////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "RimCompletionEnums.h"

//--------------------------------------------------------------------------------------------------
/// Well level WELSEGS/COMPSEGS settings of a multi segment well, set by SEGMENTSPEC events
//--------------------------------------------------------------------------------------------------
struct RimSegmentSpecData
{
    RimCompletionEnums::PressureDropType   pressureDrop                        = RimCompletionEnums::PressureDropType::HYDROSTATIC_FRICTION;
    RimCompletionEnums::LengthAndDepthType lengthAndDepth                      = RimCompletionEnums::LengthAndDepthType::ABS;
    bool                                   exportCompsegsSegmentNumber         = false;
    bool                                   singleSegmentBeforeFirstPerforation = false;
    bool                                   singleSegmentAfterLastPerforation   = false;
};
