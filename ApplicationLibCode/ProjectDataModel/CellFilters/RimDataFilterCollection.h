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

#include "RimCellFilter.h"

#include "cafPdmObjectCollection.h"
#include "cafPdmPtrField.h"
#include "cafSignal.h"

class RimCase;
class RimCellRangeFilter;
class RimCombinedFilter;
class RimEclipsePropertyFilter;
class RimFormationFilter;

//==================================================================================================
/// Case-level container of data filters. Filters configured here are shared by all views of the
/// owning case via per-view RimDataFilterInView wrappers, which expose an independent on/off
/// toggle without duplicating filter configuration. Mode-less: combine semantics live in
/// RimCombinedFilter children when needed.
//==================================================================================================
class RimDataFilterCollection : public caf::PdmObjectCollection<RimCellFilter>
{
    CAF_PDM_HEADER_INIT;

public:
    caf::Signal<> filtersChanged; // add / remove / reorder / child changed
    // A filter of the collection has changed, or has replaced the filters combined into it. Sent before filtersChanged.
    caf::Signal<const RimCellFilter*> filterChanged;

    RimDataFilterCollection();
    ~RimDataFilterCollection() override;

    void     setCase( RimCase* srcCase );
    RimCase* ownerCase() const;

    std::vector<RimCellFilter*> filters() const { return items(); }
    void                        addFilter( RimCellFilter* f ) { addItem( f ); }
    void                        removeFilter( RimCellFilter* f );

    bool shouldBeVisibleInTree() const { return !filters().empty(); }

    // True for the collection owned by a grid ensemble, whose filters are always checked.
    bool isEnsembleLevel() const;

    RimEclipsePropertyFilter* addNewPropertyFilter();
    RimFormationFilter*       addNewFormationFilter();
    RimCellRangeFilter*       addNewRangeFilter();
    RimCombinedFilter*        addNewCombinedFilter();

    // Moves the given direct children of this collection into a new combined filter that replaces them.
    // Fields referring to a moved filter are re-pointed to the combined filter.
    // Returns nullptr if fewer than two of the filters are direct children.
    RimCombinedFilter* combineFilters( const std::vector<RimCellFilter*>& filtersToCombine );

    bool hasActiveFilters() const;

    void loadAndInitializeFilters();

    void appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const override;

protected:
    void onItemsChanged() override;
    void onChildDeleted( caf::PdmChildArrayFieldHandle* childArray, std::vector<caf::PdmObjectHandle*>& referringObjects ) override;
    void initAfterRead() override;
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;

private:
    void connectChildSignal( RimCellFilter* child );
    void onChildFilterChanged( const caf::SignalEmitter* emitter );
    void updateOwnerEditors();

    caf::PdmPtrField<RimCase*> m_srcCase;
};
