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

#include "RiaProjectCaseTools.h"

#include "RiaApplication.h"

#include "RimCaseCollection.h"
#include "RimEclipseCase.h"
#include "RimEclipseCaseCollection.h"
#include "RimEclipseInputCase.h"
#include "RimGridView.h"
#include "RimIdenticalGridCaseGroup.h"
#include "RimOilField.h"
#include "RimProject.h"

#include "cafSelectionManager.h"

namespace
{
RimEclipseCaseCollection* analysisModels()
{
    RimProject* project = RimProject::current();
    return ( project && project->activeOilField() ) ? project->activeOilField()->analysisModels() : nullptr;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaCaseInfo RiaProjectCaseTools::caseInfo( RimCase* rimCase )
{
    RiaCaseInfo info;
    info.id   = rimCase->caseId();
    info.name = rimCase->caseUserDescription();

    RimEclipseCase*            eclCase        = dynamic_cast<RimEclipseCase*>( rimCase );
    RimCaseCollection*         caseCollection = eclCase ? eclCase->parentCaseCollection() : nullptr;
    RimIdenticalGridCaseGroup* caseGroup      = caseCollection ? caseCollection->parentCaseGroup() : nullptr;

    if ( caseGroup )
    {
        info.groupId = caseGroup->groupId;
        info.type    = RimIdenticalGridCaseGroup::isStatisticsCaseCollection( caseCollection ) ? "StatisticsCase" : "SourceCase";
    }
    else
    {
        info.groupId = -1;

        if ( dynamic_cast<RimEclipseInputCase*>( rimCase ) )
        {
            info.type = "InputCase";
        }
        else if ( eclCase )
        {
            info.type = "ResultCase";
        }
        else
        {
            info.type = "GeoMechCase";
        }
    }

    return info;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaCaseInfo> RiaProjectCaseTools::caseInfos( const std::vector<RimCase*>& cases )
{
    std::vector<RiaCaseInfo> infos;
    infos.reserve( cases.size() );
    for ( RimCase* rimCase : cases )
    {
        infos.push_back( caseInfo( rimCase ) );
    }
    return infos;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<int> RiaProjectCaseTools::currentCaseId()
{
    const int scriptCaseId = RiaApplication::instance()->currentScriptCaseId();
    if ( scriptCaseId != -1 ) return scriptCaseId;

    if ( RimGridView* view = RiaApplication::instance()->activeGridView() )
    {
        if ( RimCase* currentCase = view->ownerCase() ) return currentCase->caseId();
    }

    return std::nullopt;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimCase*> RiaProjectCaseTools::selectedCases()
{
    return caf::SelectionManager::instance()->objectsByType<RimCase>();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimCase*> RiaProjectCaseTools::allCases()
{
    return RimProject::current()->allGridCases();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaProjectCaseTools::hasAnalysisModels()
{
    return analysisModels() != nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<std::vector<RiaCaseGroupInfo>> RiaProjectCaseTools::caseGroups()
{
    RimEclipseCaseCollection* models = analysisModels();
    if ( !models ) return std::nullopt;

    std::vector<RiaCaseGroupInfo> groups;
    for ( const RimIdenticalGridCaseGroup* caseGroup : models->caseGroups() )
    {
        groups.push_back( { caseGroup->groupId(), caseGroup->name() } );
    }
    return groups;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimCase*> RiaProjectCaseTools::casesInGroup( int groupId )
{
    std::vector<RimCase*> cases;

    RimEclipseCaseCollection* models = analysisModels();
    if ( !models ) return cases;

    RimIdenticalGridCaseGroup* group = nullptr;
    for ( RimIdenticalGridCaseGroup* caseGroup : models->caseGroups() )
    {
        if ( groupId == caseGroup->groupId() ) group = caseGroup;
    }

    if ( group )
    {
        for ( RimEclipseCase* rimCase : group->statisticsCaseCollection()->reservoirs )
        {
            cases.push_back( rimCase );
        }
        for ( RimEclipseCase* rimCase : group->caseCollection()->reservoirs )
        {
            cases.push_back( rimCase );
        }
    }

    return cases;
}
