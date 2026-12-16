/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RigGridQualityResultCalculator.h"

#include "RiaResultNames.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigCellFaceGeometryTools.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigEclipseResultCalculatorRegistry.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"

#include <utility>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigGridQualityResultCalculator::~RigGridQualityResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
static RigEclipseResultCalculatorRegistrar<RigGridQualityResultCalculator> s_gridQualityRegistrar( "RigGridQualityResultCalculator" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigGridQualityResultCalculator::isMatching( const RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& resVarAddr ) const
{
    return RiaResultNames::qcResultNames().contains( resVarAddr.resultName() ) &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::QUALITY_CONTROL;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigGridQualityResultCalculator::calculate( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress&, size_t timeStepIndex ) const
{
    auto mainGrid = resultsData.mainGrid();
    if ( !mainGrid ) return;

    ensureOutputEntries( resultsData, createQcResultAddresses() );

    std::vector<double>& outputMinAngle      = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMinangleTopbase() ) );
    std::vector<double>& outputMaxAngle      = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMaxangleTopbase() ) );
    std::vector<double>& outputMinAngleSides = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMinangleSides() ) );
    std::vector<double>& outputMaxAngleSides = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMaxangleSides() ) );
    std::vector<double>& outputMinAngleProj  = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMinangleTopbaseProj() ) );
    std::vector<double>& outputMaxAngleProj  = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMaxangleTopbaseProj() ) );
    std::vector<double>& outputCollapsed     = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcCollapsed() ) );
    std::vector<double>& outputFaulted       = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcFaulted() ) );
    std::vector<double>& outputNegThickness  = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcNegativeThickness() ) );
    std::vector<double>& outputConcaveProj   = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcConcaveProj() ) );
    std::vector<double>& outputIsolated      = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcIsolated() ) );
    std::vector<double>& outputGapBelow      = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcGapBelow() ) );
    std::vector<double>& outputMaxPillarDeviation = outputValues( resultsData, createDoubleAddress( RiaResultNames::qcMaxPillarDeviation() ) );
    std::vector<double>& outputInactiveNnc = outputValues( resultsData, createIntegerAddress( RiaResultNames::qcInactiveNnc() ) );

    auto activeCellInfo = resultsData.activeCellInfo();
    if ( !activeCellInfo ) return;

    size_t cellResultCount = activeCellInfo->reservoirActiveCellCount();

    outputMinAngle.resize( cellResultCount, 0 );
    outputMaxAngle.resize( cellResultCount, 0 );
    outputMinAngleSides.resize( cellResultCount, 0 );
    outputMaxAngleSides.resize( cellResultCount, 0 );
    outputMinAngleProj.resize( cellResultCount, 0 );
    outputMaxAngleProj.resize( cellResultCount, 0 );
    outputCollapsed.resize( cellResultCount, 0 );
    outputFaulted.resize( cellResultCount, 0 );
    outputNegThickness.resize( cellResultCount, 0 );
    outputConcaveProj.resize( cellResultCount, 0 );
    outputIsolated.resize( cellResultCount, 0 );
    outputGapBelow.resize( cellResultCount, 0 );
    outputMaxPillarDeviation.resize( cellResultCount, 0 );
    outputInactiveNnc.resize( cellResultCount, 0 );

    // loop over all cells in main grid
