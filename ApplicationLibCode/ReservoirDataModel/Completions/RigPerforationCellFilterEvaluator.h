/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026- Equinor ASA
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

#include "cvfArray.h"
#include "cvfObject.h"

#include <cstddef>
#include <map>

class RigCellFilterInterface;
class RigEclipseCaseData;

//==================================================================================================
///
/// Adapter that evaluates a single cell filter against global Eclipse cell indices on behalf of
/// the COMPDAT and MSW perforation exporters and the perforation visualization. Per-grid visibility masks are built lazily and
/// cached, so repeated lookups inside a per-cell loop are a single byte test.
///
/// The filter is evaluated against the results of the case owning `caseData`, also when the filter
/// belongs to another case. Time-dependent filters are evaluated at `timeStepIndex`.
///
//==================================================================================================
class RigPerforationCellFilterEvaluator
{
public:
    RigPerforationCellFilterEvaluator( RigCellFilterInterface* filter, const RigEclipseCaseData* caseData, size_t timeStepIndex );

    // True if a non-null and active filter is attached. When false, includesGlobalCell()
    // always returns true and callers can skip the per-cell test entirely.
    bool isEnabled() const;

    bool includesGlobalCell( size_t globalCellIndex ) const;

    // Number of cells rejected by includesGlobalCell() since construction. Used by callers to
    // report when a filter fully suppresses a perforation interval.
    size_t rejectedCellCount() const;

private:
    const cvf::UByteArray* maskForGrid( int gridIndex ) const;

    RigCellFilterInterface*   m_filter;
    const RigEclipseCaseData* m_caseData;
    size_t                    m_timeStepIndex;
    bool                      m_enabled;

    mutable std::map<int, cvf::ref<cvf::UByteArray>> m_visibilityByGridIndex;
    mutable size_t                                   m_rejectedCellCount;
};
