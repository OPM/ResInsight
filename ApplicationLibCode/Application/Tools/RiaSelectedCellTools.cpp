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

#include "RiaSelectedCellTools.h"

#include "RigEclipseCaseData.h"
#include "RigGridBase.h"

#include "RimEclipseCase.h"
#include "RimEclipseResultDefinition.h"

#include "Riu3dSelectionManager.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaGridCellRef> RiaSelectedCellTools::eclipseCells( const RimEclipseCase* eclipseCase )
{
    std::vector<RiaGridCellRef> cells;
    if ( !eclipseCase ) return cells;

    std::vector<RiuSelectionItem*> items;
    Riu3dSelectionManager::instance()->selectedItems( items );

    for ( const RiuSelectionItem* item : items )
    {
        if ( item->type() != RiuSelectionItem::ECLIPSE_SELECTION_OBJECT ) continue;

        const auto* eclipseItem = static_cast<const RiuEclipseSelectionItem*>( item );
        if ( !eclipseItem->m_resultDefinition || !eclipseItem->m_resultDefinition->eclipseCase() ) continue;

        if ( eclipseItem->m_resultDefinition->eclipseCase()->caseId() == eclipseCase->caseId() )
        {
            cells.push_back( { eclipseItem->m_gridIndex, eclipseItem->m_gridLocalCellIndex } );
        }
    }

    return cells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<std::array<size_t, 3>> RiaSelectedCellTools::ijk( const RigEclipseCaseData* caseData, const RiaGridCellRef& cell )
{
    if ( !caseData || cell.gridIndex >= caseData->gridCount() ) return std::nullopt;

    std::array<size_t, 3> values{ 0, 0, 0 };
    if ( !caseData->grid( cell.gridIndex )->ijkFromCellIndex( cell.gridLocalCellIndex, &values[0], &values[1], &values[2] ) )
    {
        return std::nullopt;
    }

    return values;
}
