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

#include "RicAppendHistogramForEnsembleParameterFeature.h"

#include "RicHistogramPlotTools.h"

#include "Histogram/RimHistogramMultiPlot.h"
#include "Histogram/RimHistogramPlot.h"
#include "Summary/Ensemble/RimSummaryEnsembleParameter.h"

#include "cafSelectionManager.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicAppendHistogramForEnsembleParameterFeature, "RicAppendHistogramForEnsembleParameterFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicAppendHistogramForEnsembleParameterFeature::isCommandEnabled() const
{
    return !selectedParameters().empty() && !RicHistogramPlotTools::selectedHistogramMultiPlots().empty();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicAppendHistogramForEnsembleParameterFeature::onActionTriggered( bool isChecked )
{
    auto parameters = selectedParameters();
    if ( parameters.empty() ) return;

    std::vector<caf::PdmObjectHandle*> objects( parameters.begin(), parameters.end() );

    for ( auto multiPlot : RicHistogramPlotTools::selectedHistogramMultiPlots() )
    {
        for ( auto plot : multiPlot->histogramPlots() )
        {
            plot->handleDroppedObjects( objects );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicAppendHistogramForEnsembleParameterFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Append Histogram" );
    actionToSetup->setIcon( QIcon( ":/SummaryCurve16x16.png" ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimSummaryEnsembleParameter*> RicAppendHistogramForEnsembleParameterFeature::selectedParameters()
{
    std::vector<RimSummaryEnsembleParameter*> parameters;
    for ( auto parameter : caf::SelectionManager::instance()->objectsByType<RimSummaryEnsembleParameter>() )
    {
        // Parameters the histogram plots cannot show, e.g. those of an ensemble no longer in the project, are ignored
        if ( RimHistogramPlot::isDroppableObject( parameter ) ) parameters.push_back( parameter );
    }
    return parameters;
}
