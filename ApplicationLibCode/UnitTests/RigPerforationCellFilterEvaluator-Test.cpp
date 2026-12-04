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

#include "gtest/gtest.h"

#include "RiaDefines.h"
#include "RiaResultNames.h"
#include "RiaTestDataDirectory.h"

#include "RifWellPathImporter.h"

#include "Completions/RigPerforationCellFilterEvaluator.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"
#include "Well/RigEclipseWellLogExtractor.h"
#include "Well/RigWellPath.h"

#include "RimEclipsePropertyFilter.h"
#include "RimEclipseResultCase.h"
#include "RimEclipseResultDefinition.h"

#include "cafPdmField.h"

#include <QDir>

#include <memory>
#include <set>

//--------------------------------------------------------------------------------------------------
/// A dynamic filter is evaluated at the time step given to the evaluator. SOIL >= 0.15 along well
/// path A of the 10K model selects no cells at the first time step, and some at the last time step.
//--------------------------------------------------------------------------------------------------
TEST( RigPerforationCellFilterEvaluatorTest, DynamicFilterUsesTimeStep )
{
    const QDir modelFolder( QString( "%1/TEST10K_FLT_LGR_NNC" ).arg( TEST_MODEL_DIR ) );

    auto eclipseCase = std::make_unique<RimEclipseResultCase>();
    eclipseCase->setCaseInfo( "TEST10K", modelFolder.absoluteFilePath( "TEST10K_FLT_LGR_NNC.EGRID" ) );
    ASSERT_TRUE( eclipseCase->openReservoirCase() );

    const RigEclipseCaseData* caseData = eclipseCase->eclipseCaseData();
    ASSERT_TRUE( caseData && caseData->mainGrid() );

    RifWellPathImporter wellPathImporter;
    const auto          wellData = wellPathImporter.readWellData( modelFolder.absoluteFilePath( "wellpath_a.dev" ) );
    ASSERT_TRUE( wellData.m_wellPathGeometry.notNull() );

    cvf::ref<RigEclipseWellLogExtractor> extractor = new RigEclipseWellLogExtractor( caseData, wellData.m_wellPathGeometry.p(), "" );
    const std::set<size_t> wellPathCells( extractor->intersectedCellsGlobIdx().begin(), extractor->intersectedCellsGlobIdx().end() );
    ASSERT_FALSE( wellPathCells.empty() );

    const double lowerBound = 0.15;
    const double upperBound = 1.0;

    RimEclipsePropertyFilter propertyFilter;
    propertyFilter.setCase( eclipseCase.get() );
    propertyFilter.resultDefinition()->setEclipseCase( eclipseCase.get() );
    propertyFilter.resultDefinition()->setResultType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
    propertyFilter.resultDefinition()->setResultVariable( RiaResultNames::soil() );
    propertyFilter.setFilterMode( RimCellFilter::INCLUDE );

    auto* lowerField = dynamic_cast<caf::PdmField<double>*>( propertyFilter.findField( "LowerBound" ) );
    auto* upperField = dynamic_cast<caf::PdmField<double>*>( propertyFilter.findField( "UpperBound" ) );
    ASSERT_TRUE( lowerField && upperField );
    lowerField->setValue( lowerBound );
    upperField->setValue( upperBound );
    ASSERT_TRUE( propertyFilter.isDynamic() );

    const auto                    porosityModel = RiaDefines::PorosityModelType::MATRIX_MODEL;
    auto*                         results       = eclipseCase->results( porosityModel );
    const RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() );
    ASSERT_TRUE( results->ensureKnownResultLoaded( soilAddress ) );

    const size_t timeStepCount = results->timeStepCount( soilAddress );
    ASSERT_GE( timeStepCount, 2u );
    const size_t lastTimeStep = timeStepCount - 1;

    // Reference: the well path cells with SOIL inside the bounds, using the case data directly
    const auto expectedIncludedCells = [&]( size_t timeStep )
    {
        const auto& values         = results->cellScalarResults( soilAddress, timeStep );
        const auto* activeCellInfo = caseData->activeCellInfo( porosityModel );

        std::set<size_t> cells;
        for ( size_t cellIndex : wellPathCells )
        {
            if ( !activeCellInfo->isActive( ReservoirCellIndex( cellIndex ) ) ) continue;

            const double value = values[activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIndex ) ).value()];
            if ( lowerBound <= value && value <= upperBound ) cells.insert( cellIndex );
        }
        return cells;
    };

    const auto includedCells = [&]( size_t timeStep )
    {
        RigPerforationCellFilterEvaluator evaluator( &propertyFilter, caseData, timeStep );
        EXPECT_TRUE( evaluator.isEnabled() );

        std::set<size_t> cells;
        for ( size_t cellIndex : wellPathCells )
        {
            if ( evaluator.includesGlobalCell( cellIndex ) ) cells.insert( cellIndex );
        }
        EXPECT_EQ( wellPathCells.size() - cells.size(), evaluator.rejectedCellCount() );
        return cells;
    };

    const auto atFirstTimeStep = includedCells( 0 );
    const auto atLastTimeStep  = includedCells( lastTimeStep );

    EXPECT_EQ( expectedIncludedCells( 0 ), atFirstTimeStep );
    EXPECT_EQ( expectedIncludedCells( lastTimeStep ), atLastTimeStep );

    // No cell along the well path has SOIL >= 0.15 initially, while some have at the last time step
    EXPECT_TRUE( atFirstTimeStep.empty() );
    EXPECT_FALSE( atLastTimeStep.empty() );
    EXPECT_LT( atLastTimeStep.size(), wellPathCells.size() );
}