#pragma omp parallel for
    for ( int nativeResvCellIndex = 0; nativeResvCellIndex < static_cast<int>( mainGrid->totalCellCount() ); nativeResvCellIndex++ )
    {
        size_t resultIndex = activeCellInfo->cellResultIndex( ReservoirCellIndex( nativeResvCellIndex ) ).value();
        if ( resultIndex != cvf::UNDEFINED_SIZE_T )
        {
            const RigCell& cell = mainGrid->cell( nativeResvCellIndex );

            auto [minAngle, maxAngle]   = cell.minMaxAnglesTopBottom();
            outputMinAngle[resultIndex] = minAngle;
            outputMaxAngle[resultIndex] = maxAngle;

            auto [minAngleSides, maxAngleSides] = cell.minMaxAnglesSides();
            outputMinAngleSides[resultIndex]    = minAngleSides;
            outputMaxAngleSides[resultIndex]    = maxAngleSides;

            auto [minAngleProj, maxAngleProj] = cell.minMaxAnglesTopBottom( true /*ignore Z*/ );
            outputMinAngleProj[resultIndex]   = minAngleProj;
            outputMaxAngleProj[resultIndex]   = maxAngleProj;

            outputCollapsed[resultIndex] = cell.isCollapsedVertically() ? 1 : 0;

            outputFaulted[resultIndex] = faulted( cell );

            outputNegThickness[resultIndex] = negativeThickness( cell );

            outputConcaveProj[resultIndex] = cell.isConcave() ? 1 : 0;

            outputIsolated[resultIndex]           = isIsolated( cell, activeCellInfo );
            outputGapBelow[resultIndex]           = hasGapBelow( cell );
            outputMaxPillarDeviation[resultIndex] = cell.maxPillarDeviation();
        }
    }

    // loop over all nnc connections to find inactive cells with nnc
    for ( auto& conn : mainGrid->nncData()->allConnections() )
    {
        size_t c1ResultIndex = activeCellInfo->cellResultIndex( ReservoirCellIndex( conn.c1GlobIdx() ) ).value();
        size_t c2ResultIndex = activeCellInfo->cellResultIndex( ReservoirCellIndex( conn.c2GlobIdx() ) ).value();
        if ( c1ResultIndex != cvf::UNDEFINED_SIZE_T && c2ResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            outputInactiveNnc[c1ResultIndex] = 1;
        }
        else if ( c2ResultIndex != cvf::UNDEFINED_SIZE_T && c1ResultIndex == cvf::UNDEFINED_SIZE_T )
        {
            outputInactiveNnc[c2ResultIndex] = 1;
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigGridQualityResultCalculator::providedResults( const RigCaseCellResultsData& resultsData ) const
{
    return createQcResultAddresses();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigGridQualityResultCalculator::calculateResults( RigCaseCellResultsData* data )
{
    if ( !data ) return;

    RigGridQualityResultCalculator calc;
    // all qc results are calculated together, so asking to calculate one of them is sufficient
    auto address = createDoubleAddress( RiaResultNames::qcMinangleTopbase() );
    calc.calculate( *data, address, 0 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultAddress RigGridQualityResultCalculator::createDoubleAddress( QString resultName )
{
    return RigEclipseResultAddress( RiaDefines::ResultCatType::QUALITY_CONTROL, RiaDefines::ResultDataType::DOUBLE, resultName );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultAddress RigGridQualityResultCalculator::createIntegerAddress( QString resultName, RiaDefines::ResultCatType resultType )
{
    return RigEclipseResultAddress( resultType, RiaDefines::ResultDataType::INTEGER, resultName );
}

//--------------------------------------------------------------------------------------------------
/// for every corner point in this cell, check the corresponding neighbour cell corner point and see if the difference in z
/// coordinate is above the threshold. If so, this cell corner is considered to be faulted.
/// Result returns the number of faulted corners in the cell (max 24: 4 per face, 6 faces).
//--------------------------------------------------------------------------------------------------
int RigGridQualityResultCalculator::faulted( const RigCell& cell )
{
    static const double faultedThreshold = 1e-5; // threshold for z coord difference considering a fault (same as xtgeo)

    int result = 0;

    // only check side faces
    static std::vector<cvf::StructGridInterface::FaceType> faces = { cvf::StructGridInterface::POS_I,
                                                                     cvf::StructGridInterface::NEG_I,
                                                                     cvf::StructGridInterface::POS_J,
                                                                     cvf::StructGridInterface::NEG_J };

    for ( auto face : faces )
    {
        RigCell neighborCell = cell.neighborCell( face );
        if ( neighborCell.isInvalid() ) continue;

        auto cellCorners     = cell.faceCorners( face );
        auto neighborCorners = neighborCell.faceCorners( cvf::StructGridInterface::oppositeFace( face ) );

        const auto& cornerMap = cvf::StructGridInterface::oppositeFaceVertexIndexMap();
        for ( size_t i = 0; i < cellCorners.size(); i++ )
        {
            // map from cell face corner index to neighbor cell face corner index
            double zDiff = std::abs( cellCorners[i].z() - neighborCorners[cornerMap[i]].z() );
            if ( zDiff > faultedThreshold )
            {
                result += 1;
            }
        }
    }

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
int RigGridQualityResultCalculator::negativeThickness( const RigCell& cell )
{
    int isNegative = 0;

    auto cornersTop    = cell.faceCorners( cvf::StructGridInterface::POS_K );
    auto cornersBottom = cell.faceCorners( cvf::StructGridInterface::NEG_K );

    const auto& cornerMap = cvf::StructGridInterface::oppositeFaceVertexIndexMap();
    for ( size_t i = 0; i < 4; i++ )
    {
        // map from top face corner index to bottom face corner index
        if ( cornersTop[i].z() > cornersBottom[cornerMap[i]].z() )
        {
            isNegative = 1;
            break;
        }
    }

    return isNegative;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RigEclipseResultAddress> RigGridQualityResultCalculator::createQcResultAddresses()
{
    std::vector<RigEclipseResultAddress> resultAddresses;

    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMinangleTopbase() ) );
    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMaxangleTopbase() ) );
    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMinangleSides() ) );
    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMaxangleSides() ) );
    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMinangleTopbaseProj() ) );
    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMaxangleTopbaseProj() ) );
    resultAddresses.push_back( createDoubleAddress( RiaResultNames::qcMaxPillarDeviation() ) );

    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcCollapsed() ) );
    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcFaulted() ) );
    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcNegativeThickness() ) );
    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcConcaveProj() ) );
    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcIsolated() ) );
    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcGapBelow() ) );
    resultAddresses.push_back( createIntegerAddress( RiaResultNames::qcInactiveNnc() ) );

    return resultAddresses;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
