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
#include "RiaPerformanceTestTools.h"

#include "Summary/RiaSummaryTools.h"

#include "RifEclipseSummaryAddress.h"

#include "RigActiveCellInfo.h"
#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"

#include "RimCellFilterCollection.h"
#include "RimCellRangeFilter.h"
#include "RimEclipseInputCase.h"
#include "RimEclipsePropertyFilter.h"
#include "RimEclipsePropertyFilterCollection.h"
#include "RimEclipseResultDefinition.h"
#include "RimEclipseView.h"
#include "RimEnsembleCurveSet.h"
#include "RimEnsembleCurveSetCollection.h"
#include "RimMockSummaryCase.h"
#include "RimSummaryCaseMainCollection.h"
#include "RimSummaryEnsemble.h"
#include "RimSummaryMultiPlot.h"
#include "RimSummaryPlot.h"

#include "RivCellSetEnum.h"
#include "RivReservoirViewPartMgr.h"

#include "cafPdmField.h"

#include "cvfModelBasicList.h"
#include "cvfPart.h"

#include <QDir>
#include <QString>
#include <QTemporaryDir>

#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

namespace
{
constexpr int    ensembleCount         = 5;
constexpr int    realizationCount      = 5;
constexpr int    wellCount             = 1000;
constexpr int    summaryVectorCount    = 5000; // wellCount x keywords.size()
constexpr size_t timeStepCount         = 100;
constexpr int    multiPlotsPerEnsemble = 7;
constexpr int    subPlotCount          = 20;

constexpr size_t gridNi = 200;
constexpr size_t gridNj = 150;
constexpr size_t gridNk = 100; // 3 million active cells

const std::vector<std::string> keywords = { "WOPR", "WWPR", "WGPR", "WBHP", "WTHP" };

//--------------------------------------------------------------------------------------------------
/// The summary case main collection is a shared global object, so the ensembles must be removed after the test to
/// keep the tests order independent.
//--------------------------------------------------------------------------------------------------
class LargeProjectPerformanceFixture : public ::testing::Test
{
protected:
    static RimSummaryCaseMainCollection* mainCollection() { return RiaSummaryTools::summaryCaseMainCollection(); }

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

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RifEclipseSummaryAddress> createSummaryAddresses()
{
    std::vector<RifEclipseSummaryAddress> addresses;
    addresses.reserve( summaryVectorCount );
    for ( int well = 0; well < wellCount; well++ )
    {
        for ( const auto& keyword : keywords )
        {
            addresses.push_back( RifEclipseSummaryAddress::wellAddress( keyword, "W-" + std::to_string( well ) ) );
        }
    }
    return addresses;
}

//--------------------------------------------------------------------------------------------------
/// Every realization has all the addresses, with a synthetic time series
//--------------------------------------------------------------------------------------------------
RimSummaryEnsemble* createEnsemble( int ensembleIndex, const std::vector<RifEclipseSummaryAddress>& addresses )
{
    std::vector<time_t> timeSteps;
    timeSteps.reserve( timeStepCount );
    for ( size_t t = 0; t < timeStepCount; t++ )
    {
        timeSteps.push_back( static_cast<time_t>( t * 86400 ) );
    }

    std::vector<RimSummaryCase*> cases;
    for ( int realization = 0; realization < realizationCount; realization++ )
    {
        auto* summaryCase = static_cast<RimMockSummaryCase*>( createMockCase( realization ) );

        std::vector<double> values( timeStepCount );
        for ( size_t a = 0; a < addresses.size(); a++ )
        {
            for ( size_t t = 0; t < timeStepCount; t++ )
            {
                values[t] = ensembleIndex + realization + static_cast<double>( a ) + static_cast<double>( t ) * 0.001;
            }
            summaryCase->addVector( addresses[a], timeSteps, values, "SM3/DAY" );
        }

        cases.push_back( summaryCase );
    }

    return RiaSummaryTools::summaryCaseMainCollection()->addEnsemble( cases, QString( "Ensemble %1" ).arg( ensembleIndex ), true );
}

//--------------------------------------------------------------------------------------------------
/// A multi plot where each sub plot has an ensemble curve set for another summary vector
//--------------------------------------------------------------------------------------------------
std::unique_ptr<RimSummaryMultiPlot>
    createMultiPlot( RimSummaryEnsemble* ensemble, const std::vector<RifEclipseSummaryAddress>& addresses, size_t firstAddressIndex )
{
    auto multiPlot = std::make_unique<RimSummaryMultiPlot>();

    for ( int s = 0; s < subPlotCount; s++ )
    {
        auto* plot     = new RimSummaryPlot();
        auto* curveSet = new RimEnsembleCurveSet();
        curveSet->setSummaryEnsemble( ensemble );
        curveSet->setSummaryAddressY( addresses[firstAddressIndex + s] );
        plot->ensembleCurveSetCollection()->addCurveSet( curveSet );

        multiPlot->addPlot( plot );
    }

    multiPlot->loadDataAndUpdate();

    return multiPlot;
}

//--------------------------------------------------------------------------------------------------
/// The porosity increases linearly with K, from 0.05 in the top layer to 0.30 in the bottom layer
//--------------------------------------------------------------------------------------------------
void writePorosityFile( const QString& fileName )
{
    std::ofstream out( fileName.toStdString(), std::ios::out | std::ios::trunc );
    out << "PORO\n";

    char text[32];
    for ( size_t k = 0; k < gridNk; k++ )
    {
        const double poro = 0.05 + 0.25 * static_cast<double>( k ) / static_cast<double>( gridNk - 1 );
        std::snprintf( text, sizeof( text ), "%.6f ", poro );

        for ( size_t ij = 0; ij < gridNi * gridNj; ij++ )
        {
            out << text;
            if ( ij % 10 == 9 ) out << "\n";
        }
    }
    out << "/\n";
}

//--------------------------------------------------------------------------------------------------
/// Filters use Eclipse indexing, where the first cell has index 1
//--------------------------------------------------------------------------------------------------
void addRangeFilter( RimEclipseView* view, RimCellFilter::FilterModeType mode, int startI, int startJ, int startK, int countI, int countJ, int countK )
{
    auto* filter = new RimCellRangeFilter();
    filter->setFilterMode( mode );
    filter->startIndexI = startI;
    filter->startIndexJ = startJ;
    filter->startIndexK = startK;
    filter->cellCountI  = countI;
    filter->cellCountJ  = countJ;
    filter->cellCountK  = countK;

    view->cellFilterCollection()->addFilterAndNotifyChanges( filter, view->eclipseCase() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void addPorosityFilter( RimEclipseView* view, double lowerBound, double upperBound )
{
    auto* filter = new RimEclipsePropertyFilter();
    view->eclipsePropertyFilterCollection()->propertyFiltersField().push_back( filter );

    filter->resultDefinition()->setEclipseCase( view->eclipseCase() );
    filter->resultDefinition()->setResultType( RiaDefines::ResultCatType::INPUT_PROPERTY );
    filter->resultDefinition()->setResultVariable( "PORO" );
    filter->resultDefinition()->loadResult();
    filter->setFilterMode( RimCellFilter::INCLUDE );

    auto* lowerField = dynamic_cast<caf::PdmField<double>*>( filter->findField( "LowerBound" ) );
    auto* upperField = dynamic_cast<caf::PdmField<double>*>( filter->findField( "UpperBound" ) );
    CAF_ASSERT( lowerField && upperField );
    lowerField->setValue( lowerBound );
    upperField->setValue( upperBound );

    view->scheduleGeometryRegen( PROPERTY_FILTERED );
}

//--------------------------------------------------------------------------------------------------
/// Computes the cell visibility and creates the grid parts of the main grid, like the view does when the display
/// model is created. Returns the number of visible cells.
//--------------------------------------------------------------------------------------------------
size_t createVisibleGeometry( RimEclipseView* view, RivCellSetEnum geometryType )
{
    auto* partManager = view->reservoirGridPartManager();

    cvf::ref<cvf::ModelBasicList> model       = new cvf::ModelBasicList;
    const std::vector<size_t>     gridIndices = { 0 };

    if ( geometryType == PROPERTY_FILTERED )
    {
        partManager->appendDynamicGeometryPartsToModel( model.p(), geometryType, 0, gridIndices );
    }
    else
    {
        partManager->appendStaticGeometryPartsToModel( model.p(), geometryType, gridIndices );
    }

    const cvf::UByteArray* visibility = partManager->cellVisibility( geometryType, 0, 0 );

    size_t visibleCount = 0;
    for ( size_t i = 0; i < visibility->size(); i++ )
    {
        if ( ( *visibility )[i] ) visibleCount++;
    }

    EXPECT_GT( model->partCount(), 0u );

    return visibleCount;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// Measures the time and memory use of a large project with
///   - 5 ensembles with 5 realizations, each with 5000 summary vectors
///   - 2 multi plots per ensemble, each with 20 sub plots
///   - a grid case with 3 million active cells
///   - 5 views with different cell and property filters
///
/// The synthetic grid files are written before the measurement starts. The time of "total" is the sum of the
/// phases, including deletion of the plots and the grid case.
///
/// Run with
///   ResInsight-tests --gtest_also_run_disabled_tests --gtest_filter=*LargeProjectPerformance*
//--------------------------------------------------------------------------------------------------
TEST_F( LargeProjectPerformanceFixture, DISABLED_Perf_LargeProject )
{
    using namespace RiaPerformanceTestTools;

    static_assert( wellCount * 5 == summaryVectorCount );
    static_assert( multiPlotsPerEnsemble * subPlotCount <= wellCount );

    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );
    const QString gridFile     = tempDir.filePath( "synthetic_grid.grdecl" );
    const QString porosityFile = tempDir.filePath( "synthetic_poro.grdecl" );
    writeSyntheticGrdecl( gridFile.toStdString(), gridNi, gridNj, gridNk );
    writePorosityFile( porosityFile );

    const size_t      memBefore = currentResidentBytes();
    PeakMemorySampler sampler;

    double totalSeconds = 0.0;

    // Summary ensembles
    const auto addresses = createSummaryAddresses();
    ASSERT_EQ( size_t( summaryVectorCount ), addresses.size() );

    std::vector<RimSummaryEnsemble*> ensembles;
    const double                     ensemblesSeconds = measureSeconds(
        [&]()
        {
            for ( int e = 0; e < ensembleCount; e++ )
            {
                ensembles.push_back( createEnsemble( e, addresses ) );
            }
        } );
    totalSeconds += ensemblesSeconds;

    for ( auto* ensemble : ensembles )
    {
        ASSERT_EQ( size_t( realizationCount ), ensemble->allSummaryCases().size() );
    }

    // Summary plots
    std::vector<std::unique_ptr<RimSummaryMultiPlot>> multiPlots;
    const double                                      plotsSeconds = measureSeconds(
        [&]()
        {
            for ( auto* ensemble : ensembles )
            {
                for ( int m = 0; m < multiPlotsPerEnsemble; m++ )
                {
                    multiPlots.push_back( createMultiPlot( ensemble, addresses, static_cast<size_t>( m * subPlotCount ) ) );
                }
            }
        } );
    totalSeconds += plotsSeconds;

    size_t curveSetCount = 0;
    size_t curveCount    = 0;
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
    EXPECT_EQ( size_t( ensembleCount * multiPlotsPerEnsemble * subPlotCount ), curveSetCount );
    EXPECT_EQ( curveSetCount * realizationCount, curveCount );

    // Grid case
    auto         gridCase    = std::make_unique<RimEclipseInputCase>();
    bool         gridOk      = false;
    const double gridSeconds = measureSeconds( [&]() { gridOk = gridCase->openDataFileSet( { gridFile, porosityFile } ); } );
    totalSeconds += gridSeconds;
    ASSERT_TRUE( gridOk );

    const size_t totalCellCount = gridNi * gridNj * gridNk;
    ASSERT_EQ( totalCellCount, gridCase->eclipseCaseData()->mainGrid()->totalCellCount() );
    ASSERT_EQ( totalCellCount,
               gridCase->eclipseCaseData()->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL )->reservoirActiveCellCount() );

    // Views with different filters. The porosity is 0.05 + 0.25 * k / ( nk - 1 ), so the filter 0.1 - 0.2 selects the
    // layers k = 20 - 59 (1-based 21 - 60).
    const size_t layerCellCount = gridNi * gridNj;

    struct ViewResult
    {
        double seconds      = 0.0;
        size_t visibleCount = 0;
    };

    ViewResult noFilter;
    ViewResult rangeInclude;
    ViewResult rangeExclude;
    ViewResult property;
    ViewResult rangeAndProperty;

    noFilter.seconds = measureSeconds(
        [&]()
        {
            auto* view            = gridCase->createAndAddReservoirView();
            noFilter.visibleCount = createVisibleGeometry( view, ACTIVE );
        } );

    rangeInclude.seconds = measureSeconds(
        [&]()
        {
            auto* view = gridCase->createAndAddReservoirView();
            addRangeFilter( view,
                            RimCellFilter::INCLUDE,
                            1,
                            1,
                            1,
                            static_cast<int>( gridNi / 2 ),
                            static_cast<int>( gridNj / 2 ),
                            static_cast<int>( gridNk ) );
            rangeInclude.visibleCount = createVisibleGeometry( view, RANGE_FILTERED );
        } );

    rangeExclude.seconds = measureSeconds(
        [&]()
        {
            auto* view = gridCase->createAndAddReservoirView();
            addRangeFilter( view,
                            RimCellFilter::EXCLUDE,
                            51,
                            38,
                            26,
                            static_cast<int>( gridNi / 2 ),
                            static_cast<int>( gridNj / 2 ),
                            static_cast<int>( gridNk / 2 ) );
            rangeExclude.visibleCount = createVisibleGeometry( view, RANGE_FILTERED );
        } );

    property.seconds = measureSeconds(
        [&]()
        {
            auto* view = gridCase->createAndAddReservoirView();
            addPorosityFilter( view, 0.1, 0.2 );
            property.visibleCount = createVisibleGeometry( view, PROPERTY_FILTERED );
        } );

    rangeAndProperty.seconds = measureSeconds(
        [&]()
        {
            auto* view = gridCase->createAndAddReservoirView();
            addRangeFilter( view, RimCellFilter::INCLUDE, 1, 1, 41, static_cast<int>( gridNi ), static_cast<int>( gridNj ), 60 );
            addPorosityFilter( view, 0.1, 0.2 );
            rangeAndProperty.visibleCount = createVisibleGeometry( view, PROPERTY_FILTERED );
        } );

    const double viewsSeconds = noFilter.seconds + rangeInclude.seconds + rangeExclude.seconds + property.seconds + rangeAndProperty.seconds;
    totalSeconds += viewsSeconds;

    EXPECT_EQ( totalCellCount, noFilter.visibleCount );
    EXPECT_EQ( totalCellCount / 4, rangeInclude.visibleCount );
    EXPECT_EQ( totalCellCount - ( gridNi / 2 ) * ( gridNj / 2 ) * ( gridNk / 2 ), rangeExclude.visibleCount );
    EXPECT_EQ( 40 * layerCellCount, property.visibleCount );
    EXPECT_EQ( 20 * layerCellCount, rangeAndProperty.visibleCount );

    // Deletion
    const double deleteSeconds = measureSeconds(
        [&]()
        {
            multiPlots.clear();
            gridCase.reset();

            for ( auto* ensemble : ensembles )
            {
                mainCollection()->removeEnsemble( ensemble );
                delete ensemble;
            }
        } );
    totalSeconds += deleteSeconds;

    const size_t peak = sampler.stop();

    std::cout << "[PERF] Summary   : " << ensembleCount << " ensembles x " << realizationCount << " realizations x " << summaryVectorCount
              << " vectors x " << timeStepCount << " time steps\n"
              << "[PERF] Plots     : " << ensembleCount * multiPlotsPerEnsemble << " multi plots x " << subPlotCount << " sub plots\n"
              << "[PERF] Grid      : " << gridNi << " x " << gridNj << " x " << gridNk << " = " << totalCellCount << " cells" << std::endl;

    recordSeconds( "summary_ensembles_create", ensemblesSeconds );
    recordSeconds( "summary_plots_create_and_load", plotsSeconds );
    recordSeconds( "grid_open", gridSeconds );
    recordSeconds( "view_no_filter", noFilter.seconds );
    recordSeconds( "view_range_include", rangeInclude.seconds );
    recordSeconds( "view_range_exclude", rangeExclude.seconds );
    recordSeconds( "view_property_filter", property.seconds );
    recordSeconds( "view_range_and_property_filter", rangeAndProperty.seconds );
    recordSeconds( "delete", deleteSeconds );
    recordSeconds( "total", totalSeconds );
    recordMebibytes( "peak_memory_increase", increase( peak, memBefore ) );
}
