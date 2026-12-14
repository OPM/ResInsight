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

#include "RiaPerformanceTestTools.h"

#include "Summary/RiaSummaryTools.h"

#include "RifEclipseSummaryAddress.h"

#include "RimEnsembleCurveSet.h"
#include "RimEnsembleCurveSetCollection.h"
#include "RimMockSummaryCase.h"
#include "RimSummaryCaseMainCollection.h"
#include "RimSummaryEnsemble.h"
#include "RimSummaryMultiPlot.h"
#include "RimSummaryPlot.h"

#include <QString>

#include <memory>
#include <vector>

namespace
{
//--------------------------------------------------------------------------------------------------
/// The summary case main collection is a shared global object, so the ensemble must be removed after the test to
/// keep the tests order independent.
//--------------------------------------------------------------------------------------------------
class EnsembleSummaryMultiPlotPerformanceFixture : public ::testing::Test
{
protected:
    static RimSummaryCaseMainCollection* mainCollection() { return RiaSummaryTools::summaryCaseMainCollection(); }

    static std::vector<RifEclipseSummaryAddress> createAddresses( int count )
    {
        std::vector<RifEclipseSummaryAddress> addresses;
        for ( int i = 0; i < count; i++ )
        {
            addresses.push_back( RifEclipseSummaryAddress::wellAddress( "WOPR", QString( "W-%1" ).arg( i ).toStdString() ) );
        }
        return addresses;
    }

    //--------------------------------------------------------------------------------------------------
    /// Creates an ensemble where every realization has all the addresses, with a synthetic time series
    //--------------------------------------------------------------------------------------------------
    static RimSummaryEnsemble* createEnsemble( int realizationCount, size_t timeStepCount, const std::vector<RifEclipseSummaryAddress>& addresses )
    {
        std::vector<time_t> timeSteps;
        timeSteps.reserve( timeStepCount );
        for ( size_t t = 0; t < timeStepCount; t++ )
        {
            timeSteps.push_back( static_cast<time_t>( t * 86400 ) );
        }

        std::vector<RimSummaryCase*> cases;
        for ( int i = 0; i < realizationCount; i++ )
        {
            auto* summaryCase = static_cast<RimMockSummaryCase*>( createMockCase( i ) );

            for ( size_t a = 0; a < addresses.size(); a++ )
            {
                std::vector<double> values;
                values.reserve( timeStepCount );
                for ( size_t t = 0; t < timeStepCount; t++ )
                {
                    values.push_back( static_cast<double>( i ) + static_cast<double>( a ) + static_cast<double>( t ) * 0.001 );
                }
                summaryCase->addVector( addresses[a], timeSteps, values, "SM3/DAY" );
            }

            cases.push_back( summaryCase );
        }

        return mainCollection()->addEnsemble( cases, "PerformanceEnsemble", true );
    }

    void TearDown() override
    {
        for ( auto* ensemble : mainCollection()->summaryEnsembles() )
        {
            mainCollection()->removeEnsemble( ensemble );
            delete ensemble;
        }

        for ( auto* summaryCase : mainCollection()->topLevelSummaryCases() )
        {
            mainCollection()->removeCase( summaryCase, false );
            delete summaryCase;
        }
    }
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// Creates several multi plots where each sub plot has an ensemble curve set for another summary vector, loads the
/// data, and deletes the multi plots. The cost of the deletion depends on the number of signal connections between
/// the sub plots, the curves and the multi plot.
///
/// The size can be changed with the constants below. Run with
///   ResInsight-tests --gtest_also_run_disabled_tests --gtest_filter=*EnsembleSummaryMultiPlotPerformance*
//--------------------------------------------------------------------------------------------------
TEST_F( EnsembleSummaryMultiPlotPerformanceFixture, DISABLED_Perf_CreateAndDeleteMultiPlots )
{
    constexpr int    multiPlotCount        = 5;
    constexpr int    subPlotCount          = 20;
    constexpr int    realizationCount      = 200;
    constexpr size_t timeStepCount         = 1000;
    constexpr int    expectedCurveSetCount = multiPlotCount * subPlotCount;

    const auto addresses = createAddresses( subPlotCount );
    auto*      ensemble  = createEnsemble( realizationCount, timeStepCount, addresses );
    ASSERT_EQ( size_t( realizationCount ), ensemble->allSummaryCases().size() );

    std::vector<std::unique_ptr<RimSummaryMultiPlot>> multiPlots;
    size_t                                            curveSetCount = 0;
    size_t                                            curveCount    = 0;

    const double createSeconds = RiaPerformanceTestTools::measureSeconds(
        [&]()
        {
            for ( int m = 0; m < multiPlotCount; m++ )
            {
                auto multiPlot = std::make_unique<RimSummaryMultiPlot>();

                for ( int s = 0; s < subPlotCount; s++ )
                {
                    auto* plot = new RimSummaryPlot();

                    auto* curveSet = new RimEnsembleCurveSet();
                    curveSet->setSummaryEnsemble( ensemble );
                    curveSet->setSummaryAddressY( addresses[s] );
                    plot->ensembleCurveSetCollection()->addCurveSet( curveSet );

                    multiPlot->addPlot( plot );
                }

                multiPlot->loadDataAndUpdate();

                multiPlots.push_back( std::move( multiPlot ) );
            }
        } );

    for ( const auto& multiPlot : multiPlots )
    {
        for ( auto* plot : multiPlot->summaryPlots() )
        {
            for ( auto* curveSet : plot->curveSets() )
            {
                curveSetCount++;
                curveCount += curveSet->curves().size();
            }
        }
    }
    EXPECT_EQ( size_t( expectedCurveSetCount ), curveSetCount );
    EXPECT_EQ( size_t( expectedCurveSetCount * realizationCount ), curveCount );

    const double deleteSeconds = RiaPerformanceTestTools::measureSeconds( [&]() { multiPlots.clear(); } );

    RiaPerformanceTestTools::recordSeconds( "create_and_load", createSeconds );
    RiaPerformanceTestTools::recordSeconds( "delete", deleteSeconds );
}
