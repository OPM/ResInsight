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
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"
#include "RigMainGrid.h"

#include <utility>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigGridQualityResultCalculator::RigGridQualityResultCalculator( RigCaseCellResultsData& resultsData )
    : RigEclipseResultCalculator( resultsData )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigGridQualityResultCalculator::~RigGridQualityResultCalculator()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigGridQualityResultCalculator::isMatching( const RigEclipseResultAddress& resVarAddr ) const
{
    return RiaResultNames::qcResultNames().contains( resVarAddr.resultName() ) &&
           resVarAddr.resultCatType() == RiaDefines::ResultCatType::QUALITY_CONTROL;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigGridQualityResultCalculator::calculate( const RigEclipseResultAddress&, size_t timeStepIndex )
{
    auto mainGrid = m_resultsData->mainGrid();
    if ( !mainGrid ) return;

    size_t minangleIdx = m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMinangleTopbase() ), false );
    size_t maxangleIdx = m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxangleTopbase() ), false );
    size_t minangleSidesIdx = m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMinangleSides() ), false );
    size_t maxangleSidesIdx = m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxangleSides() ), false );
    size_t minangleProjIdx =
        m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMinangleTopbaseProj() ), false );
    size_t maxangleProjIdx =
        m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxangleTopbaseProj() ), false );
    size_t collapsedIdx = m_resultsData->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcCollapsed() ), false );
    size_t faultedIdx   = m_resultsData->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcFaulted() ), false );
    size_t negThicknessIdx =
        m_resultsData->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcNegativeThickness() ), false );
    size_t concaveProjIdx = m_resultsData->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcConcaveProj() ), false );
    size_t isolatedIdx    = m_resultsData->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcIsolated() ), false );
    size_t gapBelowIdx    = m_resultsData->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcGapBelow() ), false );
    size_t maxPillarDeviationIdx =
        m_resultsData->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxPillarDeviation() ), false );

    m_resultsData->m_cellScalarResults[minangleIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[maxangleIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[minangleSidesIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[maxangleSidesIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[minangleProjIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[maxangleProjIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[collapsedIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[faultedIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[negThicknessIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[concaveProjIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[isolatedIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[gapBelowIdx].resize( 1 );
    m_resultsData->m_cellScalarResults[maxPillarDeviationIdx].resize( 1 );

    std::vector<double>& outputMinAngle           = m_resultsData->m_cellScalarResults[minangleIdx][0];
    std::vector<double>& outputMaxAngle           = m_resultsData->m_cellScalarResults[maxangleIdx][0];
    std::vector<double>& outputMinAngleSides      = m_resultsData->m_cellScalarResults[minangleSidesIdx][0];
    std::vector<double>& outputMaxAngleSides      = m_resultsData->m_cellScalarResults[maxangleSidesIdx][0];
    std::vector<double>& outputMinAngleProj       = m_resultsData->m_cellScalarResults[minangleProjIdx][0];
    std::vector<double>& outputMaxAngleProj       = m_resultsData->m_cellScalarResults[maxangleProjIdx][0];
    std::vector<double>& outputCollapsed          = m_resultsData->m_cellScalarResults[collapsedIdx][0];
    std::vector<double>& outputFaulted            = m_resultsData->m_cellScalarResults[faultedIdx][0];
    std::vector<double>& outputNegThickness       = m_resultsData->m_cellScalarResults[negThicknessIdx][0];
    std::vector<double>& outputConcaveProj        = m_resultsData->m_cellScalarResults[concaveProjIdx][0];
    std::vector<double>& outputIsolated           = m_resultsData->m_cellScalarResults[isolatedIdx][0];
    std::vector<double>& outputGapBelow           = m_resultsData->m_cellScalarResults[gapBelowIdx][0];
    std::vector<double>& outputMaxPillarDeviation = m_resultsData->m_cellScalarResults[maxPillarDeviationIdx][0];

    size_t cellResultCount = m_resultsData->m_activeCellInfo->reservoirActiveCellCount();
    auto   activeCellInfo  = m_resultsData->activeCellInfo();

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
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigGridQualityResultCalculator::calculateResults( RigCaseCellResultsData* data )
{
    if ( !data ) return;

    RigGridQualityResultCalculator calc( *data );

    // all qc results are calculated together, so asking to calculate one of them is sufficient
    auto address = createDoubleAddress( RiaResultNames::qcNegativeThickness() );
    calc.calculate( address, 0 );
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
RigEclipseResultAddress RigGridQualityResultCalculator::createIntegerAddress( QString resultName )
{
    return RigEclipseResultAddress( RiaDefines::ResultCatType::QUALITY_CONTROL, RiaDefines::ResultDataType::INTEGER, resultName );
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
    auto neighborCell = cell.neighborCell( cvf::StructGridInterface::NEG_K );
    if ( neighborCell.isInvalid() ) return 0;
    auto        cornersTop    = cell.faceCorners( cvf::StructGridInterface::NEG_K );
    auto        cornersBottom = neighborCell.faceCorners( cvf::StructGridInterface::POS_K );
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
std::map<QString, RigGridQualityResultCalculator::ResultEntry> RigGridQualityResultCalculator::cellStatistics( RigCaseCellResultsData* data,
                                                                                                               double sideAngleMax,
                                                                                                               double sideAngleMin,
                                                                                                               double topAngleMax,
                                                                                                               double topAngleMin,
                                                                                                               double maxPillarDeviation )
{
    if ( data == nullptr ) return {};
    auto mainGrid = data->mainGrid();
    if ( !mainGrid ) return {};

    // make sure results exist
    calculateResults( data );

    auto activeCellInfo = data->activeCellInfo();
    if ( !activeCellInfo ) return {};

    size_t minangleIdx      = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMinangleTopbase() ), false );
    size_t maxangleIdx      = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxangleTopbase() ), false );
    size_t minangleSidesIdx = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMinangleSides() ), false );
    size_t maxangleSidesIdx = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxangleSides() ), false );
    size_t minangleProjIdx  = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMinangleTopbaseProj() ), false );
    size_t maxangleProjIdx  = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxangleTopbaseProj() ), false );
    size_t collapsedIdx     = data->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcCollapsed() ), false );
    size_t faultedIdx       = data->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcFaulted() ), false );
    size_t negThicknessIdx  = data->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcNegativeThickness() ), false );
    size_t concaveProjIdx   = data->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcConcaveProj() ), false );
    size_t isolatedIdx      = data->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcIsolated() ), false );
    size_t gapBelowIdx      = data->findOrCreateScalarResultIndex( createIntegerAddress( RiaResultNames::qcGapBelow() ), false );
    size_t maxPillarDeviationIdx = data->findOrCreateScalarResultIndex( createDoubleAddress( RiaResultNames::qcMaxPillarDeviation() ), false );

    std::vector<double>& outputMinAngle           = data->m_cellScalarResults[minangleIdx][0];
    std::vector<double>& outputMaxAngle           = data->m_cellScalarResults[maxangleIdx][0];
    std::vector<double>& outputMinAngleSides      = data->m_cellScalarResults[minangleSidesIdx][0];
    std::vector<double>& outputMaxAngleSides      = data->m_cellScalarResults[maxangleSidesIdx][0];
    std::vector<double>& outputMinAngleProj       = data->m_cellScalarResults[minangleProjIdx][0];
    std::vector<double>& outputMaxAngleProj       = data->m_cellScalarResults[maxangleProjIdx][0];
    std::vector<double>& outputCollapsed          = data->m_cellScalarResults[collapsedIdx][0];
    std::vector<double>& outputFaulted            = data->m_cellScalarResults[faultedIdx][0];
    std::vector<double>& outputNegThickness       = data->m_cellScalarResults[negThicknessIdx][0];
    std::vector<double>& outputConcaveProj        = data->m_cellScalarResults[concaveProjIdx][0];
    std::vector<double>& outputIsolated           = data->m_cellScalarResults[isolatedIdx][0];
    std::vector<double>& outputGapBelow           = data->m_cellScalarResults[gapBelowIdx][0];
    std::vector<double>& outputMaxPillarDeviation = data->m_cellScalarResults[maxPillarDeviationIdx][0];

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

        if ( outputMaxAngleSides[resultIndex] > sideAngleMax )
        {
            results[RiaResultNames::qcMaxangleSides()].insert( { i, j, k } );
        }
        if ( outputMinAngleSides[resultIndex] < sideAngleMin )
        {
            results[RiaResultNames::qcMinangleSides()].insert( { i, j, k } );
        }
        if ( outputMaxAngle[resultIndex] > topAngleMax )
        {
            results[RiaResultNames::qcMaxangleTopbase()].insert( { i, j, k } );
        }
        if ( outputMinAngle[resultIndex] < topAngleMin )
        {
            results[RiaResultNames::qcMinangleTopbase()].insert( { i, j, k } );
        }
        if ( outputMaxPillarDeviation[resultIndex] > maxPillarDeviation )
        {
            results[RiaResultNames::qcMaxPillarDeviation()].insert( { i, j, 0 } );
        }
        if ( outputCollapsed[resultIndex] > 0 )
        {
            results[RiaResultNames::qcCollapsed()].insert( { i, j, k } );
        }
        if ( outputFaulted[resultIndex] > 0 )
        {
            results[RiaResultNames::qcFaulted()].insert( { i, j, k } );
        }
        if ( outputNegThickness[resultIndex] > 0 )
        {
            results[RiaResultNames::qcNegativeThickness()].insert( { i, j, k } );
        }
        if ( outputConcaveProj[resultIndex] > 0 )
        {
            results[RiaResultNames::qcConcaveProj()].insert( { i, j, k } );
        }
        if ( outputIsolated[resultIndex] > 0 )
        {
            results[RiaResultNames::qcIsolated()].insert( { i, j, k } );
        }
        if ( outputGapBelow[resultIndex] > 0 )
        {
            results[RiaResultNames::qcGapBelow()].insert( { i, j, k } );
        }
        if ( outputMaxAngleProj[resultIndex] > topAngleMax )
        {
            results[RiaResultNames::qcMaxangleTopbaseProj()].insert( { i, j, k } );
        }
        if ( outputMinAngleProj[resultIndex] < topAngleMin )
        {
            results[RiaResultNames::qcMinangleTopbaseProj()].insert( { i, j, k } );
        }
    }

    return results;
}
