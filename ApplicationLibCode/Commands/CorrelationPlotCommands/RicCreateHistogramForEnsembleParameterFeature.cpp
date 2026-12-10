/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025 Equinor ASA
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

#include "RicCreateHistogramForEnsembleParameterFeature.h"

#include "RicHistogramPlotTools.h"

#include "Histogram/RimEnsembleParameterHistogramDataSource.h"
#include "RimCorrelationPlotCollection.h"
#include "RimCorrelationReportPlot.h"
#include "RimParameterResultCrossPlot.h"
#include "Summary/Ensemble/RimSummaryEnsembleParameter.h"
#include "Summary/RiaSummaryTools.h"

#include "cafSelectionManagerTools.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicCreateHistogramForEnsembleParameterFeature, "RicCreateHistogramForEnsembleParameterFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicCreateHistogramForEnsembleParameterFeature::isCommandEnabled() const
{
    return !selectedEnsembleParameters().empty() || selectedCrossPlot() != nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicCreateHistogramForEnsembleParameterFeature::onActionTriggered( bool isChecked )
{
    if ( auto parameters = selectedEnsembleParameters(); !parameters.empty() )
    {
        auto multiplot     = RicHistogramPlotTools::addNewHistogramMultiplot();
        auto histogramPlot = RicHistogramPlotTools::addNewHistogramPlot( multiplot );

        for ( RimSummaryEnsembleParameter* parameter : parameters )
        {
            auto dataSource = new RimEnsembleParameterHistogramDataSource();
            dataSource->setEnsembleParameter( parameter->name() );
            dataSource->setEnsemble( RiaSummaryTools::ensembleById( parameter->ensembleId() ) );
            RicHistogramPlotTools::createHistogramCurve( histogramPlot, dataSource );
        }
    }
    else if ( auto crossPlot = selectedCrossPlot() )
    {
        auto multiplot     = RicHistogramPlotTools::addNewHistogramMultiplot();
        auto histogramPlot = RicHistogramPlotTools::addNewHistogramPlot( multiplot );

        QString ensembleParameter = crossPlot->ensembleParameter();
        auto    ensembles         = crossPlot->ensembles();
        for ( RimSummaryEnsemble* ensemble : ensembles )
        {
            auto dataSource = new RimEnsembleParameterHistogramDataSource();
            dataSource->setEnsembleParameter( ensembleParameter );
            dataSource->setEnsemble( ensemble );
            RicHistogramPlotTools::createHistogramCurve( histogramPlot, dataSource );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicCreateHistogramForEnsembleParameterFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setIcon( QIcon( ":/SummaryEnsemble.svg" ) );
    actionToSetup->setText( "Create Histogram Plot For Ensemble Parameter" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimParameterResultCrossPlot* RicCreateHistogramForEnsembleParameterFeature::selectedCrossPlot()
{
    auto selectedPlots = caf::selectedObjectsByTypeStrict<RimParameterResultCrossPlot*>();
    if ( selectedPlots.size() == 1 ) return selectedPlots.front();

    if ( auto reportPlot = caf::firstAncestorOfTypeFromSelectedObject<RimCorrelationReportPlot>() )
    {
        return reportPlot->crossPlot();
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimSummaryEnsembleParameter*> RicCreateHistogramForEnsembleParameterFeature::selectedEnsembleParameters()
{
    std::vector<RimSummaryEnsembleParameter*> parameters;
    for ( auto parameter : caf::selectedObjectsByTypeStrict<RimSummaryEnsembleParameter*>() )
    {
        if ( RiaSummaryTools::ensembleById( parameter->ensembleId() ) != nullptr ) parameters.push_back( parameter );
    }

    return parameters;
}
