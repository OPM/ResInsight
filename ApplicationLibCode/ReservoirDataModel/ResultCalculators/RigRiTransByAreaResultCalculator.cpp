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

#include "RigRiTransByAreaResultCalculator.h"

#include "RiaDefines.h"
#include "RiaNncDefines.h"
#include "RiaResultNames.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigFault.h"
#include "RigGeometryTools.h"
#include "RigGridBase.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"
#include "RigNncConnection.h"
#include "RigTransmissibilityCalcTools.h"

#include <algorithm>

static RigEclipseResultCalculatorRegistrar<RigRiTransByAreaResultCalculator> s_riTransByAreaRegistrar( "RigRiTransByAreaResultCalculator" );

using RigTransmissibilityCalcTools::staticAddress;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigRiTransByAreaResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    if ( resVarAddr.resultCatType() != RiaDefines::ResultCatType::STATIC_NATIVE ) return false;

    const auto componentNames = RigTransmissibilityCalcTools::riAreaNormalizedTransmissibilityNames();

    return resVarAddr.resultName() == RiaResultNames::combinedRiAreaNormTranResultName() ||
           std::find( componentNames.begin(), componentNames.end(), resVarAddr.resultName() ) != componentNames.end();
}

//--------------------------------------------------------------------------------------------------
/// The combined result has no values for the cells, as the values are taken from the components. The
/// values for the non-neighbor connections are computed when the combined result is requested.
//--------------------------------------------------------------------------------------------------
void RigRiTransByAreaResultCalculator::calculate( RigCaseCellResultsData&        resultsData,
                                                  const RigEclipseResultAddress& resVarAddr,
                                                  size_t                         timeStepIndex )
{
    if ( resVarAddr.resultName() == RiaResultNames::combinedRiAreaNormTranResultName() )
    {
        calculateNncs( resultsData );
        return;
    }

    const size_t componentIndex =
        RigTransmissibilityCalcTools::componentIndex( RigTransmissibilityCalcTools::riAreaNormalizedTransmissibilityNames(),
                                                      resVarAddr.resultName() );
    if ( componentIndex < RigTransmissibilityCalcTools::COMPONENT_COUNT ) calculateComponent( resultsData, componentIndex );
}

