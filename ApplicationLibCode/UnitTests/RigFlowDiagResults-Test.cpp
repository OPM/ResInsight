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

#include "RiaTestDataDirectory.h"

#include "RiaDefines.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigFlowDiagDefines.h"
#include "RigFlowDiagResultAddress.h"
#include "RigFlowDiagResultFrames.h"
#include "RigFlowDiagResults.h"
#include "RigStatisticsDataCache.h"

#include "RimEclipseResultCase.h"
#include "RimFlowDiagSolution.h"

#include <QDir>

#include <memory>

//--------------------------------------------------------------------------------------------------
/// Derived results must not dereference a missing eclipse case when the solution is detached
//--------------------------------------------------------------------------------------------------
TEST( RigFlowDiagResults, DerivedResultWithoutEclipseCase )
{
    auto               flowDiagSolution = std::make_unique<RimFlowDiagSolution>();
    RigFlowDiagResults results( flowDiagSolution.get(), 1 );

    const std::vector<QString> derivedResultNames = { RigFlowDiagDefines::tofResultName(),
                                                      RigFlowDiagDefines::cellFractionResultName(),
                                                      RigFlowDiagDefines::communicationResultName(),
                                                      RigFlowDiagDefines::maxFractionTracerResultName() };

    for ( const auto& name : derivedResultNames )
    {
        RigFlowDiagResultAddress address( name.toStdString(), RigFlowDiagResultAddress::PHASE_ALL, std::set<std::string>() );
        EXPECT_EQ( nullptr, results.resultValues( address, 0 ) );
    }
}

//--------------------------------------------------------------------------------------------------
/// A time step outside the frames of the results, e.g. when the results are created before any time
/// steps are known, must not be used to index the result frames
//--------------------------------------------------------------------------------------------------
TEST( RigFlowDiagResults, TimeStepOutOfRange )
{
    auto eclipseCase = std::make_unique<RimEclipseResultCase>();
    eclipseCase->setGridFileName( QDir( TEST_MODEL_DIR ).absoluteFilePath( "flow_diagnostics_test/SIMPLE_SUMMARY2.EGRID" ) );
    ASSERT_TRUE( eclipseCase->openEclipseGridFile() );

    auto flowDiagSolution = eclipseCase->defaultFlowDiagSolution();
    ASSERT_NE( nullptr, flowDiagSolution );

    RigFlowDiagResults results( flowDiagSolution, 0 );

    const std::vector<QString> derivedResultNames = { RigFlowDiagDefines::tofResultName(),
                                                      RigFlowDiagDefines::cellFractionResultName(),
                                                      RigFlowDiagDefines::communicationResultName(),
                                                      RigFlowDiagDefines::maxFractionTracerResultName() };

    for ( const auto& name : derivedResultNames )
    {
        RigFlowDiagResultAddress address( name.toStdString(), RigFlowDiagResultAddress::PHASE_ALL, std::set<std::string>() );
        EXPECT_EQ( nullptr, results.resultValues( address, 0 ) );
    }

    EXPECT_EQ( std::make_pair( 0.0, 0.0 ), results.injectorProducerPairFluxes( "I1", "P1", 0 ) );
}

//--------------------------------------------------------------------------------------------------
/// Results created before any time steps are known must be replaced when the time steps are available
//--------------------------------------------------------------------------------------------------
TEST( RigFlowDiagResults, ResultsCreatedAgainWhenTimeStepsAreAvailable )
{
    auto eclipseCase = std::make_unique<RimEclipseResultCase>();
    eclipseCase->setGridFileName( QDir( TEST_MODEL_DIR ).absoluteFilePath( "synthetic_ensemble_with_dynamic_filter/Real0/SYNTH.EGRID" ) );
    ASSERT_TRUE( eclipseCase->openEclipseGridFile() );

    auto flowDiagSolution = eclipseCase->defaultFlowDiagSolution();
    ASSERT_NE( nullptr, flowDiagSolution );

    cvf::ref<RigEclipseCaseData> caseData      = eclipseCase->eclipseCaseData();
    const size_t                 timeStepCount = caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL )->maxTimeStepCount();
    ASSERT_GT( timeStepCount, 0u );

    cvf::ref<RigEclipseCaseData> caseDataWithoutResults = new RigEclipseCaseData( eclipseCase.get() );
    eclipseCase->setReservoirData( caseDataWithoutResults.p() );

    auto results = flowDiagSolution->flowDiagResults();
    ASSERT_NE( nullptr, results );
    EXPECT_EQ( 0u, results->timeStepCount() );

    eclipseCase->setReservoirData( caseData.p() );

    results = flowDiagSolution->flowDiagResults();
    ASSERT_NE( nullptr, results );
    EXPECT_EQ( timeStepCount, results->timeStepCount() );
}
