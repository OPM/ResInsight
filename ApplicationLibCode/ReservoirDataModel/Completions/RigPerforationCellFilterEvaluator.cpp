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

#include "RigPerforationCellFilterEvaluator.h"

#include "RigCellFilterInterface.h"
#include "RigEclipseCaseData.h"
#include "RigGridBase.h"
#include "RigMainGrid.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigPerforationCellFilterEvaluator::RigPerforationCellFilterEvaluator( RigCellFilterInterface*   filter,
                                                                      const RigEclipseCaseData* caseData,
                                                                      size_t                    timeStepIndex )
    : m_filter( filter )
    , m_caseData( caseData )
    , m_timeStepIndex( timeStepIndex )
    , m_enabled( false )
    , m_rejectedCellCount( 0 )
{
    if ( m_filter && m_caseData && m_caseData->mainGrid() )
    {
        m_enabled = m_filter->isActive();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigPerforationCellFilterEvaluator::isEnabled() const
{
    return m_enabled;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigPerforationCellFilterEvaluator::includesGlobalCell( size_t globalCellIndex ) const
{
    if ( !m_enabled ) return true;

    const RigMainGrid* mainGrid = m_caseData->mainGrid();

    if ( globalCellIndex >= mainGrid->totalCellCount() )
    {
        ++m_rejectedCellCount;
        return false;
    }

    size_t             localCellIndex = 0;
    const RigGridBase* localGrid      = mainGrid->gridAndGridLocalIdxFromGlobalCellIdx( globalCellIndex, &localCellIndex );
    if ( !localGrid )
    {
        ++m_rejectedCellCount;
        return false;
    }

    const cvf::UByteArray* mask = maskForGrid( static_cast<int>( localGrid->gridIndex() ) );
    if ( !mask || localCellIndex >= mask->size() )
    {
        ++m_rejectedCellCount;
        return false;
    }

    const bool included = ( ( *mask )[localCellIndex] != 0 );
    if ( !included ) ++m_rejectedCellCount;
    return included;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigPerforationCellFilterEvaluator::rejectedCellCount() const
{
    return m_rejectedCellCount;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const cvf::UByteArray* RigPerforationCellFilterEvaluator::maskForGrid( int gridIndex ) const
{
    auto it = m_visibilityByGridIndex.find( gridIndex );
    if ( it != m_visibilityByGridIndex.end() ) return it->second.p();

    if ( !m_caseData || gridIndex < 0 || static_cast<size_t>( gridIndex ) >= m_caseData->gridCount() ) return nullptr;

    const RigGridBase* grid = m_caseData->grid( static_cast<size_t>( gridIndex ) );
    if ( !grid ) return nullptr;

    cvf::ref<cvf::UByteArray> mask = new cvf::UByteArray( grid->cellCount() );
    mask->setAll( 1 );
    m_filter->updateCellVisibility( mask.p(), grid, m_timeStepIndex, m_caseData->ownerCase() );
    auto inserted = m_visibilityByGridIndex.emplace( gridIndex, mask );
    return inserted.first->second.p();
}