int RigGridQualityResultCalculator::isIsolated( const RigCell& cell, const RigActiveCellInfo* activeCellInfo )
{
    if ( !activeCellInfo ) return 0;

    for ( auto face : cvf::StructGridInterface::validFaceTypes() )
    {
        auto neighborCell = cell.neighborCell( face );
        if ( neighborCell.isInvalid() ) continue;
        if ( activeCellInfo->isActive( ReservoirCellIndex( neighborCell.mainGridCellIndex() ) ) )
        {
            return 0; // found a neighbor that is active, so this cell is not isolated
        }
    }

    return 1; // no active neighbors found, so this cell is isolated
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
int RigGridQualityResultCalculator::hasGapBelow( const RigCell& cell )
{
    auto neighborCell = cell.neighborCell( cvf::StructGridInterface::POS_K );
    if ( neighborCell.isInvalid() ) return 0;
    auto        cornersTop    = cell.faceCorners( cvf::StructGridInterface::POS_K );
    auto        cornersBottom = neighborCell.faceCorners( cvf::StructGridInterface::NEG_K );
    const auto& cornerMap     = cvf::StructGridInterface::oppositeFaceVertexIndexMap();
    for ( size_t i = 0; i < 4; i++ )
    {
        // map from top face corner index to bottom face corner index
        if ( cornersTop[i].z() < cornersBottom[cornerMap[i]].z() )
        {
            return 1; // gap below found
        }
    }
    return 0; // no gap below found
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::map<QString, RigGridQualityResultCalculator::ResultEntry> RigGridQualityResultCalculator::cellStatistics( RigCaseCellResultsData* resultsData,
                                                                                                               double sideAngleMax,
                                                                                                               double sideAngleMin,
                                                                                                               double topAngleMax,
                                                                                                               double topAngleMin,
                                                                                                               double maxPillarDeviation )
{
    if ( resultsData == nullptr ) return {};
    auto mainGrid = resultsData->mainGrid();
    if ( !mainGrid ) return {};

    // make sure results exist
    calculateResults( resultsData );

    auto activeCellInfo = resultsData->activeCellInfo();
    if ( !activeCellInfo ) return {};

    auto& resultsMinAngle           = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMinangleTopbase() ) );
    auto& resultsMaxAngle           = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMaxangleTopbase() ) );
    auto& resultsMinAngleSides      = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMinangleSides() ) );
    auto& resultsMaxAngleSides      = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMaxangleSides() ) );
    auto& resultsMinAngleProj       = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMinangleTopbaseProj() ) );
    auto& resultsMaxAngleProj       = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMaxangleTopbaseProj() ) );
    auto& resultsCollapsed          = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcCollapsed() ) );
    auto& resultsFaulted            = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcFaulted() ) );
    auto& resultsNegThickness       = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcNegativeThickness() ) );
    auto& resultsConcaveProj        = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcConcaveProj() ) );
    auto& resultsIsolated           = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcIsolated() ) );
    auto& resultsGapBelow           = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcGapBelow() ) );
    auto& resultsMaxPillarDeviation = outputValues( *resultsData, createDoubleAddress( RiaResultNames::qcMaxPillarDeviation() ) );
    auto& resultsInactiveNnc        = outputValues( *resultsData, createIntegerAddress( RiaResultNames::qcInactiveNnc() ) );

    auto nncAddress = createIntegerAddress( RiaResultNames::riNncCells(), RiaDefines::ResultCatType::STATIC_NATIVE );
    resultsData->ensureKnownResultLoaded( nncAddress );
    auto resultshasNnc = inputValues( *resultsData, nncAddress );

    // initialize results map
    std::map<QString, RigGridQualityResultCalculator::ResultEntry> results;
    for ( auto& resName : RiaResultNames::qcResultNames() )
    {
        results[resName] = RigGridQualityResultCalculator::ResultEntry();
    }

    // loop over all cells and get cells that match the criteria
    for ( int nativeResvCellIndex = 0; nativeResvCellIndex < static_cast<int>( mainGrid->totalCellCount() ); nativeResvCellIndex++ )
    {
        size_t resultIndex = activeCellInfo->cellResultIndex( ReservoirCellIndex( nativeResvCellIndex ) ).value();
        if ( resultIndex == cvf::UNDEFINED_SIZE_T ) continue;

        size_t i, j, k;
        if ( !mainGrid->ijkFromCellIndex( nativeResvCellIndex, &i, &j, &k ) ) continue;

        // use eclipse cell index for reporting
        i++;
        j++;
        k++;

        if ( resultsMaxAngleSides[resultIndex] > sideAngleMax )
        {
            results[RiaResultNames::qcMaxangleSides()].insert( { i, j, k } );
        }
        if ( resultsMinAngleSides[resultIndex] < sideAngleMin )
        {
            results[RiaResultNames::qcMinangleSides()].insert( { i, j, k } );
        }
        if ( resultsMaxAngle[resultIndex] > topAngleMax )
        {
            results[RiaResultNames::qcMaxangleTopbase()].insert( { i, j, k } );
        }
        if ( resultsMinAngle[resultIndex] < topAngleMin )
        {
            results[RiaResultNames::qcMinangleTopbase()].insert( { i, j, k } );
        }
        if ( resultsMaxPillarDeviation[resultIndex] > maxPillarDeviation )
        {
            // only report cell column for pillars
            results[RiaResultNames::qcMaxPillarDeviation()].insert( { i, j, 0 } );
        }
        if ( resultsCollapsed[resultIndex] > 0 )
        {
            results[RiaResultNames::qcCollapsed()].insert( { i, j, k } );
        }
        if ( resultsFaulted[resultIndex] > 0 )
        {
            results[RiaResultNames::qcFaulted()].insert( { i, j, k } );
        }
        if ( resultsNegThickness[resultIndex] > 0 )
        {
            results[RiaResultNames::qcNegativeThickness()].insert( { i, j, k } );
        }
        if ( resultsConcaveProj[resultIndex] > 0 )
        {
            results[RiaResultNames::qcConcaveProj()].insert( { i, j, k } );
        }
        if ( resultsIsolated[resultIndex] > 0 )
        {
            results[RiaResultNames::qcIsolated()].insert( { i, j, k } );
        }
        if ( resultsGapBelow[resultIndex] > 0 )
        {
            results[RiaResultNames::qcGapBelow()].insert( { i, j, k } );
        }
        if ( resultsMaxAngleProj[resultIndex] > topAngleMax )
        {
            results[RiaResultNames::qcMaxangleTopbaseProj()].insert( { i, j, k } );
        }
        if ( resultsMinAngleProj[resultIndex] < topAngleMin )
        {
            results[RiaResultNames::qcMinangleTopbaseProj()].insert( { i, j, k } );
        }
        if ( resultshasNnc && resultshasNnc->at( resultIndex ) > 0 )
        {
            results[RiaResultNames::riNncCells()].insert( { i, j, k } );
        }
        if ( resultsInactiveNnc[resultIndex] > 0 )
        {
            results[RiaResultNames::qcInactiveNnc()].insert( { i, j, k } );
        }
    }

    return results;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RigGridQualityResultCalculator::inactiveNncCellStatistics( RigCaseCellResultsData* data )
{
    QStringList result;
    if ( !data ) return result;

    auto mainGrid = data->mainGrid();
    if ( !mainGrid ) return result;
    if ( !mainGrid->nncData() ) return result;

    auto inactiveNncs = mainGrid->nncData()->inactiveNncs();
    for ( auto& conn : inactiveNncs )
    {
        size_t c1GlobIdx = conn.c1GlobIdx();
        size_t c2GlobIdx = conn.c2GlobIdx();
        size_t i1, j1, k1;
        size_t i2, j2, k2;
        if ( !mainGrid->ijkFromCellIndex( c1GlobIdx, &i1, &j1, &k1 ) ) continue;
        if ( !mainGrid->ijkFromCellIndex( c2GlobIdx, &i2, &j2, &k2 ) ) continue;
        auto facename = RigCellFaceGeometryTools::faceName( conn.face() );

        // use eclipse cell index for reporting
        result.append(
            QString( "%1 %2 %3 %7  to  %4 %5 %6" ).arg( i1 + 1 ).arg( j1 + 1 ).arg( k1 + 1 ).arg( i2 + 1 ).arg( j2 + 1 ).arg( k2 + 1 ).arg( facename ) );
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RigGridQualityResultCalculator::noCommonAreaNNCStatistics( RigCaseCellResultsData* data )
{
    QStringList result;
    if ( !data ) return result;

    auto mainGrid = data->mainGrid();
    if ( !mainGrid ) return result;
    if ( !mainGrid->nncData() ) return result;

    for ( auto& conn : mainGrid->nncData()->allConnections() )
    {
        if ( conn.hasCommonArea() ) continue;
        {
            size_t i1, j1, k1;
            size_t i2, j2, k2;
            if ( !mainGrid->ijkFromCellIndex( conn.c1GlobIdx(), &i1, &j1, &k1 ) ) continue;
            if ( !mainGrid->ijkFromCellIndex( conn.c2GlobIdx(), &i2, &j2, &k2 ) ) continue;

            auto facename = RigCellFaceGeometryTools::faceName( conn.face() );

            // use eclipse cell index for reporting
            result.append(
                QString( "%1 %2 %3 %7 to  %4 %5 %6" ).arg( i1 + 1 ).arg( j1 + 1 ).arg( k1 + 1 ).arg( i2 + 1 ).arg( j2 + 1 ).arg( k2 + 1 ).arg( facename ) );
        }
    }
    return result;
}
