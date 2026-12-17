/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RicHistogramPlotTools.h"

#include "Histogram/RimEnsembleFractureHistogramDataSource.h"
#include "Histogram/RimEnsembleParameterHistogramDataSource.h"
#include "Histogram/RimEnsembleSummaryVectorHistogramDataSource.h"
#include "Histogram/RimGridStatisticsHistogramDataSource.h"
#include "Histogram/RimHistogramCurve.h"
#include "Histogram/RimHistogramDataSource.h"
#include "Histogram/RimHistogramMultiPlot.h"
#include "Histogram/RimHistogramMultiPlotCollection.h"
#include "Histogram/RimHistogramPlot.h"
#include "RimMainPlotCollection.h"
#include "RimProject.h"
#include "RimSummaryEnsemble.h"

#include "RiaColorTables.h"
#include "RiaGuiApplication.h"

#include "RiuDockWidgetTools.h"
#include "RiuPlotMainWindow.h"
#include "RiuPlotMainWindowTools.h"

#include <algorithm>
#include <memory>

namespace caf
{
template <>
void caf::AppEnum<RicHistogramPlotTools::DataSourceType>::setUp()
{
    addItem( RicHistogramPlotTools::DataSourceType::ENSEMBLE_PARAMETER, "ENSEMBLE_PARAMETER", "Ensemble Parameter" );
    addItem( RicHistogramPlotTools::DataSourceType::GRID_STATISTICS, "GRID_STATISTICS", "Grid Statistics" );
    addItem( RicHistogramPlotTools::DataSourceType::SUMMARY_VECTOR, "SUMMARY_VECTOR", "Summary Vector" );
    addItem( RicHistogramPlotTools::DataSourceType::ENSEMBLE_FRACTURE_STATISTICS, "ENSEMBLE_FRACTURE_STATISTICS", "Ensemble Fracture Statistics" );
    setDefault( RicHistogramPlotTools::DataSourceType::SUMMARY_VECTOR );
}
}; // namespace caf

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RicHistogramPlotTools::DataSourceType> RicHistogramPlotTools::allDataSourceTypes()
{
    return { RicHistogramPlotTools::DataSourceType::ENSEMBLE_PARAMETER,
             RicHistogramPlotTools::DataSourceType::GRID_STATISTICS,
             RicHistogramPlotTools::DataSourceType::SUMMARY_VECTOR,
             RicHistogramPlotTools::DataSourceType::ENSEMBLE_FRACTURE_STATISTICS };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::createDefaultHistogramCurve( RimHistogramPlot* plot, RicHistogramPlotTools::DataSourceType dataSourceType )
{
    if ( !plot ) return;

    auto getDataSourceFromType = []( DataSourceType dataSourceType ) -> RimHistogramDataSource*
    {
        if ( dataSourceType == DataSourceType::ENSEMBLE_PARAMETER )
            return new RimEnsembleParameterHistogramDataSource();
        else if ( dataSourceType == DataSourceType::GRID_STATISTICS )
            return new RimGridStatisticsHistogramDataSource();
        else if ( dataSourceType == DataSourceType::SUMMARY_VECTOR )
            return new RimEnsembleSummaryVectorHistogramDataSource();
        else if ( dataSourceType == DataSourceType::ENSEMBLE_FRACTURE_STATISTICS )
            return new RimEnsembleFractureHistogramDataSource();
        return nullptr;
    };

    RimHistogramDataSource* dataSource = getDataSourceFromType( dataSourceType );
    if ( !dataSource ) return;

    dataSource->setDefaults();
    createHistogramCurve( plot, dataSource );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::createHistogramCurve( RimHistogramPlot* plot, RimHistogramDataSource* dataSource )
{
    if ( !plot || !dataSource ) return;

    // RiaGuiApplication::instance() asserts internally if called when there is no running GUI
    // application, so check isRunning() first instead of relying on a null check of instance().
    if ( !RiaGuiApplication::isRunning() ) return;

    RiaGuiApplication* app = RiaGuiApplication::instance();

    RimProject* project = app->project();
    if ( !project ) return;

    RimHistogramCurve* newCurve = new RimHistogramCurve();

    newCurve->setDataSource( dataSource );
    newCurve->setAppearanceFromGraphType( plot->graphType() );

    cvf::Color3f curveColor = RiaColorTables::summaryCurveDefaultPaletteColors().cycledColor3f( plot->curveCount() );

    // Use the color of the ensemble if the ensemble defines a color to be used in all plots
    if ( auto ensemble = dataSource->ensemble() )
    {
        if ( auto ensembleColor = ensemble->customColor() ) curveColor = *ensembleColor;
    }
    newCurve->setColor( curveColor );
    newCurve->setFillColor( curveColor );

    RicHistogramPlotTools::addHistogramCurveToPlot( plot, newCurve );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimHistogramMultiPlot* RicHistogramPlotTools::addNewHistogramMultiplot()
{
    auto mainPlotCollection = RimMainPlotCollection::current();
    if ( !mainPlotCollection ) return nullptr;

    auto collection = mainPlotCollection->histogramMultiPlotCollection();
    if ( !collection ) return nullptr;

    return addNewHistogramMultiplot( collection );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimHistogramMultiPlot* RicHistogramPlotTools::addNewHistogramMultiplot( RimHistogramMultiPlotCollection* collection )
{
    if ( !collection ) return nullptr;

    RimHistogramMultiPlot* multiplot = collection->appendHistogramMultiPlot();
    if ( !multiplot ) return nullptr;
    multiplot->dockAsPlotWindow();
    multiplot->setShowWindow( true );
    multiplot->loadDataAndUpdate();
    collection->updateConnectedEditors();

    RiuPlotMainWindowTools::onObjectAppended( multiplot, collection );

    return multiplot;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimHistogramPlot* RicHistogramPlotTools::addNewHistogramPlot( RimHistogramMultiPlot* histogramMultiPlot )
{
    if ( !histogramMultiPlot ) return nullptr;

    RimHistogramPlot* plot = new RimHistogramPlot();
    plot->enableAutoPlotTitle( true );
    histogramMultiPlot->addPlot( plot );

    RiuPlotMainWindowTools::onObjectAppended( plot, histogramMultiPlot );

    return plot;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimHistogramDataSource*> RicHistogramPlotTools::existingDataSources( RimHistogramPlot* plot )
{
    std::vector<RimHistogramDataSource*> sources;
    if ( !plot ) return sources;

    for ( auto curve : plot->histogramCurves() )
    {
        if ( !curve ) continue;

        if ( auto source = curve->dataSource() )
        {
            sources.push_back( source );
        }
    }

    return sources;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::appendEnsembleParameterHistogramCurve( RimHistogramPlot* plot, RimEnsembleParameterHistogramDataSource* dataSource )
{
    // Takes ownership of the data source, which is deleted unless it is used by a new curve
    std::unique_ptr<RimEnsembleParameterHistogramDataSource> ownedDataSource( dataSource );
    if ( !plot || !ownedDataSource ) return;

    for ( auto source : existingDataSources( plot ) )
    {
        if ( auto histSource = dynamic_cast<RimEnsembleParameterHistogramDataSource*>( source ) )
        {
            // check for duplicate
            if ( ( histSource->ensemble() == ownedDataSource->ensemble() ) &&
                 ( histSource->ensembleParameter() == ownedDataSource->ensembleParameter() ) )
            {
                return;
            }
        }
    }

    createHistogramCurve( plot, ownedDataSource.release() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::addHistogramCurveToPlot( RimHistogramPlot* plot, RimHistogramCurve* curve, bool resolveRefs )
{
    if ( !plot || !curve ) return;

    // RiaGuiApplication::instance() asserts internally if called when there is no running GUI
    // application, so check isRunning() first instead of relying on a null check of instance().
    if ( !RiaGuiApplication::isRunning() ) return;

    RiaGuiApplication* app = RiaGuiApplication::instance();

    RimProject* project = app->project();
    if ( project == nullptr ) return;

    plot->addCurveNoUpdate( curve );

    if ( resolveRefs )
    {
        // Resolve references and re-run initAfterRead(), which for a copied curve was called before the references were resolved
        curve->initAfterInsert();

        // The binning mode of a copied curve is unchanged, so no signal sets up the axis scale of the destination plot.
        // Keep the axis scale if other curves already use the axis.
        const auto plotCurves  = plot->histogramCurves();
        const bool isAxisInUse = std::any_of( plotCurves.begin(),
                                              plotCurves.end(),
                                              [curve]( RimHistogramCurve* other )
                                              { return other != curve && other->axisX() == curve->axisX(); } );
        if ( !isAxisInUse ) curve->updateAxisScaleFromBinningMode();
    }

    plot->loadDataAndUpdate();
    plot->updateConnectedEditors();

    RiuPlotMainWindow* mainPlotWindow = app->mainPlotWindow();
    if ( mainPlotWindow ) mainPlotWindow->updateMultiPlotToolBar();

    RiuPlotMainWindowTools::onObjectAppended( curve, plot );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::set<QString> RicHistogramPlotTools::existingEnsembleParameters( RimHistogramPlot* plot )
{
    std::set<QString> foundParameters;
    if ( !plot ) return foundParameters;

    for ( auto source : existingDataSources( plot ) )
    {
        if ( auto histSource = dynamic_cast<RimEnsembleParameterHistogramDataSource*>( source ) )
        {
            foundParameters.insert( histSource->ensembleParameter() );
        }
    }

    return foundParameters;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::set<std::pair<RifEclipseSummaryAddress, QDateTime>> RicHistogramPlotTools::existingSummaryVectors( RimHistogramPlot* plot )
{
    std::set<std::pair<RifEclipseSummaryAddress, QDateTime>> foundVectors;
    if ( !plot ) return foundVectors;

    for ( auto source : existingDataSources( plot ) )
    {
        if ( auto histSource = dynamic_cast<RimEnsembleSummaryVectorHistogramDataSource*>( source ) )
        {
            foundVectors.insert( { histSource->summaryAddress(), histSource->timeStep() } );
        }
    }

    return foundVectors;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::set<RimHistogramMultiPlot*> RicHistogramPlotTools::selectedHistogramMultiPlots()
{
    std::set<RimHistogramMultiPlot*> plots;

    auto selectedTreeViewItems = RiuDockWidgetTools::selectedItemsInTreeView( RiuDockWidgetTools::plotMainWindowPlotsTreeName() );
    for ( auto item : selectedTreeViewItems )
    {
        if ( auto object = dynamic_cast<caf::PdmObjectHandle*>( item ) )
        {
            if ( auto multiPlot = object->firstAncestorOrThisOfType<RimHistogramMultiPlot>() )
            {
                plots.insert( multiPlot );
            }
        }
    }

    return plots;
}

//--------------------------------------------------------------------------------------------------
/// Recreate the data sources shown in the plot for the given ensemble
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::appendEnsembleToHistogram( RimHistogramPlot* plot, RimSummaryEnsemble* ensemble )
{
    if ( !plot || !ensemble ) return;

    appendEnsembleCurves( plot, ensemble, existingEnsembleParameters( plot ), existingSummaryVectors( plot ) );
}

//--------------------------------------------------------------------------------------------------
/// Create a new plot in the multi plot for each existing plot, showing the same ensemble parameters and summary vectors for the
/// given ensemble. A plot is not created if the ensemble already has a plot of its own with the same content.
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::appendPlotsForEnsembles( RimHistogramMultiPlot* multiPlot, const std::vector<RimSummaryEnsemble*>& ensembles )
{
    if ( !multiPlot ) return;

    using PlotContent = std::pair<std::set<QString>, std::set<std::pair<RifEclipseSummaryAddress, QDateTime>>>;

    auto ensemblesInPlot = []( RimHistogramPlot* plot )
    {
        std::set<RimSummaryEnsemble*> plotEnsembles;
        for ( auto source : existingDataSources( plot ) )
        {
            if ( source->ensemble() ) plotEnsembles.insert( source->ensemble() );
        }
        return plotEnsembles;
    };

    auto contentOf = []( RimHistogramPlot* plot ) -> PlotContent
    { return { existingEnsembleParameters( plot ), existingSummaryVectors( plot ) }; };

    const auto sourcePlots = multiPlot->histogramPlots();

    bool isPlotAdded = false;

    for ( auto ensemble : ensembles )
    {
        if ( !ensemble || !ensemble->isEnsemble() ) continue;

        // Content already shown for this ensemble alone is not duplicated
        std::set<PlotContent> existingContent;
        bool                  hasEnsembleContent = false;
        for ( auto sourcePlot : sourcePlots )
        {
            const auto plotEnsembles = ensemblesInPlot( sourcePlot );

            hasEnsembleContent = hasEnsembleContent || !plotEnsembles.empty();
            if ( plotEnsembles == std::set<RimSummaryEnsemble*>{ ensemble } )
            {
                existingContent.insert( contentOf( sourcePlot ) );
            }
        }

        if ( !hasEnsembleContent )
        {
            appendEnsembleCurves( addNewHistogramPlot( multiPlot ), ensemble, {}, {} );
            isPlotAdded = true;
        }
        else
        {
            for ( auto sourcePlot : sourcePlots )
            {
                const auto content   = contentOf( sourcePlot );
                const bool hasData   = !content.first.empty() || !content.second.empty();
                const bool isNewPlot = hasData && existingContent.insert( content ).second;

                if ( isNewPlot )
                {
                    appendEnsembleCurves( addNewHistogramPlot( multiPlot ), ensemble, content.first, content.second );
                    isPlotAdded = true;
                }
            }
        }
    }

    if ( !isPlotAdded ) return;

    // The sub plots are added before their curves are created, so the layout must be updated when all curves are in place
    multiPlot->loadDataAndUpdate();
}

//--------------------------------------------------------------------------------------------------
/// Create curves for the given ensemble parameters and summary vectors. A curve for the default ensemble parameter is created if
/// both are empty.
//--------------------------------------------------------------------------------------------------
void RicHistogramPlotTools::appendEnsembleCurves( RimHistogramPlot*                                               plot,
                                                  RimSummaryEnsemble*                                             ensemble,
                                                  const std::set<QString>&                                        parameters,
                                                  const std::set<std::pair<RifEclipseSummaryAddress, QDateTime>>& summaryVectors )
{
    if ( !plot || !ensemble ) return;

    if ( parameters.empty() && summaryVectors.empty() )
    {
        auto newDataSource = new RimEnsembleParameterHistogramDataSource();
        newDataSource->setEnsemble( ensemble );
        newDataSource->setDefaultEnsembleParameter();
        appendEnsembleParameterHistogramCurve( plot, newDataSource );
        return;
    }

    for ( auto& parameter : parameters )
    {
        auto newDataSource = new RimEnsembleParameterHistogramDataSource();
        newDataSource->setEnsemble( ensemble );
        newDataSource->setEnsembleParameter( parameter );
        appendEnsembleParameterHistogramCurve( plot, newDataSource );
    }

    for ( const auto& [address, timeStep] : summaryVectors )
    {
        auto newDataSource = new RimEnsembleSummaryVectorHistogramDataSource();
        newDataSource->setEnsemble( ensemble );
        newDataSource->setSummaryAddress( address );
        newDataSource->setTimeStep( timeStep );
        createHistogramCurve( plot, newDataSource );
    }
}