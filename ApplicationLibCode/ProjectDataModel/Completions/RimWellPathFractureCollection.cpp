/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2016-     Statoil ASA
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

#include "RimWellPathFractureCollection.h"

#include "Rim3dView.h"
#include "RimProject.h"
#include "RimWellPathCollection.h"
#include "RimWellPathFracture.h"

#include "cafPdmObject.h"

CAF_PDM_SOURCE_INIT( RimWellPathFractureCollection, "WellPathFractureCollection" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellPathFractureCollection::RimWellPathFractureCollection()
{
    CAF_PDM_InitObject( "Fractures", ":/FractureLayout16x16.png" );

    CAF_PDM_InitFieldNoDefault( &m_fractures, "Fractures", "" );

    setName( "Fractures" );
    nameField()->uiCapability()->setUiHidden( true );

    setDeletable( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellPathFractureCollection::~RimWellPathFractureCollection()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellPathFractureCollection::hasFractures() const
{
    return !m_fractures.empty();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::addFracture( RimWellPathFracture* fracture )
{
    m_fractures.push_back( fracture );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::removeFracture( RimWellPathFracture* fracture )
{
    m_fractures.removeChild( fracture );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::deleteFractures()
{
    m_fractures.deleteChildren();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::updateAfterFractureIsAdded()
{
    // When a fracture is created, update Project Tree for a view to make sure the Fractures object becomes visible
    for ( auto view : RimProject::current()->allViews() )
    {
        view->updateAllRequiredEditors();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellPathFracture*> RimWellPathFractureCollection::allFractures() const
{
    return m_fractures.childrenByType();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellPathFracture*> RimWellPathFractureCollection::activeFractures() const
{
    std::vector<RimWellPathFracture*> active;

    if ( isChecked() )
    {
        for ( const auto& f : allFractures() )
        {
            if ( f->isChecked() )
            {
                active.push_back( f );
            }
        }
    }

    return active;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == isCheckedField() )
    {
        RimProject::current()->reloadCompletionTypeResultsInAllViews();
    }
    else
    {
        RimProject::current()->scheduleCreateDisplayModelAndRedrawAllViews();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::childFieldChangedByUi( const caf::PdmFieldHandle* changedChildField )
{
    if ( auto wellPathCollection = RimWellPathCollection::instance() )
    {
        wellPathCollection->updateMswSegmentsForObject( this );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellPathFractureCollection::onChildDeleted( caf::PdmChildArrayFieldHandle*      childArray,
                                                    std::vector<caf::PdmObjectHandle*>& referringObjects )
{
    RimProject::current()->scheduleCreateDisplayModelAndRedrawAllViews();

    if ( auto wellPathCollection = RimWellPathCollection::instance() )
    {
        wellPathCollection->updateMswSegmentsForObject( this );
    }
}