//--------------------------------------------------------------------------------------------------
/// A component is available when the transmissibility for the same direction is available, and the
/// combined result when all the transmissibilities are available
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigRiTransByAreaResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    const auto transNames     = RigTransmissibilityCalcTools::transmissibilityNames();
    const auto componentNames = RigTransmissibilityCalcTools::riAreaNormalizedTransmissibilityNames();

    std::vector<RigEclipseResultAddress> addresses;
    for ( size_t componentIndex = 0; componentIndex < RigTransmissibilityCalcTools::COMPONENT_COUNT; componentIndex++ )
    {
        if ( resultsData.hasResultEntry( staticAddress( transNames[componentIndex] ) ) )
        {
            addresses.push_back( staticAddress( componentNames[componentIndex] ) );
        }
    }

    if ( RigTransmissibilityCalcTools::hasCompleteTransmissibilityResults( resultsData ) )
    {
        addresses.push_back( staticAddress( RiaResultNames::combinedRiAreaNormTranResultName() ) );
    }

    return addresses;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigRiTransByAreaResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    const auto componentNames = RigTransmissibilityCalcTools::riAreaNormalizedTransmissibilityNames();

    if ( resVarAddr.resultName() == RiaResultNames::combinedRiAreaNormTranResultName() )
    {
        std::vector<Dependency> dependencies;
        for ( const auto& componentName : componentNames )
        {
            dependencies.push_back( { staticAddress( componentName ), true } );
        }

        return dependencies;
    }

    const size_t componentIndex = RigTransmissibilityCalcTools::componentIndex( componentNames, resVarAddr.resultName() );
    if ( componentIndex >= RigTransmissibilityCalcTools::COMPONENT_COUNT ) return {};

    return { { staticAddress( RigTransmissibilityCalcTools::transmissibilityNames()[componentIndex] ), true } };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigRiTransByAreaResultCalculator::calculateComponent( RigCaseCellResultsData& resultsData, size_t componentIndex )
{
    using namespace RigTransmissibilityCalcTools;

    const cvf::StructGridInterface::FaceType faceId       = positiveFace( componentIndex );
    const RigEclipseResultAddress            transAddress = staticAddress( transmissibilityNames()[componentIndex] );
    RigMainGrid*                             mainGrid     = resultsData.m_ownerMainGrid;

    // Get the needed result indices we depend on

    size_t tranCompScResIdx = resultsData.findOrLoadKnownScalarResult( transAddress );
    if ( tranCompScResIdx == cvf::UNDEFINED_SIZE_T || resultsData.m_cellScalarResults[tranCompScResIdx].empty() ) return;

    // Get the result index of the output

    size_t riTranByAreaScResIdx =
        resultsData.findScalarResultIndexFromAddress( staticAddress( riAreaNormalizedTransmissibilityNames()[componentIndex] ) );
    if ( riTranByAreaScResIdx == cvf::UNDEFINED_SIZE_T ) return;

    if ( resultsData.m_cellScalarResults[riTranByAreaScResIdx].empty() ) resultsData.m_cellScalarResults[riTranByAreaScResIdx].resize( 1 );

    // Get all the actual result values

    const std::vector<double>& transResults         = resultsData.m_cellScalarResults[tranCompScResIdx][0];
    std::vector<double>&       riTransByAreaResults = resultsData.m_cellScalarResults[riTranByAreaScResIdx][0];

    // Set up output container to correct number of results

    riTransByAreaResults.resize( transResults.size() );

    // Prepare how to index the result values

    ResultIndexFunction resValIdxFunc = resultIndexFunction( resultsData.isUsingGlobalActiveIndex( transAddress ) );

    const RigActiveCellInfo* activeCellInfo = resultsData.activeCellInfo();
    const auto               nodes          = mainGrid->nodes();

    for ( size_t nativeResvCellIndex = 0; nativeResvCellIndex < mainGrid->totalCellCount(); nativeResvCellIndex++ )
    {
        // Do nothing if we are only dealing with active cells, and this cell is not active:
        size_t nativeCellResValIdx = ( *resValIdxFunc )( activeCellInfo, nativeResvCellIndex );

        if ( nativeCellResValIdx == cvf::UNDEFINED_SIZE_T ) continue;

        const RigCell& nativeCell = mainGrid->cell( nativeResvCellIndex );
        RigGridBase*   grid       = nativeCell.hostGrid();

        size_t gridLocalNativeCellIndex = nativeCell.gridLocalCellIndex();

        size_t i, j, k, gridLocalNeighborCellIdx;

        if ( !grid->ijkFromCellIndex( gridLocalNativeCellIndex, &i, &j, &k ) ) continue;

        if ( grid->cellIJKNeighbor( i, j, k, faceId, &gridLocalNeighborCellIdx ) )
        {
            size_t         neighborResvCellIdx = grid->reservoirCellIndex( gridLocalNeighborCellIdx );
            const RigCell& neighborCell        = mainGrid->cell( neighborResvCellIdx );

            // Connection geometry

            const RigFault* fault     = grid->mainGrid()->findFaultFromCellIndexAndCellFace( nativeResvCellIndex, faceId );
            bool            isOnFault = fault;

            cvf::Vec3d faceAreaVec;

            if ( isOnFault )
            {
                calculateConnectionGeometry( nativeCell, neighborCell, nodes, faceId, &faceAreaVec );
            }
            else
            {
                faceAreaVec = nativeCell.faceNormalWithAreaLength( faceId );
            }

            double areaOfOverlap  = faceAreaVec.length();
            double transCompValue = transResults[nativeCellResValIdx];

            riTransByAreaResults[nativeCellResValIdx] = transCompValue / areaOfOverlap;
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// TODO: The values for the non-neighbor connections are stored in RigNNCData, see the TODO in
/// RigEclipseResultCalculator.h
//--------------------------------------------------------------------------------------------------
void RigRiTransByAreaResultCalculator::calculateNncs( RigCaseCellResultsData& resultsData )
{
    RigNNCData* nncData = resultsData.m_ownerMainGrid->nncData();

    const RigEclipseResultAddress riCombTransByAreaEclResAddr = staticAddress( RiaResultNames::combinedRiAreaNormTranResultName() );
    const RigEclipseResultAddress combTransEclResAddr         = staticAddress( RiaResultNames::combinedTransmissibilityResultName() );

    if ( nncData->staticConnectionScalarResult( riCombTransByAreaEclResAddr ) ) return;

    const std::vector<double>* transResults = nncData->staticConnectionScalarResult( combTransEclResAddr );

    if ( !transResults ) return;

    std::vector<double>& riAreaNormTransResults = nncData->makeStaticConnectionScalarResult( RiaDefines::propertyNameRiCombTransByArea() );

    nncData->setEclResultAddress( RiaDefines::propertyNameRiCombTransByArea(), riCombTransByAreaEclResAddr );

    if ( transResults->size() != riAreaNormTransResults.size() ) return;

    const std::vector<RigConnection>& connections = nncData->allConnections();

    for ( size_t nncConIdx = 0; nncConIdx < riAreaNormTransResults.size(); ++nncConIdx )
    {
        const std::vector<cvf::Vec3f>& realPolygon   = connections[nncConIdx].polygon();
        cvf::Vec3f                     faceAreaVec   = RigGeometryTools::polygonAreaNormal3D( realPolygon );
        double                         areaOfOverlap = faceAreaVec.length();

        riAreaNormTransResults[nncConIdx] = ( *transResults )[nncConIdx] / areaOfOverlap;
    }
}
