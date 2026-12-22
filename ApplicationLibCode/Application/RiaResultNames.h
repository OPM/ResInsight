/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2011-     Statoil ASA
//  Copyright (C) 2013-     Ceetron Solutions AS
//  Copyright (C) 2011-2012 Ceetron AS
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

#pragma once

class RigEclipseResultAddress;

#include <QString>

#include <set>
#include <vector>

namespace RiaResultNames
{
bool isPerCellFaceResult( const QString& resultName );
bool isLogarithmicResult( const QString& resultName );
bool isFlowResultWithBothPosAndNegValues( const QString& resultName );
bool isCategoryResult( const QString& resultName );

QString undefinedResultName();
QString undefinedGridFaultName();
QString undefinedGridFaultWithInactiveName();
QString combinedTransmissibilityResultName();
QString combinedWaterFluxResultName();
QString combinedOilFluxResultName();
QString combinedGasFluxResultName();

QString ternarySaturationResultName();
QString combinedMultResultName();

QString eqlnumResultName();

QString riTranXResultName();
QString riTranYResultName();
QString riTranZResultName();
QString combinedRiTranResultName();

QString riMultXResultName();
QString riMultYResultName();
QString riMultZResultName();
QString combinedRiMultResultName();

QString riNncCells();

QString riAreaNormTranXResultName();
QString riAreaNormTranYResultName();
QString riAreaNormTranZResultName();
QString combinedRiAreaNormTranResultName();

QString riCellVolumeResultName();
QString riOilVolumeResultName();
QString mobilePoreVolumeName();
QString riPorvSoil();
QString riPorvSgas();
QString riPorvSoilSgas();

QString aquifern();
QString riAquifern();

QString faultReactAssessmentPrefix();

QString completionTypeResultName();

QString                 indexIResultName( bool isRadial );
QString                 indexJResultName( bool isRadial );
QString                 indexKResultName();
RigEclipseResultAddress staticIntegerAddress( const QString& resultName );

QString faultDistanceName();
QString facies();

// Nested hybrid grid: per-cell nesting level
// (1 = unrefined base, 2 = first refinement level, 3 = second, ...).
QString refine();

QString porv();
QString rockv();
QString soil();
QString sgas();
QString swat();
QString pressure();

QString sowcr();
QString sogcr();
QString sgcr();
QString convergence();

QString opernum();
QString bordnum();

// Well path derived results
QString wbsAzimuthResult();
QString wbsInclinationResult();
QString wbsPPResult();
QString wbsSHResult();
QString wbsSHMkResult();
QString wbsOBGResult();
QString wbsFGResult();
QString wbsSFGResult();
QString wbsFGMkExpResult();
QString wbsFGMkMinResult();
QString wbsSHMkExpResult();
QString wbsSHMkMinResult();
QString wbsSHMkMaxResult();
QString wbsPPMinResult();
QString wbsPPMaxResult();
QString wbsPPExpResult();
QString wbsPPInitialResult();

// grid quality results
QString           qcMinangleTopbase();
QString           qcMaxangleTopbase();
QString           qcMinangleTopbaseProj();
QString           qcMaxangleTopbaseProj();
QString           qcMinangleSides();
QString           qcMaxangleSides();
QString           qcCollapsed();
QString           qcFaulted();
QString           qcNegativeThickness();
QString           qcConcaveProj();
QString           qcIsolated();
QString           qcMaxPillarDeviation();
QString           qcGapBelow();
QString           qcInactiveNnc();
std::set<QString> qcResultNames();

// Fault results
QString           formationBinaryAllanResultName();
QString           formationAllanResultName();
std::set<QString> nncResultNames();

QString satnumResult();
QString imbnumResult();

// List of well path derived results
std::vector<QString> wbsAngleResultNames();
std::vector<QString> wbsDerivedResultNames();

QString activeFormationNamesResultName();

}; // namespace RiaResultNames
