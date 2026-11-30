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

#include "RimDataFilterCollection.h"

#include "Polygons/RimPolygon.h"
#include "Polygons/RimPolygonCollection.h"

#include "RimCase.h"
#include "RimCellRangeFilter.h"
#include "RimCombinedFilter.h"
#include "RimDataFilterInView.h"
#include "RimEclipsePropertyFilter.h"
#include "RimEclipseResultDefinition.h"
#include "RimFormationFilter.h"
#include "RimReservoirGridEnsemble.h"
#include "RimTools.h"

#include "cafCmdFeatureMenuBuilder.h"
#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"
#include "cafPdmPtrField.h"

#include <algorithm>

CAF_PDM_SOURCE_INIT( RimDataFilterCollection, "DataFilterCollection" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimDataFilterCollection::RimDataFilterCollection()
    : filtersChanged( this )
    , filterChanged( this )
{
    CAF_PDM_InitScriptableObject( "Data Filters", ":/CellFilter.png" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_items, "Filters", "Filters" );

    CAF_PDM_InitFieldNoDefault( &m_srcCase, "SourceCase", "Source Case" );
    m_srcCase.uiCapability()->setUiHidden( true );
    m_srcCase.xmlCapability()->disableIO();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimDataFilterCollection::~RimDataFilterCollection() = default;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::setCase( RimCase* srcCase )
{
    m_srcCase = srcCase;
    for ( RimCellFilter* child : items() )
    {
        if ( child ) child->setCase( srcCase );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCase* RimDataFilterCollection::ownerCase() const
{
    if ( m_srcCase() ) return m_srcCase();
    return firstAncestorOfType<RimCase>();
}

//--------------------------------------------------------------------------------------------------
/// Programmatic removal path: deleteItem in the templated base does not call onItemsChanged, so
/// we send filtersChanged ourselves. UI-driven detachment routes through onChildDeleted instead.
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::removeFilter( RimCellFilter* f )
{
    if ( !f ) return;
    deleteItem( f );
    filtersChanged.send();
    updateOwnerEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimEclipsePropertyFilter* RimDataFilterCollection::addNewPropertyFilter()
{
    auto* propertyFilter = new RimEclipsePropertyFilter();
    addFilter( propertyFilter );
    if ( firstAncestorOfType<RimReservoirGridEnsemble>() ) propertyFilter->setToDefaultValues();
    return propertyFilter;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimFormationFilter* RimDataFilterCollection::addNewFormationFilter()
{
    auto* formationFilter = new RimFormationFilter();
    addFilter( formationFilter );
    formationFilter->setCase( ownerCase() );
    formationFilter->setToFormationNames();
    updateConnectedEditors();
    return formationFilter;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCellRangeFilter* RimDataFilterCollection::addNewRangeFilter()
{
    // No setDefaultValues call: it asserts on a Rim3dView ancestor, which the case-level
    // collection does not have. Constructor defaults (1,1,1,1,1,1) are used as-is.
    auto* rangeFilter = new RimCellRangeFilter();
    addFilter( rangeFilter );
    return rangeFilter;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCombinedFilter* RimDataFilterCollection::addNewCombinedFilter()
{
    auto* combined = new RimCombinedFilter();
    addFilter( combined );
    return combined;
}

//--------------------------------------------------------------------------------------------------
/// The selected filters are detached from this collection (not deleted) and re-parented under the
/// new combined filter, which takes the position of the first of them. Nested filters of a
/// selected combined filter are left in place.
//--------------------------------------------------------------------------------------------------
RimCombinedFilter* RimDataFilterCollection::combineFilters( const std::vector<RimCellFilter*>& filtersToCombine )
{
    const std::vector<RimCellFilter*> existing = items();

    std::vector<RimCellFilter*> children;
    for ( RimCellFilter* candidate : existing )
    {
        if ( std::find( filtersToCombine.begin(), filtersToCombine.end(), candidate ) != filtersToCombine.end() )
            children.push_back( candidate );
    }
    if ( children.size() < 2 ) return nullptr;

    auto* combined = new RimCombinedFilter();
    combined->setCase( ownerCase() );
    insertItem( children.front(), combined );

    for ( RimCellFilter* child : children )
    {
        // Other objects (e.g. contour maps and perforation intervals) referring to a moved filter
        // would otherwise end up pointing to a nested filter that cannot be selected in the UI.
        // The view wrappers keep referring to their source filter.
        for ( caf::PdmFieldHandle* referringField : child->referringPtrFields() )
        {
            if ( dynamic_cast<RimDataFilterInView*>( referringField->ownerObject() ) ) continue;

            if ( auto* ptrField = dynamic_cast<caf::PdmPtrField<RimCellFilter*>*>( referringField ) )
            {
                ptrField->setValue( combined );
                if ( auto* owner = referringField->ownerObject() ) owner->uiCapability()->updateConnectedEditors();
            }
        }

        child->filterChanged.disconnect( this );
        m_items.removeChild( child );
        combined->addFilter( child );
    }

    // The objects referring to the combined filters now refer to the combined filter
    filterChanged.send( combined );
    onItemsChanged();
    updateConnectedEditors();
    return combined;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimDataFilterCollection::hasActiveFilters() const
{
    for ( RimCellFilter* filter : items() )
    {
        if ( filter && filter->isActive() ) return true;
    }
    return false;
}

//--------------------------------------------------------------------------------------------------
/// Populate per-filter caches that depend on case data (e.g. the formation-name category list for
/// property filters). PDM's initAfterRead runs during XML deserialization, before the grid and
/// formation names are loaded, so categories cannot be resolved there. Without this pass a saved
/// FORMATION_NAMES selection has its value preserved but no options list to render against — the
/// selection only appears after the user toggles the filter (which routes through fieldChangedByUi
/// → computeResultValueRange). See OPM/ResInsight#14022.
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::loadAndInitializeFilters()
{
    for ( auto* propertyFilter : descendantsIncludingThisOfType<RimEclipsePropertyFilter>() )
    {
        propertyFilter->resultDefinition()->loadResult();
        propertyFilter->computeResultValueRange();
    }
}

//--------------------------------------------------------------------------------------------------
/// Hook from caf::PdmObjectCollection<T>: invoked after addItem / insertItem and on UI-driven
/// changes to m_items. caf::Signal::connect silently skips a re-connect when the same observer
/// is already registered (cafSignal.h:141), so iterating over all items each time is safe.
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::onItemsChanged()
{
    for ( RimCellFilter* child : items() )
    {
        connectChildSignal( child );
        if ( child && m_srcCase() ) child->setCase( m_srcCase() );
    }
    filtersChanged.send();

    // The collection node can be hidden from the owner's tree while empty (see shouldBeVisibleInTree),
    // so refresh the owner to re-run its defineUiTreeOrdering and add the node once the first filter
    // appears.
    updateOwnerEditors();
}

//--------------------------------------------------------------------------------------------------
/// Hook from caf::PdmObjectCollection<T>: PDM invokes this after a child is detached from
/// m_items. Forward as filtersChanged so view-side wrappers reconcile.
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::onChildDeleted( caf::PdmChildArrayFieldHandle* childArray, std::vector<caf::PdmObjectHandle*>& referringObjects )
{
    updateConnectedEditors();
    filtersChanged.send();

    // Refresh the owner so its defineUiTreeOrdering re-runs and drops the node once empty.
    updateOwnerEditors();
}

//--------------------------------------------------------------------------------------------------
/// Refresh the object owning this collection in the project tree. Note that the owner is not
/// necessarily the source case: for a collection in a grid ensemble, the source case is the main
/// case of the ensemble, while the tree node is owned by the ensemble.
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::updateOwnerEditors()
{
    caf::PdmObjectHandle* owner = parentField() ? parentField()->ownerObject() : nullptr;
    if ( owner && owner->uiCapability() )
    {
        owner->uiCapability()->updateConnectedEditors();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::initAfterRead()
{
    RimFormationFilter::convertPropertyFiltersToFormationFilters( m_items );
    for ( RimCellFilter* child : items() )
    {
        connectChildSignal( child );

        // Filters in an ensemble collection have no checkbox in the tree, so a stored unchecked state
        // could not be undone. Per-view on/off is controlled by the view wrappers.
        if ( child && isEnsembleLevel() ) child->setCheckState( true );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimDataFilterCollection::isEnsembleLevel() const
{
    return firstAncestorOfType<RimReservoirGridEnsemble>() != nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const
{
    menuBuilder << "RicEclipsePropertyFilterNewFeature";
    menuBuilder << "RicEclipseFormationFilterNewFeature";
    menuBuilder << "Separator";

    menuBuilder.subMenuStart( "Polygon Filter", QIcon( ":/CellFilter_Polygon.png" ) );
    {
        auto polygonCollection = RimTools::polygonCollection();
        for ( auto p : polygonCollection->allPolygons() )
        {
            if ( !p ) continue;

            menuBuilder.addCmdFeatureWithUserData( "RicNewPolygonFilterFeature", p->name(), QVariant::fromValue( static_cast<void*>( p ) ) );
        }
    }
    menuBuilder.subMenuEnd();

    menuBuilder << "RicNewPolygonFilterFeature";
    menuBuilder << "Separator";
    menuBuilder.subMenuStart( "Range Filter" );
    menuBuilder << "RicNewRangeFilterSliceIFeature";
    menuBuilder << "RicNewRangeFilterSliceJFeature";
    menuBuilder << "RicNewRangeFilterSliceKFeature";
    menuBuilder << "RicNewCellRangeFilterFeature";
    menuBuilder.subMenuEnd();
    menuBuilder << "RicNewCellIndexFilterFeature";
    menuBuilder << "Separator";
    menuBuilder << "RicNewUserDefinedFilterFeature";
    menuBuilder << "RicNewUserDefinedIndexFilterFeature";
    menuBuilder << "Separator";
    menuBuilder << "RicEclipseCombinedPropertyFilterNewFeature";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    if ( firstAncestorOfType<RimReservoirGridEnsemble>() )
    {
        uiOrdering.addNewLabel( "These are ensemble filters. They can be used in the 3D views of the ensemble, and by other ensemble "
                                "operations, such as ensemble contour maps." );
    }

    caf::PdmObjectCollection<RimCellFilter>::defineUiOrdering( uiConfigName, uiOrdering );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::connectChildSignal( RimCellFilter* child )
{
    if ( !child ) return;
    child->filterChanged.connect( this, &RimDataFilterCollection::onChildFilterChanged );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimDataFilterCollection::onChildFilterChanged( const caf::SignalEmitter* emitter )
{
    if ( auto* filter = dynamic_cast<const RimCellFilter*>( emitter ) ) filterChanged.send( filter );
    filtersChanged.send();
}
