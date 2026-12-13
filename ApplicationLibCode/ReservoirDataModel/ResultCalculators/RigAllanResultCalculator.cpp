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

#include "RigAllanResultCalculator.h"

#include "RiaDefines.h"
#include "RiaResultNames.h"

#include "RigAllanDiagramData.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigFormationNames.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"
#include "RigNncConnection.h"

#include <map>
#include <utility>

static RigEclipseResultCalculatorRegistrar<RigAllanResultCalculator> s_allanRegistrar( "RigAllanResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigAllanResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultCatType() == RiaDefines::ResultCatType::ALLAN_DIAGRAMS &&
           ( resVarAddr.resultName() == RiaResultNames::formationAllanResultName() ||
             resVarAddr.resultName() == RiaResultNames::formationBinaryAllanResultName() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigAllanResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return { RigEclipseResultAddress( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, RiaResultNames::formationBinaryAllanResultName() ),
             RigEclipseResultAddress( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, RiaResultNames::formationAllanResultName() ) };
}

//--------------------------------------------------------------------------------------------------
/// No values are computed when no formation names are active.
///
/// TODO: The values for the non-neighbor connections are stored in RigNNCData, see the TODO in
/// RigEclipseResultCalculator.h
//--------------------------------------------------------------------------------------------------
void RigAllanResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const
{
    const RigFormationNames* activeFormationNames = resultsData.activeFormationNames();
    if ( !activeFormationNames || activeFormationNames->formationNames().empty() ) return;

    RigMainGrid* mainGrid = resultsData.mainGrid();
    if ( !mainGrid ) return;

    RigNNCData* nncData = mainGrid->nncData();

    auto fnNamesResAddr =
        RigEclipseResultAddress( RiaDefines::ResultCatType::FORMATION_NAMES, RiaResultNames::activeFormationNamesResultName() );
    auto fnAllanResultResAddr =
        RigEclipseResultAddress( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, RiaResultNames::formationAllanResultName() );
    auto fnBinAllanResAddr =
        RigEclipseResultAddress( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, RiaResultNames::formationBinaryAllanResultName() );

    if ( !resultsData.hasResultEntry( fnNamesResAddr ) || !resultsData.isResultLoaded( fnNamesResAddr ) ) return;

    // Create and retrieve nnc result arrays

    std::vector<double>& fnAllanNncResults = nncData->makeStaticConnectionScalarResult( RiaResultNames::formationAllanResultName() );
    std::vector<double>& fnBinAllanNncResults = nncData->makeStaticConnectionScalarResult( RiaResultNames::formationBinaryAllanResultName() );

    // Associate them with eclipse result address

    nncData->setEclResultAddress( RiaResultNames::formationAllanResultName(), fnAllanResultResAddr );
    nncData->setEclResultAddress( RiaResultNames::formationBinaryAllanResultName(), fnBinAllanResAddr );

    const size_t cellCount = resultsData.cellScalarResults( fnNamesResAddr, 0 ).size();

    // Allocate the values for the cells (used only for the grid cells without nnc coverage)

    resultsData.addStaticScalarResult( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, RiaResultNames::formationAllanResultName(), false, cellCount );
    resultsData.addStaticScalarResult( RiaDefines::ResultCatType::ALLAN_DIAGRAMS,
                                       RiaResultNames::formationBinaryAllanResultName(),
                                       false,
                                       cellCount );

    const std::vector<double>& fnData    = resultsData.cellScalarResults( fnNamesResAddr, 0 );
    std::vector<double>*       alData    = resultsData.modifiableCellScalarResult( fnAllanResultResAddr, 0 );
    std::vector<double>*       binAlData = resultsData.modifiableCellScalarResult( fnBinAllanResAddr, 0 );

    ( *alData ) = fnData;

    for ( double& val : ( *binAlData ) )
    {
        val = 0.0;
    }

    const size_t formationCount = activeFormationNames->formationNames().size();

    const std::vector<RigConnection>& nncConnections = nncData->allConnections();

    std::map<std::pair<int, int>, int> formationCombinationToCategory;
    for ( size_t i = 0; i < nncConnections.size(); i++ )
    {
        const auto& c = nncConnections[i];

        size_t globCellIdx1 = c.c1GlobIdx();
        size_t globCellIdx2 = c.c2GlobIdx();

        int formation1 = (int)( fnData[globCellIdx1] );
        int formation2 = (int)( fnData[globCellIdx2] );

        int category = -1;
        if ( formation1 != formation2 )
        {
            if ( formation1 < formation2 )
            {
                std::swap( formation1, formation2 );
            }

            auto formationCombination = std::make_pair( formation1, formation2 );

            auto existingCategory = formationCombinationToCategory.find( formationCombination );
            if ( existingCategory != formationCombinationToCategory.end() )
            {
                category = existingCategory->second;
            }
            else
            {
                category = static_cast<int>( formationCombinationToCategory.size() + formationCount );

                formationCombinationToCategory[formationCombination] = category;
            }
            fnBinAllanNncResults[i] = 1.0;
        }
        else
        {
            category                = formation1;
            fnBinAllanNncResults[i] = 0.0;
        }

        fnAllanNncResults[i] = category;
    }

    resultsData.allanDiagramData()->setFormationCombinationToCategorymap( formationCombinationToCategory );
}
