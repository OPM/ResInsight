/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2015-     Statoil ASA
//  Copyright (C) 2015-     Ceetron Solutions AS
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

#include "RimPerforationCollection.h"

#include "RiaApplication.h"

#include "Rim3dView.h"
#include "RimEclipseCase.h"
#include "RimNonDarcyPerforationParameters.h"
#include "RimPerforationInterval.h"
#include "RimProject.h"
#include "RimWellPathCollection.h"

#include "Well/RigWellPath.h"

#include "RifWellPathImporter.h"

#include "Riu3DMainWindowTools.h"

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"

CAF_PDM_SOURCE_INIT( RimPerforationCollection, "PerforationCollection" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimPerforationCollection::RimPerforationCollection()
{
    CAF_PDM_InitScriptableObject( "Perforations", ":/PerforationIntervals16x16.png" );

    nameField()->uiCapability()->setUiHidden( true );
    setName( "Perforations" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_perforations, "Perforations", "Perforations" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_nonDarcyParameters, "NonDarcyParameters", "Non-Darcy Parameters" );
    m_nonDarcyParameters = new RimNonDarcyPerforationParameters();
    m_nonDarcyParameters.uiCapability()->setUiTreeChildrenHidden( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimPerforationCollection::hasPerforations() const
{
    return !m_perforations.empty();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RimNonDarcyPerforationParameters* RimPerforationCollection::nonDarcyParameters() const
{
    return m_nonDarcyParameters;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationCollection::appendPerforation( RimPerforationInterval* perforation )
{
    QDate      firstTimeStepFromCase;
    QDate      lastTimeStepFromCase;
    Rim3dView* activeView = RiaApplication::instance()->activeReservoirView();
    if ( activeView )
    {
        auto eclipseCase = activeView->firstAncestorOrThisOfType<RimEclipseCase>();
        if ( eclipseCase )
        {
            auto dates = eclipseCase->timeStepDates();
            if ( !dates.empty() )
            {
                firstTimeStepFromCase = dates.front().date();

                lastTimeStepFromCase = dates.back().date();
            }
        }
    }

    if ( firstTimeStepFromCase.isValid() )
    {
        perforation->setCustomStartDate( firstTimeStepFromCase );
    }

    if ( lastTimeStepFromCase.isValid() )
    {
        perforation->setCustomEndDate( lastTimeStepFromCase );
    }

    m_perforations.push_back( perforation );

    updateConnectedEditors();
    Riu3DMainWindowTools::selectAsCurrentItem( perforation );

    RimProject* proj = RimProject::current();
    proj->reloadCompletionTypeResultsInAllViews();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<const RimPerforationInterval*> RimPerforationCollection::perforations() const
{
    std::vector<const RimPerforationInterval*> myPerforations;

    for ( const auto& perforation : m_perforations )
    {
        myPerforations.push_back( perforation );
    }

    return myPerforations;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimPerforationInterval*> RimPerforationCollection::perforationsNoConst() const
{
    std::vector<RimPerforationInterval*> myPerforations;

    for ( const auto& perforation : m_perforations )
    {
        myPerforations.push_back( perforation );
    }

    return myPerforations;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<const RimPerforationInterval*> RimPerforationCollection::activePerforations() const
{
    std::vector<const RimPerforationInterval*> myActivePerforations;

    for ( const auto& perforation : m_perforations )
    {
        if ( perforation->isChecked() )
        {
            myActivePerforations.push_back( perforation );
        }
    }

    return myActivePerforations;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<RigMdRange> RimPerforationCollection::activePerforationMdRange( const QDateTime& date ) const
{
    std::vector<RigMdRange> ranges;
    for ( const auto* perforation : activePerforations() )
    {
        if ( perforation->isActiveOnDate( date ) ) ranges.emplace_back( perforation->startMD(), perforation->endMD() );
    }
    return RigMdRange::merged( ranges );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationCollection::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    m_nonDarcyParameters->uiOrdering( uiConfigName, uiOrdering );
    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationCollection::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    RimProject* proj = RimProject::current();
    if ( changedField == isCheckedField() )
    {
        proj->reloadCompletionTypeResultsInAllViews();
    }
    else
    {
        proj->scheduleCreateDisplayModelAndRedrawAllViews();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationCollection::childFieldChangedByUi( const caf::PdmFieldHandle* changedChildField )
{
    if ( auto wellPathCollection = RimWellPathCollection::instance() )
    {
        wellPathCollection->updateMswSegmentsForObject( this );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationCollection::onChildDeleted( caf::PdmChildArrayFieldHandle* childArray, std::vector<caf::PdmObjectHandle*>& referringObjects )
{
    RimProject* proj = RimProject::current();
    proj->reloadCompletionTypeResultsInAllViews();

    if ( auto wellPathCollection = RimWellPathCollection::instance() )
    {
        wellPathCollection->updateMswSegmentsForObject( this );
    }

    updateConnectedEditors();
}
