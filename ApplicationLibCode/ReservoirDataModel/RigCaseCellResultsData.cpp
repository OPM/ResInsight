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

#include "RigCaseCellResultsData.h"

#include "RiaDefines.h"
#include "RiaLogging.h"
#include "RiaPreferencesGrid.h"
#include "RiaResultNames.h"

#include "RifReaderEclipseOutput.h"
#include "RifReaderOpmCommon.h"

#include "RigAllanDiagramData.h"
#include "RigCaseCellResultCalculator.h"
#include "RigCell.h"
#include "RigEclipseAllanFaultsStatCalc.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseMultiPropertyStatCalc.h"
#include "RigEclipseNativeStatCalc.h"
#include "RigEclipseResultCalculator.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigEclipseResultInfo.h"
#include "RigFormationNames.h"
#include "RigLocalGrid.h"
#include "RigMainGrid.h"
#include "RigNestedHybridGridResultTools.h"
#include "RigStatisticsDataCache.h"
#include "RigStatisticsMath.h"
#include "RigTypeSafeIndex.h"

#include "RimEclipseCase.h"

#include "cafAssert.h"
#include "cafProgressInfo.h"

#include <QDateTime>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigCaseCellResultsData::RigCaseCellResultsData( RigEclipseCaseData* ownerCaseData, RiaDefines::PorosityModelType porosityModel )
    : m_activeCellInfo( nullptr )
    , m_porosityModel( porosityModel )
{
    CAF_ASSERT( ownerCaseData != nullptr );
    CAF_ASSERT( ownerCaseData->mainGrid() != nullptr );

    m_ownerCaseData = ownerCaseData;
    m_ownerMainGrid = ownerCaseData->mainGrid();

    m_allanDiagramData = new RigAllanDiagramData;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setMainGrid( RigMainGrid* ownerGrid )
{
    m_ownerMainGrid = ownerGrid;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigMainGrid* RigCaseCellResultsData::mainGrid()
{
    return m_ownerMainGrid;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setActiveCellInfo( RigActiveCellInfo* activeCellInfo )
{
    m_activeCellInfo = activeCellInfo;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::minMaxCellScalarValues( const RigEclipseResultAddress& resVarAddr, double& min, double& max )
{
    statistics( resVarAddr )->minMaxCellScalarValues( min, max );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::minMaxCellScalarValues( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex, double& min, double& max )
{
    statistics( resVarAddr )->minMaxCellScalarValues( timeStepIndex, min, max );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::posNegClosestToZero( const RigEclipseResultAddress& resVarAddr, double& pos, double& neg )
{
    statistics( resVarAddr )->posNegClosestToZero( pos, neg );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::posNegClosestToZero( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex, double& pos, double& neg )
{
    statistics( resVarAddr )->posNegClosestToZero( timeStepIndex, pos, neg );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<size_t>& RigCaseCellResultsData::cellScalarValuesHistogram( const RigEclipseResultAddress& resVarAddr )
{
    return statistics( resVarAddr )->cellScalarValuesHistogram();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<size_t>& RigCaseCellResultsData::cellScalarValuesHistogram( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    return statistics( resVarAddr )->cellScalarValuesHistogram( timeStepIndex );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::p10p90CellScalarValues( const RigEclipseResultAddress& resVarAddr, double& p10, double& p90 )
{
    statistics( resVarAddr )->p10p90CellScalarValues( p10, p90 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::p10p90CellScalarValues( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex, double& p10, double& p90 )
{
    statistics( resVarAddr )->p10p90CellScalarValues( timeStepIndex, p10, p90 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::meanCellScalarValues( const RigEclipseResultAddress& resVarAddr, double& meanValue )
{
    statistics( resVarAddr )->meanCellScalarValues( meanValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::meanCellScalarValues( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex, double& meanValue )
{
    statistics( resVarAddr )->meanCellScalarValues( timeStepIndex, meanValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<int>& RigCaseCellResultsData::uniqueCellScalarValues( const RigEclipseResultAddress& resVarAddr )
{
    return statistics( resVarAddr )->uniqueCellScalarValues();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::sumCellScalarValues( const RigEclipseResultAddress& resVarAddr, double& sumValue )
{
    statistics( resVarAddr )->sumCellScalarValues( sumValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::sumCellScalarValues( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex, double& sumValue )
{
    statistics( resVarAddr )->sumCellScalarValues( timeStepIndex, sumValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::mobileVolumeWeightedMean( const RigEclipseResultAddress& resVarAddr, double& meanValue )
{
    statistics( resVarAddr )->mobileVolumeWeightedMean( meanValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::mobileVolumeWeightedMean( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex, double& meanValue )
{
    statistics( resVarAddr )->mobileVolumeWeightedMean( timeStepIndex, meanValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::map<std::string, size_t> RigCaseCellResultsData::resultValueCount() const
{
    std::map<std::string, size_t> memoryUse;

    for ( size_t i = 0; i < m_cellScalarResults.size(); i++ )
    {
        if ( allocatedValueCount( i ) > 0 )
        {
            memoryUse[m_resultInfos[i].resultName().toStdString()] = allocatedValueCount( i );
        }
    }

    return memoryUse;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::resultCount() const
{
    return m_cellScalarResults.size();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::timeStepCount( const RigEclipseResultAddress& resVarAddr ) const
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    CAF_ASSERT( scalarResultIndex < resultCount() );

    return m_cellScalarResults[scalarResultIndex].size();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<std::vector<double>>& RigCaseCellResultsData::cellScalarResults( const RigEclipseResultAddress& resVarAddr ) const
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );

    CAF_ASSERT( scalarResultIndex < resultCount() );

    return m_cellScalarResults[scalarResultIndex];
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::vector<double>>* RigCaseCellResultsData::modifiableCellScalarResultTimesteps( const RigEclipseResultAddress& resVarAddr )
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );

    CAF_ASSERT( scalarResultIndex < resultCount() );

    return &( m_cellScalarResults[scalarResultIndex] );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double>* RigCaseCellResultsData::modifiableCellScalarResult( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );

    CAF_ASSERT( scalarResultIndex < resultCount() );
    CAF_ASSERT( timeStepIndex < m_cellScalarResults[scalarResultIndex].size() );

    return &( m_cellScalarResults[scalarResultIndex][timeStepIndex] );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<double>& RigCaseCellResultsData::cellScalarResults( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    CAF_ASSERT( scalarResultIndex < resultCount() );
    CAF_ASSERT( timeStepIndex < m_cellScalarResults[scalarResultIndex].size() );

    return m_cellScalarResults[scalarResultIndex][timeStepIndex];
}

//--------------------------------------------------------------------------------------------------
/// Adds an empty scalar set, and returns the scalarResultIndex to it.
/// if resultName already exists, it just returns the scalarResultIndex to the existing result.
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::findOrCreateScalarResultIndex( const RigEclipseResultAddress& resVarAddrOrg, bool needsToBeStored )
{
    auto resVarAddr( resVarAddrOrg );
    if ( m_resultAliasMap.contains( resVarAddrOrg.resultName() ) )
    {
        resVarAddr.setResultName( m_resultAliasMap[resVarAddrOrg.resultName()] );
    }

    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );

    // If the result exists, do nothing

    if ( scalarResultIndex != cvf::UNDEFINED_SIZE_T )
    {
        return scalarResultIndex;
    }

    // Create the new empty result with metadata

    scalarResultIndex = resultCount();
    m_cellScalarResults.push_back( std::vector<std::vector<double>>() );

    RigEclipseResultInfo resInfo( resVarAddr, needsToBeStored, false, scalarResultIndex );

    m_resultInfos.push_back( resInfo );
    m_addressToResultIndexMap[resVarAddr] = scalarResultIndex;

    // Create statistics calculator and add statistics cache object
    // Todo: Move to a "factory" method

    QString resultName = resVarAddr.resultName();

    cvf::ref<RigStatisticsCalculator> statisticsCalculator;

    if ( resultName == RiaResultNames::combinedTransmissibilityResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();

        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TRANX" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TRANY" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TRANZ" ) );

        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedMultResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();

        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "MULTX" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "MULTX-" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "MULTY" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "MULTY-" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "MULTZ" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "MULTZ-" ) );

        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedRiTranResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riTranXResultName() ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riTranYResultName() ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riTranZResultName() ) );
        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedRiMultResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riMultXResultName() ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riMultYResultName() ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riMultZResultName() ) );
        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedRiAreaNormTranResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riAreaNormTranXResultName() ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riAreaNormTranYResultName() ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                      RiaResultNames::riAreaNormTranZResultName() ) );
        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedWaterFluxResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLRWATI+" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLRWATJ+" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLRWATK+" ) );
        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedOilFluxResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLROILI+" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLROILJ+" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLROILK+" ) );
        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::combinedGasFluxResultName() )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc = new RigEclipseMultiPropertyStatCalc();
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLRGASI+" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLRGASJ+" ) );
        calc->addNativeStatisticsCalculator( this, RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, "FLRGASK+" ) );
        statisticsCalculator = calc;
    }
    else if ( resultName.endsWith( "IJK" ) )
    {
        cvf::ref<RigEclipseMultiPropertyStatCalc> calc     = new RigEclipseMultiPropertyStatCalc();
        QString                                   baseName = resultName.left( resultName.size() - 3 );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::GENERATED, QString( "%1I" ).arg( baseName ) ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::GENERATED, QString( "%1J" ).arg( baseName ) ) );
        calc->addNativeStatisticsCalculator( this,
                                             RigEclipseResultAddress( RiaDefines::ResultCatType::GENERATED, QString( "%1K" ).arg( baseName ) ) );
        statisticsCalculator = calc;
    }
    else if ( resultName == RiaResultNames::formationAllanResultName() || resultName == RiaResultNames::formationBinaryAllanResultName() )
    {
        cvf::ref<RigEclipseAllanFaultsStatCalc> calc = new RigEclipseAllanFaultsStatCalc( m_ownerMainGrid->nncData(), resVarAddr );
        statisticsCalculator                         = calc;
    }
    else
    {
        statisticsCalculator = new RigEclipseNativeStatCalc( this, resVarAddr );
    }

    cvf::ref<RigStatisticsDataCache> dataCache = new RigStatisticsDataCache( statisticsCalculator.p() );
    m_statisticsDataCache.push_back( dataCache.p() );

    return scalarResultIndex;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RigCaseCellResultsData::resultNames( RiaDefines::ResultCatType resType, bool includeAliases ) const
{
    QStringList varList;

    std::vector<RigEclipseResultInfo>::const_iterator it;
    for ( it = m_resultInfos.begin(); it != m_resultInfos.end(); ++it )
    {
        auto resultAddress = it->eclipseResultAddress();
        if ( resultAddress.isDeltaTimeStepActive() || resultAddress.isDeltaCaseActive() || resultAddress.isDivideByCellFaceAreaActive() )
            continue;

        if ( isRadialModel() && ( it->resultName() == "DX" || it->resultName() == "DY" ) ) continue;

        if ( it->resultType() == resType )
        {
            varList.push_back( it->resultName() );

            if ( !includeAliases ) continue;

            for ( auto& [alias, real] : m_resultAliasMap )
            {
                if ( real == it->resultName() )
                {
                    varList.push_back( alias );
                }
            }
        }
    }

    return varList;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigActiveCellInfo* RigCaseCellResultsData::activeCellInfo()
{
    return m_activeCellInfo;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigActiveCellInfo* RigCaseCellResultsData::activeCellInfo() const
{
    return m_activeCellInfo;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::recalculateStatistics( const RigEclipseResultAddress& resVarAddr, const std::set<int>& uniqueValuesOverride )
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    if ( scalarResultIndex < m_cellScalarResults.size() )
    {
        m_statisticsDataCache[scalarResultIndex]->clearAllStatistics();
        if ( !uniqueValuesOverride.empty() )
        {
            m_statisticsDataCache[scalarResultIndex]->setUniqueCellScalarValues( uniqueValuesOverride );
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// Returns whether the result data in question is addressed by Active Cell Index
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::isUsingGlobalActiveIndex( const RigEclipseResultAddress& resVarAddr ) const
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    CAF_ASSERT( scalarResultIndex < m_cellScalarResults.size() );

    if ( m_cellScalarResults[scalarResultIndex].empty() ) return true;

    size_t firstTimeStepResultValueCount = m_cellScalarResults[scalarResultIndex][0].size();
    return firstTimeStepResultValueCount != m_ownerMainGrid->totalCellCount();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::hasFlowDiagUsableFluxes() const
{
    QStringList dynResVarNames = resultNames( RiaDefines::ResultCatType::DYNAMIC_NATIVE );

    bool hasFlowFluxes = true;
    hasFlowFluxes      = dynResVarNames.contains( "FLRWATI+" );
    hasFlowFluxes      = hasFlowFluxes && ( dynResVarNames.contains( "FLROILI+" ) || dynResVarNames.contains( "FLRGASI+" ) );

    return hasFlowFluxes;
}

//--------------------------------------------------------------------------------------------------
/// Time steps reported by the file reader itself, independent of which results (if any) have been
/// loaded so far. gridFileName is only needed for the opm-common reader, which requires it to locate
/// the matching restart file.
//--------------------------------------------------------------------------------------------------
std::vector<QDateTime> RigCaseCellResultsData::allTimeStepDatesFromEclipseReader( const QString& gridFileName ) const
{
    if ( const RifReaderEclipseOutput* rifReaderOutput = dynamic_cast<const RifReaderEclipseOutput*>( m_readerInterface.p() ) )
    {
        return rifReaderOutput->allTimeSteps();
    }

    if ( auto* rifReaderOpmCommon = dynamic_cast<const RifReaderOpmCommon*>( m_readerInterface.p() ) )
    {
        if ( !gridFileName.isEmpty() ) return const_cast<RifReaderOpmCommon*>( rifReaderOpmCommon )->timeStepsOnFile( gridFileName );
    }

    return std::vector<QDateTime>();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<QDateTime> RigCaseCellResultsData::timeStepDates( const RigEclipseResultAddress& resVarAddr ) const
{
    if ( findScalarResultIndexFromAddress( resVarAddr ) < m_resultInfos.size() )
    {
        return m_resultInfos[findScalarResultIndexFromAddress( resVarAddr )].dates();
    }
    else
        return std::vector<QDateTime>();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<QDateTime> RigCaseCellResultsData::timeStepDates() const
{
    RigEclipseResultAddress scalarResWithMostTimeSteps;
    maxTimeStepCount( &scalarResWithMostTimeSteps );

    return timeStepDates( scalarResWithMostTimeSteps );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double> RigCaseCellResultsData::daysSinceSimulationStart() const
{
    RigEclipseResultAddress scalarResWithMostTimeSteps;
    maxTimeStepCount( &scalarResWithMostTimeSteps );

    return daysSinceSimulationStart( scalarResWithMostTimeSteps );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double> RigCaseCellResultsData::daysSinceSimulationStart( const RigEclipseResultAddress& resVarAddr ) const
{
    if ( findScalarResultIndexFromAddress( resVarAddr ) < m_resultInfos.size() )
    {
        return m_resultInfos[findScalarResultIndexFromAddress( resVarAddr )].daysSinceSimulationStarts();
    }
    else
    {
        return std::vector<double>();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
int RigCaseCellResultsData::reportStepNumber( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex ) const
{
    if ( findScalarResultIndexFromAddress( resVarAddr ) < m_resultInfos.size() &&
         m_resultInfos[findScalarResultIndexFromAddress( resVarAddr )].timeStepInfos().size() > timeStepIndex )
        return m_resultInfos[findScalarResultIndexFromAddress( resVarAddr )].timeStepInfos()[timeStepIndex].m_reportNumber;
    else
        return -1;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseTimeStepInfo> RigCaseCellResultsData::timeStepInfos( const RigEclipseResultAddress& resVarAddr ) const
{
    if ( findScalarResultIndexFromAddress( resVarAddr ) < m_resultInfos.size() )
        return m_resultInfos[findScalarResultIndexFromAddress( resVarAddr )].timeStepInfos();
    else
        return std::vector<RigEclipseTimeStepInfo>();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setTimeStepInfos( const RigEclipseResultAddress&             resVarAddr,
                                               const std::vector<RigEclipseTimeStepInfo>& timeStepInfos )
{
    CAF_ASSERT( findScalarResultIndexFromAddress( resVarAddr ) < m_resultInfos.size() );

    m_resultInfos[findScalarResultIndexFromAddress( resVarAddr )].setTimeStepInfos( timeStepInfos );

    std::vector<std::vector<double>>* dataValues = modifiableCellScalarResultTimesteps( resVarAddr );
    dataValues->resize( timeStepInfos.size() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::maxTimeStepCount( RigEclipseResultAddress* resultAddressWithMostTimeSteps ) const
{
    size_t                  maxTsCount = 0;
    RigEclipseResultAddress scalarResultIndexWithMaxTsCount;

    for ( size_t i = 0; i < m_resultInfos.size(); i++ )
    {
        if ( m_resultInfos[i].timeStepInfos().size() > maxTsCount )
        {
            maxTsCount = m_resultInfos[i].timeStepInfos().size();

            if ( resultAddressWithMostTimeSteps )
            {
                *resultAddressWithMostTimeSteps = m_resultInfos[i].eclipseResultAddress();
            }
        }
    }

    return maxTsCount;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RigCaseCellResultsData::makeResultNameUnique( const QString& resultNameProposal ) const
{
    QString newResultName = resultNameProposal;
    int     nameNum       = 1;
    int     stringLength  = newResultName.size();
    while ( true )
    {
        if ( !hasResultEntry( RigEclipseResultAddress( newResultName ) ) ) break;

        newResultName.truncate( stringLength );
        newResultName += "_" + QString::number( nameNum );
        ++nameNum;
    }

    return newResultName;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::clearScalarResult( RiaDefines::ResultCatType type, const QString& resultName )
{
    clearScalarResult( RigEclipseResultAddress( type, resultName ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::clearScalarResult( const RigEclipseResultAddress& resultAddress )
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resultAddress );

    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return;

    for ( size_t tsIdx = 0; tsIdx < m_cellScalarResults[scalarResultIndex].size(); ++tsIdx )
    {
        std::vector<double> empty;
        m_cellScalarResults[scalarResultIndex][tsIdx].swap( empty );
    }

    recalculateStatistics( resultAddress );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::clearAllResults()
{
    m_cellScalarResults.clear();
    m_resultInfos.clear();
    m_addressToResultIndexMap.clear();
    m_statisticsDataCache.clear();
}

//--------------------------------------------------------------------------------------------------
/// Removes all the actual numbers put into this object, and frees up the memory.
/// Does not touch the metadata in any way
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::freeAllocatedResultsData( const std::vector<RiaDefines::ResultCatType>& categoriesToExclude,
                                                       std::optional<size_t>                         timeStepIndexToRelease )
{
    for ( size_t resultIdx = 0; resultIdx < m_cellScalarResults.size(); ++resultIdx )
    {
        if ( resultIdx < m_resultInfos.size() )
        {
            auto resultCategory = m_resultInfos[resultIdx].eclipseResultAddress().resultCatType();
            if ( std::find( categoriesToExclude.begin(), categoriesToExclude.end(), resultCategory ) != categoriesToExclude.end() )
            {
                // Keep generated results for these categories
                continue;
            }
        }

        for ( size_t index = 0; index < m_cellScalarResults[resultIdx].size(); index++ )
        {
            if ( timeStepIndexToRelease.has_value() && index != timeStepIndexToRelease.value() )
            {
                // Keep generated results for these time steps
                continue;
            }

            auto& dataForTimeStep = m_cellScalarResults[resultIdx][index];

            if ( !dataForTimeStep.empty() )
            {
                // Using swap with an empty vector as that is the safest way to really get rid of the allocated data in a
                // vector
                std::vector<double> empty;
                dataForTimeStep.swap( empty );
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::isResultLoaded( const RigEclipseResultAddress& resultAddr ) const
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resultAddr );

    CAF_ASSERT( scalarResultIndex != cvf::UNDEFINED_SIZE_T );
    if ( scalarResultIndex != cvf::UNDEFINED_SIZE_T )
    {
        return isDataPresent( scalarResultIndex );
    }
    return false;
}

//--------------------------------------------------------------------------------------------------
/// Make sure we have a result with given type and name, and make sure one "timestep" result vector
// for the static result values are allocated
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::addStaticScalarResult( RiaDefines::ResultCatType  type,
                                                      const QString&             resultName,
                                                      bool                       needsToBeStored,
                                                      size_t                     resultValueCount,
                                                      RiaDefines::ResultDataType dataType )
{
    size_t resultIdx = findOrCreateScalarResultIndex( RigEclipseResultAddress( type, dataType, resultName ), needsToBeStored );

    m_cellScalarResults[resultIdx].resize( 1, std::vector<double>() );
    m_cellScalarResults[resultIdx][0].resize( resultValueCount, HUGE_VAL );

    return resultIdx;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultAddress RigCaseCellResultsData::defaultResult() const
{
    auto allResults = existingResults();

    // Completion Type is a category result, and is not useful as a default result. See issue #14486.
    auto isCandidateResult = []( const RigEclipseResultAddress& adr, RiaDefines::ResultCatType category )
    { return adr.resultCatType() == category && adr.resultName() != RiaResultNames::completionTypeResultName(); };

    auto preferredResult = RiaPreferencesGrid::current()->preferredDynamicResult();
    if ( preferredResult == RiaResultNames::undefinedResultName() )
    {
        return RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::undefinedResultName() );
    }

    if ( maxTimeStepCount() > 0 )
    {
        if ( m_ownerCaseData )
        {
            // Check which results are available
            const auto phases = m_ownerCaseData->availablePhases();

            const RigEclipseResultAddress soilAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::soil() );
            const RigEclipseResultAddress sgasAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::sgas() );

            bool soilAvailable = phases.contains( RiaDefines::PhaseType::OIL_PHASE ) && hasResultEntry( soilAddress );
            bool sgasAvailable = phases.contains( RiaDefines::PhaseType::GAS_PHASE ) && hasResultEntry( sgasAddress );

            if ( preferredResult == RiaResultNames::soil() )
            {
                if ( soilAvailable ) return soilAddress;
                if ( sgasAvailable ) return sgasAddress;
            }
            else if ( preferredResult == RiaResultNames::sgas() )
            {
                if ( sgasAvailable ) return sgasAddress;
                if ( soilAvailable ) return soilAddress;
            }

            const RigEclipseResultAddress defaultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, preferredResult );
            if ( hasResultEntry( defaultAddress ) ) return defaultAddress;

            RiaLogging::warning( std::format( "Unable to find default dynamic result {}", preferredResult.toStdString() ) );
        }

        auto dynamicResult = std::find_if( allResults.begin(),
                                           allResults.end(),
                                           [&isCandidateResult]( const RigEclipseResultAddress& adr )
                                           { return isCandidateResult( adr, RiaDefines::ResultCatType::DYNAMIC_NATIVE ); } );

        if ( dynamicResult != allResults.end() ) return *dynamicResult;
    }

    // If any input property exists, use that
    auto inputProperty = std::find_if( allResults.begin(),
                                       allResults.end(),
                                       [&isCandidateResult]( const RigEclipseResultAddress& adr )
                                       { return isCandidateResult( adr, RiaDefines::ResultCatType::INPUT_PROPERTY ); } );

    if ( inputProperty != allResults.end() ) return *inputProperty;

    // If any static property exists, use that
    auto staticResult = std::find_if( allResults.begin(),
                                      allResults.end(),
                                      [&isCandidateResult]( const RigEclipseResultAddress& adr )
                                      { return isCandidateResult( adr, RiaDefines::ResultCatType::STATIC_NATIVE ); } );

    if ( staticResult != allResults.end() ) return *staticResult;

    // No results available, use "None"
    return RigEclipseResultAddress( RiaDefines::ResultCatType::DYNAMIC_NATIVE, RiaResultNames::undefinedResultName() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::updateResultName( RiaDefines::ResultCatType resultType, const QString& oldName, const QString& newName )
{
    bool anyNameUpdated = false;

    for ( auto& it : m_resultInfos )
    {
        if ( it.resultType() == resultType && it.resultName() == oldName )
        {
            anyNameUpdated = true;
            it.setResultName( newName );
        }
    }

    return anyNameUpdated;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<double>* RigCaseCellResultsData::getResultIndexableStaticResult( RigActiveCellInfo*      actCellInfo,
                                                                                   RigCaseCellResultsData* gridCellResults,
                                                                                   QString                 resultName,
                                                                                   std::vector<double>&    activeCellsResultsTempContainer )
{
    size_t                  resultCellCount    = actCellInfo->reservoirActiveCellCount();
    size_t                  reservoirCellCount = actCellInfo->reservoirCellCount();
    RigEclipseResultAddress resVarAddr( RiaDefines::ResultCatType::STATIC_NATIVE, resultName );

    size_t scalarResultIndexPorv = gridCellResults->findOrLoadKnownScalarResult( resVarAddr );

    if ( scalarResultIndexPorv == cvf::UNDEFINED_SIZE_T ) return nullptr;

    const std::vector<double>* porvResults = &( gridCellResults->cellScalarResults( resVarAddr, 0 ) );

    if ( !gridCellResults->isUsingGlobalActiveIndex( resVarAddr ) )
    {
        // PORV is given for all cells

        activeCellsResultsTempContainer.resize( resultCellCount, HUGE_VAL );

        for ( size_t globalCellIndex = 0; globalCellIndex < reservoirCellCount; globalCellIndex++ )
        {
            size_t resultIdx = actCellInfo->cellResultIndex( ReservoirCellIndex( globalCellIndex ) ).value();
            if ( resultIdx != cvf::UNDEFINED_SIZE_T )
            {
                activeCellsResultsTempContainer[resultIdx] = porvResults->at( globalCellIndex );
            }
        }
        return &activeCellsResultsTempContainer;
    }
    else
    {
        return porvResults;
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const std::vector<RigEclipseResultInfo>& RigCaseCellResultsData::infoForEachResultIndex() const
{
    return m_resultInfos;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::mustBeCalculated( const RigEclipseResultAddress& resultAddress ) const
{
    return mustBeCalculated( findScalarResultIndexFromAddress( resultAddress ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::mustBeCalculated( size_t scalarResultIndex ) const
{
    std::vector<RigEclipseResultInfo>::const_iterator it;
    for ( it = m_resultInfos.begin(); it != m_resultInfos.end(); ++it )
    {
        if ( it->gridScalarResultIndex() == scalarResultIndex )
        {
            return it->mustBeCalculated();
        }
    }

    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setMustBeCalculated( size_t scalarResultIndex )
{
    std::vector<RigEclipseResultInfo>::iterator it;
    for ( it = m_resultInfos.begin(); it != m_resultInfos.end(); ++it )
    {
        if ( it->gridScalarResultIndex() == scalarResultIndex )
        {
            it->setMustBeCalculated( true );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::eraseAllSourSimData()
{
    for ( size_t i = 0; i < m_resultInfos.size(); i++ )
    {
        RigEclipseResultInfo& ri = m_resultInfos[i];
        if ( ri.resultType() == RiaDefines::ResultCatType::SOURSIMRL )
        {
            ri.setResultType( RiaDefines::ResultCatType::REMOVED );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setRemovedTagOnGeneratedResult( const RigEclipseResultAddress& resultAddress )
{
    CAF_ASSERT( resultAddress.resultCatType() == RiaDefines::ResultCatType::GENERATED );

    for ( auto& it : m_resultInfos )
    {
        if ( it.resultType() == RiaDefines::ResultCatType::GENERATED && it.resultName() == resultAddress.resultName() )
        {
            it.setResultType( RiaDefines::ResultCatType::REMOVED );
            return;
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::createPlaceholderResultEntries()
{
    // A calculator can depend on entries created by another calculator, so repeat until no new entries are created
    const auto calculators = RigEclipseResultCalculatorRegistry::instance().calculators();
    for ( bool entryCreated = true; entryCreated; )
    {
        entryCreated = false;

        for ( auto calculator : calculators )
        {
            for ( const auto& addr : calculator->providedResults( *this ) )
            {
                if ( hasResultEntry( addr ) ) continue;

                createComputedEntry( addr, calculator->scope() );

                // Stop if the entry is not found using the address it was created from, to avoid an endless loop
                const bool isEntryFound = hasResultEntry( addr );
                CAF_ASSERT( isEntryFound && "A result calculator provides an address not found after creating the entry" );
                if ( isEntryFound ) entryCreated = true;
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigCaseCellResultsData::existingResults() const
{
    std::vector<RigEclipseResultAddress> addresses;
    for ( const auto& ri : m_resultInfos )
    {
        addresses.emplace_back( ri.eclipseResultAddress() );
    }

    return addresses;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigEclipseResultInfo* RigCaseCellResultsData::resultInfo( const RigEclipseResultAddress& resVarAddr ) const
{
    size_t index = findScalarResultIndexFromAddress( resVarAddr );
    if ( index < m_resultInfos.size() )
    {
        return &( m_resultInfos[index] );
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::ensureKnownResultLoaded( const RigEclipseResultAddress& resultAddress )
{
    size_t resultIndex = findOrLoadKnownScalarResult( resultAddress );

    return ( resultIndex != cvf::UNDEFINED_SIZE_T );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::findAndLoadResultByName( const QString&                                resultName,
                                                      const std::vector<RiaDefines::ResultCatType>& resultCategorySearchOrder )
{
    RigEclipseResultAddress adr( resultName );

    size_t resultIndex = findOrLoadKnownScalarResultByResultTypeOrder( adr, resultCategorySearchOrder );

    return ( resultIndex != cvf::UNDEFINED_SIZE_T );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::hasResultEntry( const RigEclipseResultAddress& resultAddress ) const
{
    size_t resultIndex = findScalarResultIndexFromAddress( resultAddress );

    return ( resultIndex != cvf::UNDEFINED_SIZE_T );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::createResultEntry( const RigEclipseResultAddress& resultAddress, bool needsToBeStored )
{
    findOrCreateScalarResultIndex( resultAddress, needsToBeStored );
}

//--------------------------------------------------------------------------------------------------
/// Update the data type of an existing result entry. Equality/ordering on RigEclipseResultAddress
/// ignores dataType, so overwriting a property with a different dataType does not update the
/// persisted metadata unless we explicitly patch it here.
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::updateResultDataType( const RigEclipseResultAddress& resultAddress, RiaDefines::ResultDataType dataType )
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resultAddress );
    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return false;

    m_resultInfos[scalarResultIndex].m_resultAddress.setDataType( dataType );
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::findOrLoadKnownScalarResult( const RigEclipseResultAddress& resVarAddrOrg )
{
    auto resVarAddr( resVarAddrOrg );

    if ( m_resultAliasMap.contains( resVarAddrOrg.resultName() ) )
    {
        resVarAddr.setResultName( m_resultAliasMap[resVarAddrOrg.resultName()] );
    }

    if ( !resVarAddr.isValid() )
    {
        return cvf::UNDEFINED_SIZE_T;
    }
    else if ( resVarAddr.resultCatType() == RiaDefines::ResultCatType::UNDEFINED )
    {
        std::vector<RiaDefines::ResultCatType> searchOrder = { RiaDefines::ResultCatType::STATIC_NATIVE,
                                                               RiaDefines::ResultCatType::DYNAMIC_NATIVE,
                                                               RiaDefines::ResultCatType::SOURSIMRL,
                                                               RiaDefines::ResultCatType::GENERATED,
                                                               RiaDefines::ResultCatType::INPUT_PROPERTY,
                                                               RiaDefines::ResultCatType::FORMATION_NAMES,
                                                               RiaDefines::ResultCatType::QUALITY_CONTROL };

        size_t scalarResultIndex = findOrLoadKnownScalarResultByResultTypeOrder( resVarAddr, searchOrder );

        return scalarResultIndex;
    }

    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );

    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return cvf::UNDEFINED_SIZE_T;

    RiaDefines::ResultCatType type       = resVarAddr.resultCatType();
    QString                   resultName = resVarAddr.resultName();

    if ( resVarAddr.isDeltaCaseActive() || resVarAddr.isDeltaTimeStepActive() )
    {
        if ( !RigCaseCellResultCalculator::computeDifference( m_ownerCaseData, m_porosityModel, resVarAddr ) )
        {
            return cvf::UNDEFINED_SIZE_T;
        }

        return scalarResultIndex;
    }

    if ( resVarAddr.isDivideByCellFaceAreaActive() )
    {
        if ( !isDataPresent( scalarResultIndex ) )
        {
            if ( !RigCaseCellResultCalculator::computeDivideByCellFaceArea( m_ownerMainGrid, m_ownerCaseData, m_porosityModel, resVarAddr ) )

            {
                return cvf::UNDEFINED_SIZE_T;
            }
        }

        return scalarResultIndex;
    }

    if ( mustBeCalculated( scalarResultIndex ) )
    {
        if ( auto calculator = RigEclipseResultCalculatorRegistry::instance().findCalculator( *this, resVarAddr ) )
        {
            if ( !hasDataFor( scalarResultIndex, calculator->scope() ) )
            {
                computeWithCalculator( *calculator, resVarAddr );
            }

            return scalarResultIndex;
        }
    }

    if ( isDataPresent( scalarResultIndex ) )
    {
        return scalarResultIndex;
    }

    if ( type == RiaDefines::ResultCatType::GENERATED )
    {
        return cvf::UNDEFINED_SIZE_T;
    }

    if ( m_readerInterface.notNull() )
    {
        // Add one more result to result container
        size_t timeStepCount = infoForEachResultIndex()[scalarResultIndex].timeStepInfos().size();

        size_t tempGridCellCount = m_ownerMainGrid->totalTemporaryGridCellCount();

        if ( type == RiaDefines::ResultCatType::DYNAMIC_NATIVE && timeStepCount > 0 )
        {
            m_cellScalarResults[scalarResultIndex].resize( timeStepCount );

            size_t i;
            for ( i = 0; i < timeStepCount; i++ )
            {
                std::vector<double>& values = m_cellScalarResults[scalarResultIndex][i];
                if ( !m_readerInterface->dynamicResult( resultName, m_porosityModel, i, &values ) )
                {
                    values.clear();
                }
                else
                {
                    if ( tempGridCellCount > 0 && !values.empty() )
                    {
                        values.resize( values.size() + tempGridCellCount, std::numeric_limits<double>::infinity() );

                        assignValuesToTemporaryLgrs( resultName, values );
                    }

                    RigNestedHybridGridResultTools::assignValuesToLgrs( this, values );
                }
            }
        }
        else if ( type == RiaDefines::ResultCatType::STATIC_NATIVE )
        {
            m_cellScalarResults[scalarResultIndex].resize( 1 );

            std::vector<double>& values = m_cellScalarResults[scalarResultIndex][0];
            if ( !m_readerInterface->staticResult( resultName, m_porosityModel, &values ) )
            {
                values.clear();
            }
            else
            {
                if ( tempGridCellCount > 0 && !values.empty() )
                {
                    values.resize( values.size() + tempGridCellCount, std::numeric_limits<double>::infinity() );

                    assignValuesToTemporaryLgrs( resultName, values );
                }

                RigNestedHybridGridResultTools::assignValuesToLgrs( this, values );
            }
        }
    }

    // Handle SourSimRL reading

    if ( type == RiaDefines::ResultCatType::SOURSIMRL )
    {
        RifReaderEclipseOutput* eclReader = dynamic_cast<RifReaderEclipseOutput*>( m_readerInterface.p() );
        if ( eclReader )
        {
            size_t timeStepCount = infoForEachResultIndex()[scalarResultIndex].timeStepInfos().size();

            m_cellScalarResults[scalarResultIndex].resize( timeStepCount );

            size_t i;
            for ( i = 0; i < timeStepCount; i++ )
            {
                std::vector<double>& values = m_cellScalarResults[scalarResultIndex][i];
                eclReader->sourSimRlResult( resultName, i, &values );
            }
        }
    }

    return scalarResultIndex;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::findOrLoadKnownScalarResultByResultTypeOrder( const RigEclipseResultAddress& resVarAddr,
                                                                             const std::vector<RiaDefines::ResultCatType>& resultCategorySearchOrder )
{
    std::set<RiaDefines::ResultCatType> otherResultTypesToSearch = { RiaDefines::ResultCatType::STATIC_NATIVE,
                                                                     RiaDefines::ResultCatType::DYNAMIC_NATIVE,
                                                                     RiaDefines::ResultCatType::SOURSIMRL,
                                                                     RiaDefines::ResultCatType::INPUT_PROPERTY,
                                                                     RiaDefines::ResultCatType::GENERATED,
                                                                     RiaDefines::ResultCatType::FORMATION_NAMES };

    for ( const auto& resultType : resultCategorySearchOrder )
    {
        otherResultTypesToSearch.erase( resultType );
    }

    std::vector<RiaDefines::ResultCatType> resultTypesOrdered = resultCategorySearchOrder;

    for ( const auto& resultType : otherResultTypesToSearch )
    {
        resultTypesOrdered.push_back( resultType );
    }

    for ( const auto& resultType : resultTypesOrdered )
    {
        RigEclipseResultAddress resVarAddressWithType = resVarAddr;
        resVarAddressWithType.setResultCatType( resultType );

        size_t scalarResultIndex = findOrLoadKnownScalarResult( resVarAddressWithType );

        if ( scalarResultIndex != cvf::UNDEFINED_SIZE_T )
        {
            return scalarResultIndex;
        }
    }

    return cvf::UNDEFINED_SIZE_T;
}

//--------------------------------------------------------------------------------------------------
/// This method is intended to be used for multicase cross statistical calculations, when
/// we need process one timestep at a time, freeing memory as we go.
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::findOrLoadKnownScalarResultForTimeStep( const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    RiaDefines::ResultCatType type       = resVarAddr.resultCatType();
    QString                   resultName = resVarAddr.resultName();

    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return cvf::UNDEFINED_SIZE_T;
    if ( type == RiaDefines::ResultCatType::GENERATED ) return scalarResultIndex;

    // Results computed by ResInsight can not be read from file. Skip the computation if data is already present
    // for the requested time step, to avoid repeated recomputation when data for other time steps is released
    // during a calculation.
    if ( mustBeCalculated( scalarResultIndex ) )
    {
        const auto& valuesAllTimeSteps = m_cellScalarResults[scalarResultIndex];
        if ( timeStepIndex < valuesAllTimeSteps.size() && !valuesAllTimeSteps[timeStepIndex].empty() )
        {
            return scalarResultIndex;
        }

        auto calculator = RigEclipseResultCalculatorRegistry::instance().findCalculator( *this, resVarAddr );
        if ( calculator && calculator->scope() == RigEclipseResultScope::SINGLE_TIME_STEP )
        {
            // A case in an ensemble can have fewer time steps than the case defining the time step axis
            if ( timeStepIndex >= maxTimeStepCount() ) return cvf::UNDEFINED_SIZE_T;

            computeWithCalculator( *calculator, resVarAddr, timeStepIndex );

            return scalarResultIndex;
        }

        // Other results (e.g. riOILVOLUME) are computed for all time steps by findOrLoadKnownScalarResult()
        return findOrLoadKnownScalarResult( resVarAddr );
    }

    if ( m_readerInterface.notNull() )
    {
        size_t timeStepCount = infoForEachResultIndex()[scalarResultIndex].timeStepInfos().size();

        bool resultLoadingSuccess = true;

        if ( type == RiaDefines::ResultCatType::DYNAMIC_NATIVE )
        {
            // A case in an ensemble can have fewer time steps than the case defining the time step axis.
            // This also catches the case where timeStepCount is zero, i.e. no time steps are known for
            // this result on this case, which previously fell through and returned scalarResultIndex as
            // if it were valid without ever resizing m_cellScalarResults for it.
            if ( timeStepIndex >= timeStepCount ) return cvf::UNDEFINED_SIZE_T;

            m_cellScalarResults[scalarResultIndex].resize( timeStepCount );

            std::vector<double>& values = m_cellScalarResults[scalarResultIndex][timeStepIndex];
            if ( values.empty() )
            {
                if ( !m_readerInterface->dynamicResult( resultName, m_porosityModel, timeStepIndex, &values ) )
                {
                    resultLoadingSuccess = false;
                }
                else
                {
                    RigNestedHybridGridResultTools::assignValuesToLgrs( this, values );
                }
            }
        }
        else if ( type == RiaDefines::ResultCatType::STATIC_NATIVE )
        {
            m_cellScalarResults[scalarResultIndex].resize( 1 );

            std::vector<double>& values = m_cellScalarResults[scalarResultIndex][0];
            if ( values.empty() )
            {
                if ( !m_readerInterface->staticResult( resultName, m_porosityModel, &values ) )
                {
                    resultLoadingSuccess = false;
                }
                else
                {
                    RigNestedHybridGridResultTools::assignValuesToLgrs( this, values );
                }
            }
        }

        if ( !resultLoadingSuccess )
        {
            // A result present in the meta data can still fail to load from file. This is a run-time condition, not a
            // programming error, so report it instead of asserting.
            RiaLogging::error( QString( "Failed to load result '%1' for time step %2" ).arg( resultName ).arg( timeStepIndex ).toStdString() );
        }
    }

    // Handle SourSimRL reading

    if ( type == RiaDefines::ResultCatType::SOURSIMRL )
    {
        RifReaderEclipseOutput* eclReader = dynamic_cast<RifReaderEclipseOutput*>( m_readerInterface.p() );
        if ( eclReader )
        {
            size_t timeStepCount = infoForEachResultIndex()[scalarResultIndex].timeStepInfos().size();

            m_cellScalarResults[scalarResultIndex].resize( timeStepCount );

            std::vector<double>& values = m_cellScalarResults[scalarResultIndex][timeStepIndex];

            if ( values.empty() )
            {
                eclReader->sourSimRlResult( resultName, timeStepIndex, &values );
            }
        }
    }

    return scalarResultIndex;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigCaseCellResultsData::DepthResultBuffers RigCaseCellResultsData::prepareDepthRelatedResultArrays()
{
    DepthResultBuffers buffers;
    buffers.activeCellInfo = activeCellInfo();
    buffers.actCellCount   = activeCellInfo()->reservoirActiveCellCount();

    // A porosity model with no active cells is left disabled.
    if ( buffers.actCellCount == 0 ) return buffers;

    const size_t actCellCount = buffers.actCellCount;

    size_t depthResultIndex  = findOrLoadKnownScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "DEPTH" ) );
    size_t dxResultIndex     = findOrLoadKnownScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "DX" ) );
    size_t dyResultIndex     = findOrLoadKnownScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "DY" ) );
    size_t dzResultIndex     = findOrLoadKnownScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "DZ" ) );
    size_t topsResultIndex   = findOrLoadKnownScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "TOPS" ) );
    size_t bottomResultIndex = findOrLoadKnownScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, "BOTTOM" ) );

    if ( depthResultIndex == cvf::UNDEFINED_SIZE_T )
    {
        depthResultIndex     = addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, "DEPTH", false, actCellCount );
        buffers.computeDepth = true;
    }

    if ( dxResultIndex == cvf::UNDEFINED_SIZE_T )
    {
        dxResultIndex     = addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, "DX", false, actCellCount );
        buffers.computeDx = true;
    }

    if ( dyResultIndex == cvf::UNDEFINED_SIZE_T )
    {
        dyResultIndex     = addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, "DY", false, actCellCount );
        buffers.computeDy = true;
    }

    if ( dzResultIndex == cvf::UNDEFINED_SIZE_T )
    {
        dzResultIndex     = addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, "DZ", false, actCellCount );
        buffers.computeDz = true;
    }

    if ( topsResultIndex == cvf::UNDEFINED_SIZE_T )
    {
        topsResultIndex     = addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, "TOPS", false, actCellCount );
        buffers.computeTops = true;
    }

    if ( bottomResultIndex == cvf::UNDEFINED_SIZE_T )
    {
        bottomResultIndex     = addStaticScalarResult( RiaDefines::ResultCatType::STATIC_NATIVE, "BOTTOM", false, actCellCount );
        buffers.computeBottom = true;
    }

    std::vector<std::vector<double>>& depth  = m_cellScalarResults[depthResultIndex];
    std::vector<std::vector<double>>& dx     = m_cellScalarResults[dxResultIndex];
    std::vector<std::vector<double>>& dy     = m_cellScalarResults[dyResultIndex];
    std::vector<std::vector<double>>& dz     = m_cellScalarResults[dzResultIndex];
    std::vector<std::vector<double>>& tops   = m_cellScalarResults[topsResultIndex];
    std::vector<std::vector<double>>& bottom = m_cellScalarResults[bottomResultIndex];

    // Make sure the size is at least active cells
    {
        if ( depth[0].size() < actCellCount )
        {
            depth[0].resize( actCellCount, std::numeric_limits<double>::max() );
            buffers.computeDepth = true;
        }

        if ( dx[0].size() < actCellCount )
        {
            dx[0].resize( actCellCount, std::numeric_limits<double>::max() );
            buffers.computeDx = true;
        }

        if ( dy[0].size() < actCellCount )
        {
            dy[0].resize( actCellCount, std::numeric_limits<double>::max() );
            buffers.computeDy = true;
        }

        if ( dz[0].size() < actCellCount )
        {
            dz[0].resize( actCellCount, std::numeric_limits<double>::max() );
            buffers.computeDz = true;
        }

        if ( tops[0].size() < actCellCount )
        {
            tops[0].resize( actCellCount, std::numeric_limits<double>::max() );
            buffers.computeTops = true;
        }

        if ( bottom[0].size() < actCellCount )
        {
            bottom[0].resize( actCellCount, std::numeric_limits<double>::max() );
            buffers.computeBottom = true;
        }
    }

    buffers.depth  = &depth[0];
    buffers.dx     = &dx[0];
    buffers.dy     = &dy[0];
    buffers.dz     = &dz[0];
    buffers.tops   = &tops[0];
    buffers.bottom = &bottom[0];

    return buffers;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::computeDepthRelatedResults( RigCaseCellResultsData* matrixResults, RigCaseCellResultsData* fractureResults )
{
    RigMainGrid* mainGrid = nullptr;
    if ( matrixResults ) mainGrid = matrixResults->m_ownerMainGrid;
    if ( !mainGrid && fractureResults ) mainGrid = fractureResults->m_ownerMainGrid;
    if ( !mainGrid ) return;

    // Collect the enabled (non-empty) porosity models. Both share the same main grid, so the
    // geometry of each cell only needs to be computed once and is written to every model in which
    // the cell is active.
    std::vector<DepthResultBuffers> buffers;
    for ( RigCaseCellResultsData* results : { matrixResults, fractureResults } )
    {
        if ( !results ) continue;
        DepthResultBuffers b = results->prepareDepthRelatedResultArrays();
        if ( b.actCellCount == 0 ) continue;
        buffers.push_back( b );
    }

    if ( buffers.empty() ) return;

#pragma omp parallel for
    for ( long cellIdx = 0; cellIdx < static_cast<long>( mainGrid->totalCellCount() ); cellIdx++ )
    {
        const RigCell& cell = mainGrid->cell( cellIdx );
        if ( cell.isInvalid() ) continue;

        const bool isTemporaryGrid = cell.hostGrid()->isTempGrid();

        // Resolve this cell's result index in each enabled model, and gather which properties any
        // active model still needs (temporary grids are always recomputed). Skip the cell entirely
        // if it is inactive in every model. At most two porosity models (matrix and fracture) are
        // present.
        std::array<size_t, 2> resultIndices;
        bool                  anyActive  = false;
        bool                  needDepth  = isTemporaryGrid;
        bool                  needDx     = isTemporaryGrid;
        bool                  needDy     = isTemporaryGrid;
        bool                  needDz     = isTemporaryGrid;
        bool                  needTops   = isTemporaryGrid;
        bool                  needBottom = isTemporaryGrid;
        for ( size_t i = 0; i < buffers.size(); i++ )
        {
            size_t resultIndex = buffers[i].activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value();
            if ( resultIndex == cvf::UNDEFINED_SIZE_T || resultIndex >= buffers[i].actCellCount )
            {
                resultIndices[i] = cvf::UNDEFINED_SIZE_T;
                continue;
            }

            resultIndices[i] = resultIndex;
            anyActive        = true;
            needDepth        = needDepth || buffers[i].computeDepth;
            needDx           = needDx || buffers[i].computeDx;
            needDy           = needDy || buffers[i].computeDy;
            needDz           = needDz || buffers[i].computeDz;
            needTops         = needTops || buffers[i].computeTops;
            needBottom       = needBottom || buffers[i].computeBottom;
        }
        if ( !anyActive ) continue;

        // The geometry is shared between the porosity models, so each value is computed at most once
        // (only if some active model needs it) and then written to every active model that needs it.
        double depthValue = needDepth ? -cell.center().z() : 0.0;
        double dxValue =
            needDx ? ( cell.faceCenter( cvf::StructGridInterface::NEG_I ) - cell.faceCenter( cvf::StructGridInterface::POS_I ) ).length() : 0.0;
        double dyValue =
            needDy ? ( cell.faceCenter( cvf::StructGridInterface::NEG_J ) - cell.faceCenter( cvf::StructGridInterface::POS_J ) ).length() : 0.0;
        double dzValue =
            needDz ? ( cell.faceCenter( cvf::StructGridInterface::NEG_K ) - cell.faceCenter( cvf::StructGridInterface::POS_K ) ).length() : 0.0;
        double topsValue   = needTops ? -cell.faceCenter( cvf::StructGridInterface::NEG_K ).z() : 0.0;
        double bottomValue = needBottom ? -cell.faceCenter( cvf::StructGridInterface::POS_K ).z() : 0.0;

        // Write a value into one model's result row, honoring its per-property compute flag.
        auto assign = [&]( std::vector<double>* row, bool compute, size_t resultIndex, double value )
        {
            if ( resultIndex != cvf::UNDEFINED_SIZE_T && ( compute || isTemporaryGrid ) )
            {
                ( *row )[resultIndex] = value;
            }
        };

        for ( size_t i = 0; i < buffers.size(); i++ )
        {
            const DepthResultBuffers& b = buffers[i];
            assign( b.depth, b.computeDepth, resultIndices[i], depthValue );
            assign( b.dx, b.computeDx, resultIndices[i], dxValue );
            assign( b.dy, b.computeDy, resultIndices[i], dyValue );
            assign( b.dz, b.computeDz, resultIndices[i], dzValue );
            assign( b.tops, b.computeTops, resultIndices[i], topsValue );
            assign( b.bottom, b.computeBottom, resultIndices[i], bottomValue );
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// Always recomputes, as the grid geometry can have changed. The results computed from the cell volumes
/// are cleared, and are recomputed on next use.
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::computeCellVolumes()
{
    RigEclipseResultAddress addr( RiaDefines::ResultCatType::STATIC_NATIVE, RiaResultNames::riCellVolumeResultName() );
    createComputedEntry( addr, RigEclipseResultScope::STATIC );

    if ( auto calculator = RigEclipseResultCalculatorRegistry::instance().findCalculator( *this, addr ) )
    {
        computeWithCalculator( *calculator, addr );
    }
}

//--------------------------------------------------------------------------------------------------
/// Finds or creates the entry, and flags it as computed by ResInsight. Data for a static result is
/// allocated as one set of values, like addStaticScalarResult().
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::createComputedEntry( const RigEclipseResultAddress& resVarAddr, RigEclipseResultScope scope )
{
    const bool needsToBeStored = false;

    size_t scalarResultIndex = findOrCreateScalarResultIndex( resVarAddr, needsToBeStored );
    setMustBeCalculated( scalarResultIndex );

    if ( scope == RigEclipseResultScope::STATIC && m_cellScalarResults[scalarResultIndex].empty() )
    {
        m_cellScalarResults[scalarResultIndex].resize( 1 );
    }

    return scalarResultIndex;
}

//--------------------------------------------------------------------------------------------------
/// Data for some time steps can have been released to reduce memory usage, see
/// RimGridCalculation::getActiveCellValues(). Results computed by ResInsight can not be reloaded from
/// file, so they have to be recomputed when values are missing for any time step.
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::hasDataFor( size_t scalarResultIndex, RigEclipseResultScope scope ) const
{
    if ( scalarResultIndex >= resultCount() ) return false;

    if ( scope == RigEclipseResultScope::STATIC )
    {
        const auto& valuesAllTimeSteps = m_cellScalarResults[scalarResultIndex];
        return !valuesAllTimeSteps.empty() && !valuesAllTimeSteps[0].empty();
    }

    return isDataPresent( scalarResultIndex ) && !hasEmptyDataForAnyTimeStep( scalarResultIndex );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::computeWithCalculator( const RigEclipseResultCalculator& calculator,
                                                    const RigEclipseResultAddress&    resVarAddr,
                                                    std::optional<size_t>             timeStepIndex )
{
    // Loading a dependency can end up here again. Calculators depending on each other would recurse without limit.
    //
    // A calculator can also run code requesting the result being computed. The completion type calculator runs the
    // grid calculations generating permeabilities, and such a calculation can use the completion type as input. A
    // request for all time steps then ends up here, and is skipped. A request for the time step being computed
    // returns before this, as the calculator allocates the values before running the grid calculations.
    const bool isStarted = m_calculationsInProgress.insert( resVarAddr ).second;
    CAF_ASSERT( isStarted && "Cyclic dependency between result calculators" );
    if ( !isStarted ) return;

    const bool isSingleTimeStepScope = calculator.scope() == RigEclipseResultScope::SINGLE_TIME_STEP;

    // Load the inputs for one time step only when one time step is computed, to limit the memory usage when
    // processing one time step at a time
    const bool loadInputsForTimeStep = isSingleTimeStepScope && timeStepIndex.has_value();

    bool hasRequiredInputs = true;
    for ( const auto& dependency : calculator.dependencies( *this, resVarAddr ) )
    {
        const size_t dependencyIndex = loadInputsForTimeStep ? findOrLoadKnownScalarResultForTimeStep( dependency.address, *timeStepIndex )
                                                             : findOrLoadKnownScalarResult( dependency.address );
        if ( !dependency.isRequired ) continue;

        // A valid index does not mean that values exist, as loading can fail
        if ( dependencyIndex == cvf::UNDEFINED_SIZE_T || !isDataPresent( dependencyIndex ) )
        {
            hasRequiredInputs = false;
            break;
        }
    }

    if ( hasRequiredInputs )
    {
        if ( isSingleTimeStepScope )
        {
            computeTimeSteps( calculator, resVarAddr, timeStepIndex );
        }
        else
        {
            const QString                      progressTitle = calculator.progressTitle();
            std::unique_ptr<caf::ProgressInfo> progressInfo;
            if ( !progressTitle.isEmpty() ) progressInfo = std::make_unique<caf::ProgressInfo>( 1, progressTitle );

            // Calculators computing all time steps ignore the time step index
            calculator.calculate( *this, resVarAddr, 0 );
        }
    }

    m_calculationsInProgress.erase( resVarAddr );

    // Results computed from this result are unchanged if no values were produced. Time steps computed one at a
    // time are recomputed from unchanged inputs when their data has been released, which gives the same values.
    if ( hasRequiredInputs && !isSingleTimeStepScope && hasDataFor( findScalarResultIndexFromAddress( resVarAddr ), calculator.scope() ) )
    {
        invalidateDependentResults( resVarAddr );
    }
}

//--------------------------------------------------------------------------------------------------
/// Computes the time steps without values, for one time step or for all time steps
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::computeTimeSteps( const RigEclipseResultCalculator& calculator,
                                               const RigEclipseResultAddress&    resVarAddr,
                                               std::optional<size_t>             timeStepIndex )
{
    const size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T ) return;

    const size_t timeStepCount = maxTimeStepCount();
    m_cellScalarResults[scalarResultIndex].resize( timeStepCount );

    const size_t firstTimeStep = timeStepIndex.value_or( 0 );
    const size_t endTimeStep   = timeStepIndex.has_value() ? std::min( firstTimeStep + 1, timeStepCount ) : timeStepCount;

    const QString                      progressTitle = calculator.progressTitle();
    std::unique_ptr<caf::ProgressInfo> progressInfo;
    if ( !timeStepIndex.has_value() && timeStepCount > 0 && !progressTitle.isEmpty() )
    {
        progressInfo = std::make_unique<caf::ProgressInfo>( timeStepCount, progressTitle );
    }

    for ( size_t timeStep = firstTimeStep; timeStep < endTimeStep; timeStep++ )
    {
        // A calculator can change the number of time steps to the number of time steps of its inputs
        const auto& valuesAllTimeSteps = m_cellScalarResults[scalarResultIndex];
        if ( timeStep < valuesAllTimeSteps.size() && valuesAllTimeSteps[timeStep].empty() )
        {
            calculator.calculate( *this, resVarAddr, timeStep );
        }

        if ( progressInfo ) progressInfo->incrementProgress();
    }
}

//--------------------------------------------------------------------------------------------------
/// Clears the results computed from a result that has been recomputed, so they are recomputed on next use
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::invalidateDependentResults( const RigEclipseResultAddress& resVarAddr )
{
    const auto calculators = RigEclipseResultCalculatorRegistry::instance().calculators();

    // Each result is handled once, which also terminates the traversal for calculators depending on each other
    std::set<RigEclipseResultAddress>    handledAddresses = { resVarAddr };
    std::vector<RigEclipseResultAddress> changedAddresses = { resVarAddr };

    while ( !changedAddresses.empty() )
    {
        const RigEclipseResultAddress changedAddress = changedAddresses.back();
        changedAddresses.pop_back();

        for ( auto calculator : calculators )
        {
            for ( const auto& providedAddress : calculator->providedResults( *this ) )
            {
                if ( handledAddresses.contains( providedAddress ) ) continue;
                if ( findScalarResultIndexFromAddress( providedAddress ) == cvf::UNDEFINED_SIZE_T ) continue;

                for ( const auto& dependency : calculator->dependencies( *this, providedAddress ) )
                {
                    if ( dependency.address == changedAddress )
                    {
                        clearScalarResult( providedAddress );
                        handledAddresses.insert( providedAddress );
                        changedAddresses.push_back( providedAddress );
                        break;
                    }
                }
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setReaderInterface( RifReaderInterface* readerInterface )
{
    m_readerInterface = readerInterface;

    if ( m_ownerMainGrid )
    {
        m_readerInterface->updateFromGridCount( m_ownerMainGrid->gridCount() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RifReaderInterface* RigCaseCellResultsData::readerInterface() const
{
    return m_readerInterface.p();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setHdf5Filename( const QString& hdf5SourSimFilename )
{
    RifReaderEclipseOutput* rifReaderOutput = dynamic_cast<RifReaderEclipseOutput*>( m_readerInterface.p() );
    if ( rifReaderOutput )
    {
        rifReaderOutput->setHdf5FileName( hdf5SourSimFilename );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setActiveFormationNames( const RigFormationNames* activeFormationNames )
{
    // Store a copy, as the owning RimFormationNames can be reloaded or deleted while this data is in use
    m_activeFormationNamesData = activeFormationNames ? *activeFormationNames : RigFormationNames();

    // The Allan results are computed from the formation names. Clear them, they are recomputed when required. The
    // values for the non-neighbor connections are stored in RigNNCData.
    for ( const QString& allanResultName : { RiaResultNames::formationAllanResultName(), RiaResultNames::formationBinaryAllanResultName() } )
    {
        clearScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::ALLAN_DIAGRAMS, allanResultName ) );

        if ( m_ownerMainGrid && m_ownerMainGrid->nncData() )
            m_ownerMainGrid->nncData()->removeStaticConnectionScalarResult( allanResultName );
    }

    if ( !activeFormationNames )
    {
        clearScalarResult(
            RigEclipseResultAddress( RiaDefines::ResultCatType::FORMATION_NAMES, RiaResultNames::activeFormationNamesResultName() ) );
        return;
    }

    size_t totalGlobCellCount = m_ownerMainGrid->totalCellCount();
    addStaticScalarResult( RiaDefines::ResultCatType::FORMATION_NAMES, RiaResultNames::activeFormationNamesResultName(), false, totalGlobCellCount );

    std::vector<double>* fnData = modifiableCellScalarResult( RigEclipseResultAddress( RiaDefines::ResultCatType::FORMATION_NAMES,
                                                                                       RiaResultNames::activeFormationNamesResultName() ),
                                                              0 );

    if ( m_activeFormationNamesData.isEmpty() )
    {
        for ( size_t cIdx = 0; cIdx < totalGlobCellCount; ++cIdx )
        {
            fnData->at( cIdx ) = HUGE_VAL;
        }
    }
    else
    {
        size_t localCellCount = m_ownerMainGrid->cellCount();
        for ( size_t cIdx = 0; cIdx < localCellCount; ++cIdx )
        {
            size_t i( cvf::UNDEFINED_SIZE_T ), j( cvf::UNDEFINED_SIZE_T ), k( cvf::UNDEFINED_SIZE_T );

            if ( !m_ownerMainGrid->ijkFromCellIndex( cIdx, &i, &j, &k ) ) continue;

            int formNameIdx = activeFormationNames->formationIndexFromKLayerIdx( k );
            if ( formNameIdx != -1 )
            {
                fnData->at( cIdx ) = formNameIdx;
            }
            else
            {
                fnData->at( cIdx ) = HUGE_VAL;
            }
        }

        for ( size_t cIdx = localCellCount; cIdx < totalGlobCellCount; ++cIdx )
        {
            size_t mgrdCellIdx = m_ownerMainGrid->cell( cIdx ).mainGridCellIndex();

            size_t i( cvf::UNDEFINED_SIZE_T ), j( cvf::UNDEFINED_SIZE_T ), k( cvf::UNDEFINED_SIZE_T );

            if ( !m_ownerMainGrid->ijkFromCellIndex( mgrdCellIdx, &i, &j, &k ) ) continue;

            int formNameIdx = activeFormationNames->formationIndexFromKLayerIdx( k );
            if ( formNameIdx != -1 )
            {
                fnData->at( cIdx ) = formNameIdx;
            }
            else
            {
                fnData->at( cIdx ) = HUGE_VAL;
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigFormationNames* RigCaseCellResultsData::activeFormationNames() const
{
    return m_activeFormationNamesData.isEmpty() ? nullptr : &m_activeFormationNamesData;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigAllanDiagramData* RigCaseCellResultsData::allanDiagramData()
{
    return m_allanDiagramData.p();
}

//--------------------------------------------------------------------------------------------------
///  If we have any results on any time step, assume we have loaded results
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::isDataPresent( size_t scalarResultIndex ) const
{
    return allocatedValueCount( scalarResultIndex ) > 0;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::hasEmptyDataForAnyTimeStep( size_t scalarResultIndex ) const
{
    if ( scalarResultIndex >= resultCount() ) return false;

    const std::vector<std::vector<double>>& valuesAllTimeSteps = m_cellScalarResults[scalarResultIndex];

    return std::any_of( valuesAllTimeSteps.begin(), valuesAllTimeSteps.end(), []( const auto& values ) { return values.empty(); } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::allocatedValueCount( size_t scalarResultIndex ) const
{
    if ( scalarResultIndex >= resultCount() ) return 0;

    const std::vector<std::vector<double>>& valuesAllTimeSteps = m_cellScalarResults[scalarResultIndex];

    size_t valueCount = 0;
    for ( const auto& values : valuesAllTimeSteps )
    {
        valueCount += values.size();
    }

    return valueCount;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::assignValuesToTemporaryLgrs( const QString& resultName, std::vector<double>& valuesForAllReservoirCells )
{
    CAF_ASSERT( m_activeCellInfo );

    static std::vector<QString> excludedProperties = {
        "MOBPROV",  "PORV",     "FIPOIL",   "FIPGAS",   "FIPWAT",   "FLROILI+", "FLROILJ+", "FLROILK+", "FLRGASI+", "FLRGASJ+", "FLRGASK+",
        "FLRWATI+", "FLRWATJ+", "FLRWATK+", "FLOOILI+", "FLOWATI+", "FLOGASI+", "FLOOILJ+", "FLOWATJ+", "FLOGASJ+", "FLOOILK+", "FLOWATK+",
        "FLOGASK+", "SFIPGAS",  "SFIPOIL",  "SFIPWAT",  "AREAX",    "AREAY",    "AREAZ",    "DIFFX",    "DIFFY",    "DIFFZ",    "DZNET",
        "HEATTX",   "HEATTY",   "HEATTZ",   "LX",       "LY",       "LZ",       "MINPVV",   "TRANX",    "TRANY",    "TRANZ",
    };

    if ( std::find( excludedProperties.begin(), excludedProperties.end(), resultName ) != excludedProperties.end() )
    {
        return;
    }

    if ( m_resultAliasMap.contains( resultName ) )
    {
        return;
    }

    bool invalidCellsDetected = false;
    for ( size_t gridIdx = 0; gridIdx < m_ownerMainGrid->gridCount(); gridIdx++ )
    {
        const auto& grid = m_ownerMainGrid->gridByIndex( gridIdx );
        if ( grid->isTempGrid() )
        {
            for ( size_t localCellIdx = 0; localCellIdx < grid->cellCount(); localCellIdx++ )
            {
                const RigCell& cell = grid->cell( localCellIdx );

                size_t mainGridCellIndex  = cell.mainGridCellIndex();
                size_t reservoirCellIndex = grid->reservoirCellIndex( localCellIdx );

                size_t mainGridCellResultIndex = m_activeCellInfo->cellResultIndex( ReservoirCellIndex( mainGridCellIndex ) ).value();
                size_t cellResultIndex         = m_activeCellInfo->cellResultIndex( ReservoirCellIndex( reservoirCellIndex ) ).value();

                if ( mainGridCellResultIndex != cvf::UNDEFINED_SIZE_T && cellResultIndex != cvf::UNDEFINED_SIZE_T )
                {
                    double mainGridValue = valuesForAllReservoirCells[mainGridCellResultIndex];

                    valuesForAllReservoirCells[cellResultIndex] = mainGridValue;
                }
                else
                {
                    invalidCellsDetected = true;
                }
            }
        }
    }

    if ( invalidCellsDetected )
    {
        RiaLogging::warning( "Detected invalid/undefined cells when assigning result values to temporary LGRs" );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigStatisticsDataCache* RigCaseCellResultsData::statistics( const RigEclipseResultAddress& resVarAddr )
{
    size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddr );
    CAF_ASSERT( scalarResultIndex < m_statisticsDataCache.size() );
    return m_statisticsDataCache[scalarResultIndex].p();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigCaseCellResultsData::isRadialModel() const
{
    if ( !m_ownerMainGrid ) return false;

    return m_ownerMainGrid->isRadial();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigCaseCellResultsData::findScalarResultIndexFromAddress( const RigEclipseResultAddress& resVarAddrOrg ) const
{
    auto resVarAddr( resVarAddrOrg );
    if ( m_resultAliasMap.contains( resVarAddrOrg.resultName() ) )
    {
        resVarAddr.setResultName( m_resultAliasMap.at( resVarAddrOrg.resultName() ) );
    }

    if ( !resVarAddrOrg.isValid() )
    {
        return cvf::UNDEFINED_SIZE_T;
    }
    else if ( resVarAddr.resultCatType() == RiaDefines::ResultCatType::UNDEFINED )
    {
        RigEclipseResultAddress resVarAddressWithType = resVarAddr;

        resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::STATIC_NATIVE );

        size_t scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );

        if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::DYNAMIC_NATIVE );
            scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );
        }

        if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::SOURSIMRL );
            scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );
        }

        if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::GENERATED );
            scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );
        }

        if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::INPUT_PROPERTY );
            scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );
        }

        if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::FORMATION_NAMES );
            scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );
        }

        if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            resVarAddressWithType.setResultCatType( RiaDefines::ResultCatType::QUALITY_CONTROL );
            scalarResultIndex = findScalarResultIndexFromAddress( resVarAddressWithType );
        }

        return scalarResultIndex;
    }
    else
    {
        auto index = m_addressToResultIndexMap.find( resVarAddr );
        if ( index != m_addressToResultIndexMap.end() )
        {
            return index->second;
        }

        return cvf::UNDEFINED_SIZE_T;
    }
}

#include "RimEclipseResultCase.h"

//--------------------------------------------------------------------------------------------------
/// Copy result meta data from main case to all other cases in grid case group
/// This code was originally part of RimStatisticsCaseEvaluator, but moved here to be a general solution
/// for all cases
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::copyResultsMetaDataFromMainCase( RigEclipseCaseData*           mainCaseResultsData,
                                                              RiaDefines::PorosityModelType poroModel,
                                                              std::vector<RimEclipseCase*>  destinationCases )
{
    std::vector<RigEclipseResultAddress> resAddresses = mainCaseResultsData->results( poroModel )->existingResults();
    std::vector<RigEclipseTimeStepInfo>  timeStepInfos;
    if ( !resAddresses.empty() )
    {
        timeStepInfos = mainCaseResultsData->results( poroModel )->timeStepInfos( resAddresses[0] );
    }

    const std::vector<RigEclipseResultInfo> resultInfos = mainCaseResultsData->results( poroModel )->infoForEachResultIndex();

    for ( size_t i = 0; i < destinationCases.size(); i++ )
    {
        RimEclipseResultCase* rimReservoir = dynamic_cast<RimEclipseResultCase*>( destinationCases[i] );

        if ( !rimReservoir ) continue; // Input reservoir
        if ( mainCaseResultsData == rimReservoir->eclipseCaseData() ) continue; // Do not copy on top of itself

        RigCaseCellResultsData* cellResultsStorage = rimReservoir->results( poroModel );

        for ( size_t resIdx = 0; resIdx < resultInfos.size(); resIdx++ )
        {
            RigEclipseResultAddress resVarAddr = resultInfos[resIdx].eclipseResultAddress();

            bool needsToBeStored  = resultInfos[resIdx].needsToBeStored();
            bool mustBeCalculated = resultInfos[resIdx].mustBeCalculated();

            size_t scalarResultIndex = cellResultsStorage->findScalarResultIndexFromAddress( resVarAddr );

            if ( scalarResultIndex == cvf::UNDEFINED_SIZE_T )
            {
                cellResultsStorage->createResultEntry( resVarAddr, needsToBeStored );

                if ( mustBeCalculated )
                {
                    scalarResultIndex = cellResultsStorage->findScalarResultIndexFromAddress( resVarAddr );
                    cellResultsStorage->setMustBeCalculated( scalarResultIndex );
                }

                cellResultsStorage->setTimeStepInfos( resVarAddr, timeStepInfos );

                std::vector<std::vector<double>>* dataValues = cellResultsStorage->modifiableCellScalarResultTimesteps( resVarAddr );
                dataValues->resize( timeStepInfos.size() );
            }
        }

        cellResultsStorage->createPlaceholderResultEntries();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::setStatisticsDataCacheNumBins( const RigEclipseResultAddress& resultAddress, size_t numBins )
{
    statistics( resultAddress )->setNumBins( numBins );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::addResultAlias( QString originalResultName, QString aliasResultName )
{
    m_resultAliasMap[aliasResultName] = originalResultName;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCaseCellResultsData::clearAllResultAliases()
{
    m_resultAliasMap.clear();
}
