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

#include "RigRiTransResultCalculator.h"

#include "RiaDefines.h"
#include "RiaEclipseUnitTools.h"
#include "RiaNncDefines.h"
#include "RiaResultNames.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigFault.h"
#include "RigGeometryTools.h"
#include "RigGridBase.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"
#include "RigNncConnection.h"
#include "RigTransmissibilityCalcTools.h"

#include <algorithm>
#include <array>

static RigEclipseResultCalculatorRegistrar<RigRiTransResultCalculator> s_riTransRegistrar( "RigRiTransResultCalculator" );

using RigTransmissibilityCalcTools::staticAddress;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigRiTransResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    if ( resVarAddr.resultCatType() != RiaDefines::ResultCatType::STATIC_NATIVE ) return false;

    const auto componentNames = RigTransmissibilityCalcTools::riTransmissibilityNames();

    return resVarAddr.resultName() == RiaResultNames::combinedRiTranResultName() ||
           std::find( componentNames.begin(), componentNames.end(), resVarAddr.resultName() ) != componentNames.end();
}

//--------------------------------------------------------------------------------------------------
/// The combined result has no values for the cells, as the values are taken from the components. The
/// values for the non-neighbor connections are computed when the combined result is requested.
//--------------------------------------------------------------------------------------------------
void RigRiTransResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr, size_t timeStepIndex )
{
    if ( resVarAddr.resultName() == RiaResultNames::combinedRiTranResultName() )
    {
        calculateNncs( resultsData );
        return;
    }

    const size_t componentIndex =
        RigTransmissibilityCalcTools::componentIndex( RigTransmissibilityCalcTools::riTransmissibilityNames(), resVarAddr.resultName() );
    if ( componentIndex < RigTransmissibilityCalcTools::COMPONENT_COUNT ) calculateComponent( resultsData, componentIndex );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigRiTransResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    for ( const auto& permeabilityName : RigTransmissibilityCalcTools::permeabilityNames() )
    {
        if ( !resultsData.hasResultEntry( staticAddress( permeabilityName ) ) ) return {};
    }

    std::vector<RigEclipseResultAddress> addresses;
    for ( const auto& componentName : RigTransmissibilityCalcTools::riTransmissibilityNames() )
    {
        addresses.push_back( staticAddress( componentName ) );
    }
    addresses.push_back( staticAddress( RiaResultNames::combinedRiTranResultName() ) );

    return addresses;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultCalculator::Dependency>
    RigRiTransResultCalculator::dependencies( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    const auto permeabilityNames = RigTransmissibilityCalcTools::permeabilityNames();
    const auto componentNames    = RigTransmissibilityCalcTools::riTransmissibilityNames();

    std::vector<Dependency> dependencies;

    if ( resVarAddr.resultName() == RiaResultNames::combinedRiTranResultName() )
    {
        for ( const auto& componentName : componentNames )
        {
            dependencies.push_back( { staticAddress( componentName ), true } );
        }
        for ( const auto& permeabilityName : permeabilityNames )
        {
            dependencies.push_back( { staticAddress( permeabilityName ), true } );
        }
    }
    else
    {
        const size_t componentIndex = RigTransmissibilityCalcTools::componentIndex( componentNames, resVarAddr.resultName() );
        if ( componentIndex >= RigTransmissibilityCalcTools::COMPONENT_COUNT ) return {};

        dependencies.push_back( { staticAddress( permeabilityNames[componentIndex] ), true } );
    }

    dependencies.push_back( { staticAddress( "NTG" ), false } );

    return dependencies;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigRiTransResultCalculator::calculateComponent( RigCaseCellResultsData& resultsData, size_t componentIndex )
{
    using namespace RigTransmissibilityCalcTools;

    const cvf::StructGridInterface::FaceType faceId         = positiveFace( componentIndex );
    const RigEclipseResultAddress            permAddress    = staticAddress( permeabilityNames()[componentIndex] );
    const RigEclipseResultAddress            ntgAddress     = staticAddress( "NTG" );
    const RigEclipseResultAddress            riTransAddress = staticAddress( riTransmissibilityNames()[componentIndex] );
    RigMainGrid*                             mainGrid       = resultsData.m_ownerMainGrid;
    const double                             cdarchy        = darcysConstant( resultsData );

    // Get the needed result indices we depend on

    size_t permResultIdx = resultsData.findOrLoadKnownScalarResult( permAddress );
    size_t ntgResultIdx  = resultsData.findOrLoadKnownScalarResult( ntgAddress );
    if ( permResultIdx == cvf::UNDEFINED_SIZE_T || resultsData.m_cellScalarResults[permResultIdx].empty() ) return;

    bool hasNTGResults = ntgResultIdx != cvf::UNDEFINED_SIZE_T && !resultsData.m_cellScalarResults[ntgResultIdx].empty();

    // Get the result index of the output

    size_t riTransResultIdx = resultsData.findScalarResultIndexFromAddress( riTransAddress );
    if ( riTransResultIdx == cvf::UNDEFINED_SIZE_T ) return;

    if ( resultsData.m_cellScalarResults[riTransResultIdx].empty() ) resultsData.m_cellScalarResults[riTransResultIdx].resize( 1 );

    // Get the result count, to handle that one of them might be globally defined

    size_t permxResultValueCount = resultsData.m_cellScalarResults[permResultIdx][0].size();
    size_t resultValueCount      = permxResultValueCount;
    if ( hasNTGResults )
    {
        size_t ntgResultValueCount = resultsData.m_cellScalarResults[ntgResultIdx][0].size();
        resultValueCount           = std::min( permxResultValueCount, ntgResultValueCount );
    }

    // Get all the actual result values

    const std::vector<double>& permResults    = resultsData.m_cellScalarResults[permResultIdx][0];
    std::vector<double>&       riTransResults = resultsData.m_cellScalarResults[riTransResultIdx][0];
    std::vector<double>*       ntgResults     = nullptr;
    if ( hasNTGResults )
    {
        ntgResults = &( resultsData.m_cellScalarResults[ntgResultIdx][0] );
    }

    // Set up output container to correct number of results

    riTransResults.resize( resultValueCount );

    // Prepare how to index the result values

    ResultIndexFunction riTranIdxFunc = resultIndexFunction( resultsData.isUsingGlobalActiveIndex( riTransAddress ) );
    ResultIndexFunction permIdxFunc   = resultIndexFunction( resultsData.isUsingGlobalActiveIndex( permAddress ) );
    ResultIndexFunction ntgIdxFunc    = nullptr;
    if ( hasNTGResults )
    {
        ntgIdxFunc = resultIndexFunction( resultsData.isUsingGlobalActiveIndex( ntgAddress ) );
    }

    const RigActiveCellInfo* activeCellInfo        = resultsData.activeCellInfo();
    const auto               nodes                 = mainGrid->nodes();
    bool                     isFaceNormalsOutwards = mainGrid->isFaceNormalsOutwards();

    for ( size_t nativeResvCellIndex = 0; nativeResvCellIndex < mainGrid->totalCellCount(); nativeResvCellIndex++ )
    {
        // Do nothing if we are only dealing with active cells, and this cell is not active:
        size_t tranResIdx = ( *riTranIdxFunc )( activeCellInfo, nativeResvCellIndex );

        if ( tranResIdx == cvf::UNDEFINED_SIZE_T ) continue;

        const RigCell& nativeCell = mainGrid->cell( nativeResvCellIndex );
        RigGridBase*   grid       = nativeCell.hostGrid();

        size_t gridLocalNativeCellIndex = nativeCell.gridLocalCellIndex();

        size_t i, j, k, gridLocalNeighborCellIdx;

        if ( !grid->ijkFromCellIndex( gridLocalNativeCellIndex, &i, &j, &k ) ) continue;

        if ( grid->cellIJKNeighbor( i, j, k, faceId, &gridLocalNeighborCellIdx ) )
        {
            size_t         neighborResvCellIdx = grid->reservoirCellIndex( gridLocalNeighborCellIdx );
            const RigCell& neighborCell        = mainGrid->cell( neighborResvCellIdx );

            // Do nothing if this cell has no permeability result. The transmissibility and the permeability results can use
            // different indexing, so a defined transmissibility index does not imply a defined permeability index.
            size_t nativeCellPermResIdx = ( *permIdxFunc )( activeCellInfo, nativeResvCellIndex );
            if ( nativeCellPermResIdx == cvf::UNDEFINED_SIZE_T ) continue;

            // Do nothing if neighbor cell has no results
            size_t neighborCellPermResIdx = ( *permIdxFunc )( activeCellInfo, neighborResvCellIdx );
            if ( neighborCellPermResIdx == cvf::UNDEFINED_SIZE_T ) continue;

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

            if ( !isFaceNormalsOutwards ) faceAreaVec = -faceAreaVec;

            double halfCellTrans         = 0;
            double neighborHalfCellTrans = 0;

            // Native cell half cell transm
            {
                cvf::Vec3d centerToFace = nativeCell.faceCenter( faceId ) - nativeCell.center();

                double perm = permResults[nativeCellPermResIdx];

                double ntg = 1.0;
                if ( hasNTGResults && faceId != cvf::StructGridInterface::POS_K )
                {
                    size_t ntgResIdx = ( *ntgIdxFunc )( activeCellInfo, nativeResvCellIndex );
                    ntg              = ( *ntgResults )[ntgResIdx];
                }

                halfCellTrans = halfCellTransmissibility( perm, ntg, centerToFace, faceAreaVec );
            }

            // Neighbor cell half cell transm
            {
                cvf::Vec3d centerToFace = neighborCell.faceCenter( cvf::StructGridInterface::oppositeFace( faceId ) ) - neighborCell.center();

                double perm = permResults[neighborCellPermResIdx];

                double ntg = 1.0;
                if ( hasNTGResults && faceId != cvf::StructGridInterface::POS_K )
                {
                    size_t ntgResIdx = ( *ntgIdxFunc )( activeCellInfo, neighborResvCellIdx );
                    ntg              = ( *ntgResults )[ntgResIdx];
                }

                neighborHalfCellTrans = halfCellTransmissibility( perm, ntg, centerToFace, -faceAreaVec );
            }

            riTransResults[tranResIdx] = newtran( cdarchy, 1.0, halfCellTrans, neighborHalfCellTrans );
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// TODO: The values for the non-neighbor connections are stored in RigNNCData, see the TODO in
/// RigEclipseResultCalculator.h
//--------------------------------------------------------------------------------------------------
void RigRiTransResultCalculator::calculateNncs( RigCaseCellResultsData& resultsData )
{
    using namespace RigTransmissibilityCalcTools;

    RigMainGrid* mainGrid = resultsData.m_ownerMainGrid;
    RigNNCData*  nncData  = mainGrid->nncData();

    const RigEclipseResultAddress riCombTransEclResAddr = staticAddress( RiaResultNames::combinedRiTranResultName() );
    if ( nncData->staticConnectionScalarResult( riCombTransEclResAddr ) ) return;

    const double cdarchy = darcysConstant( resultsData );

    // Get the needed result indices we depend on

    const auto                                       permNames  = permeabilityNames();
    const RigEclipseResultAddress                    ntgAddress = staticAddress( "NTG" );
    std::array<size_t, COMPONENT_COUNT>              permResultIndices;
    std::array<ResultIndexFunction, COMPONENT_COUNT> permIdxFuncs;

    for ( size_t componentIdx = 0; componentIdx < COMPONENT_COUNT; componentIdx++ )
    {
        const RigEclipseResultAddress permAddress = staticAddress( permNames[componentIdx] );

        permResultIndices[componentIdx] = resultsData.findOrLoadKnownScalarResult( permAddress );
        if ( permResultIndices[componentIdx] == cvf::UNDEFINED_SIZE_T ||
             resultsData.m_cellScalarResults[permResultIndices[componentIdx]].empty() )
        {
            return;
        }

        permIdxFuncs[componentIdx] = resultIndexFunction( resultsData.isUsingGlobalActiveIndex( permAddress ) );
    }

    size_t ntgResultIdx = resultsData.findOrLoadKnownScalarResult( ntgAddress );

    bool hasNTGResults = ntgResultIdx != cvf::UNDEFINED_SIZE_T && !resultsData.m_cellScalarResults[ntgResultIdx].empty();

    // Get all the actual result values

    std::vector<double>& riCombTransResults = nncData->makeStaticConnectionScalarResult( RiaDefines::propertyNameRiCombTrans() );
    nncData->setEclResultAddress( RiaDefines::propertyNameRiCombTrans(), riCombTransEclResAddr );

    std::vector<double>* ntgResults = nullptr;
    ResultIndexFunction  ntgIdxFunc = nullptr;
    if ( hasNTGResults )
    {
        ntgResults = &( resultsData.m_cellScalarResults[ntgResultIdx][0] );
        ntgIdxFunc = resultIndexFunction( resultsData.isUsingGlobalActiveIndex( ntgAddress ) );
    }

    const RigActiveCellInfo* activeCellInfo        = resultsData.activeCellInfo();
    bool                     isFaceNormalsOutwards = mainGrid->isFaceNormalsOutwards();

    // NNC calculation
    const std::vector<RigConnection>& nncConnections = nncData->allConnections();
    for ( size_t connIdx = 0; connIdx < nncConnections.size(); connIdx++ )
    {
        size_t                             nativeResvCellIndex = nncConnections[connIdx].c1GlobIdx();
        size_t                             neighborResvCellIdx = nncConnections[connIdx].c2GlobIdx();
        cvf::StructGridInterface::FaceType faceId = static_cast<cvf::StructGridInterface::FaceType>( nncConnections[connIdx].face() );

        size_t componentIdx = COMPONENT_COUNT;

        switch ( faceId )
        {
            case cvf::StructGridInterface::POS_I:
            case cvf::StructGridInterface::NEG_I:
                componentIdx = 0;
                break;
            case cvf::StructGridInterface::POS_J:
            case cvf::StructGridInterface::NEG_J:
                componentIdx = 1;
                break;
            case cvf::StructGridInterface::POS_K:
            case cvf::StructGridInterface::NEG_K:
                componentIdx = 2;
                break;
            default:
                break;
        }

        if ( componentIdx >= COMPONENT_COUNT ) continue;

        ResultIndexFunction        permIdxFunc = permIdxFuncs[componentIdx];
        const std::vector<double>& permResults = resultsData.m_cellScalarResults[permResultIndices[componentIdx]][0];

        // Do nothing if we are only dealing with active cells, and this cell is not active:
        size_t nativeCellPermResIdx = ( *permIdxFunc )( activeCellInfo, nativeResvCellIndex );
        if ( nativeCellPermResIdx == cvf::UNDEFINED_SIZE_T ) continue;

        // Do nothing if neighbor cell has no results
        size_t neighborCellPermResIdx = ( *permIdxFunc )( activeCellInfo, neighborResvCellIdx );
        if ( neighborCellPermResIdx == cvf::UNDEFINED_SIZE_T ) continue;

        const RigCell& nativeCell   = mainGrid->cell( nativeResvCellIndex );
        const RigCell& neighborCell = mainGrid->cell( neighborResvCellIdx );

        // Connection geometry, the polygon area vector

        const std::vector<cvf::Vec3f>& realPolygon = nncConnections[connIdx].polygon();
        cvf::Vec3f                     faceAreaVec = RigGeometryTools::polygonAreaNormal3D( realPolygon );

        if ( !isFaceNormalsOutwards ) faceAreaVec = -faceAreaVec;

        double halfCellTrans         = 0;
        double neighborHalfCellTrans = 0;

        // Native cell half cell transm
        {
            cvf::Vec3d centerToFace = nativeCell.faceCenter( faceId ) - nativeCell.center();

            double perm = permResults[nativeCellPermResIdx];

            double ntg = 1.0;
            if ( hasNTGResults && faceId != cvf::StructGridInterface::POS_K )
            {
                size_t ntgResIdx = ( *ntgIdxFunc )( activeCellInfo, nativeResvCellIndex );
                ntg              = ( *ntgResults )[ntgResIdx];
            }

            halfCellTrans = halfCellTransmissibility( perm, ntg, centerToFace, cvf::Vec3d( faceAreaVec ) );
        }

        // Neighbor cell half cell transm
        {
            cvf::Vec3d centerToFace = neighborCell.faceCenter( cvf::StructGridInterface::oppositeFace( faceId ) ) - neighborCell.center();

            double perm = permResults[neighborCellPermResIdx];

            double ntg = 1.0;
            if ( hasNTGResults && faceId != cvf::StructGridInterface::POS_K )
            {
                size_t ntgResIdx = ( *ntgIdxFunc )( activeCellInfo, neighborResvCellIdx );
                ntg              = ( *ntgResults )[ntgResIdx];
            }

            neighborHalfCellTrans = halfCellTransmissibility( perm, ntg, centerToFace, -cvf::Vec3d( faceAreaVec ) );
        }

        riCombTransResults[connIdx] = newtran( cdarchy, 1.0, halfCellTrans, neighborHalfCellTrans );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RigRiTransResultCalculator::darcysConstant( const RigCaseCellResultsData& resultsData )
{
    return RiaEclipseUnitTools::darcysConstant( resultsData.m_ownerCaseData->unitsType() );
}
