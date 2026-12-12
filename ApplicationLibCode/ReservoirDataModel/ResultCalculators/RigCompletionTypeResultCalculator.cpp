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

#include "RigCompletionTypeResultCalculator.h"

#include "RiaDefines.h"
#include "RiaResultNames.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigMainGrid.h"

#include "RimCompletionCellIntersectionCalc.h"
#include "RimEclipseCase.h"
#include "RimGridCalculation.h"
#include "RimGridCalculationCollection.h"
#include "RimProject.h"

#include <algorithm>
#include <cmath>

static const QString s_progressTitle = "Calculate Completion Type Results";

static RigEclipseResultCalculatorRegistrar<RigCompletionTypeResultCalculator>
    s_completionTypeRegistrar( "RigCompletionTypeResultCalculator" );
static RigEclipseResultCalculatorRegistrar<RigStaticCompletionTypeResultCalculator>
    s_staticCompletionTypeRegistrar( "RigStaticCompletionTypeResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCompletionTypeResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::completionTypeResultName() &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::DYNAMIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCompletionTypeResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                                   const RigEclipseResultAddress& resVarAddr,
                                                   size_t                         timeStepIndex )
{
    calculateFrame( resultsData, resVarAddr, timeStepIndex );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigCompletionTypeResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return { RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::completionTypeResultName() ) };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculator::Scope RigCompletionTypeResultCalculator::scope() const
{
    return Scope::SINGLE_TIME_STEP;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RigCompletionTypeResultCalculator::progressTitle() const
{
    return s_progressTitle;
}

//--------------------------------------------------------------------------------------------------
/// The frame index is the time step used for the completions. It is clamped to a valid frame of the
/// virtual perforation transmissibilities, which have one frame when the case has no time steps.
//--------------------------------------------------------------------------------------------------
void RigCompletionTypeResultCalculator::calculateFrame( RigCaseCellResultsData&        resultsData,
                                                        const RigEclipseResultAddress& resVarAddr,
                                                        size_t                         frameIndex )
{
    const size_t scalarResultIndex = resultsData.findScalarResultIndexFromAddress( resVarAddr );
    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return;

    const size_t valueCount = resultsData.m_ownerMainGrid->totalCellCount();

    {
        auto& frames = resultsData.m_cellScalarResults[scalarResultIndex];
        if ( frames.size() <= frameIndex ) frames.resize( frameIndex + 1 );

        if ( frames[frameIndex].size() == valueCount ) return;

        frames[frameIndex].assign( valueCount, HUGE_VAL );
    }

    RimEclipseCase* eclipseCase = resultsData.m_ownerCaseData->ownerCase();
    if ( !eclipseCase ) return;

    // Can create new results, which invalidates references to the values of existing results
    triggerGeneratedPermeabilityCalculations( eclipseCase );

    RimCompletionCellIntersectionCalc::calculateCompletionTypeResult( eclipseCase,
                                                                      resultsData.m_cellScalarResults[scalarResultIndex][frameIndex],
                                                                      frameIndex );
}

//--------------------------------------------------------------------------------------------------
/// If permeabilities are generated by calculations, make sure that generated data is calculated.
/// See RicExportFractureCompletionsImpl::generateCompdatValues()
//--------------------------------------------------------------------------------------------------
void RigCompletionTypeResultCalculator::triggerGeneratedPermeabilityCalculations( RimEclipseCase* eclipseCase )
{
    for ( const QString propertyName : { "PERMX", "PERMY", "PERMZ" } )
    {
        for ( auto userCalculation : RimProject::current()->gridCalculationCollection()->calculations() )
        {
            if ( auto gridCalculation = dynamic_cast<RimGridCalculation*>( userCalculation ) )
            {
                auto outputCases = gridCalculation->outputEclipseCases();
                if ( std::find( outputCases.begin(), outputCases.end(), eclipseCase ) == outputCases.end() ) continue;
            }

            QString generatedPropertyName = RimUserDefinedCalculation::findLeftHandSide( userCalculation->expression() );
            if ( generatedPropertyName == propertyName )
            {
                userCalculation->calculate();
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigStaticCompletionTypeResultCalculator::isMatching( const RigCaseCellResultsData&  resultsData,
                                                          const RigEclipseResultAddress& resVarAddr ) const
{
    return resVarAddr.resultName() == RiaResultNames::completionTypeResultName() &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::STATIC_NATIVE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigStaticCompletionTypeResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                                         const RigEclipseResultAddress& resVarAddr,
                                                         size_t                         timeStepIndex )
{
    RigCompletionTypeResultCalculator::calculateFrame( resultsData, resVarAddr, 0 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigStaticCompletionTypeResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return { RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::completionTypeResultName() ) };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RigStaticCompletionTypeResultCalculator::progressTitle() const
{
    return s_progressTitle;
}
