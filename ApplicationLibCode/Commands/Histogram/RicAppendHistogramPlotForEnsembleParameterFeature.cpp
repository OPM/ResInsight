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

#include "RicAppendHistogramPlotForEnsembleParameterFeature.h"

#include "RicHistogramPlotTools.h"

#include "Histogram/RimHistogramMultiPlot.h"
#include "Summary/Ensemble/RimSummaryEnsembleParameter.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicAppendHistogramPlotForEnsembleParameterFeature, "RicAppendHistogramPlotForEnsembleParameterFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicAppendHistogramPlotForEnsembleParameterFeature::onActionTriggered( bool isChecked )
{
    auto parameters = selectedParameters();
    if ( parameters.empty() ) return;

    std::vector<caf::PdmObjectHandle*> objects( parameters.begin(), parameters.end() );

    for ( auto multiPlot : RicHistogramPlotTools::selectedHistogramMultiPlots() )
    {
        multiPlot->handleDroppedObjects( objects );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicAppendHistogramPlotForEnsembleParameterFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Append Plot" );
    actionToSetup->setIcon( QIcon( ":/SummaryPlotLight16x16.png" ) );
}
