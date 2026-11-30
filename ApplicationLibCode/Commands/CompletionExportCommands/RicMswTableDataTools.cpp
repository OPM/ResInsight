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

#include "RicMswTableDataTools.h"

#include "Well/RigWellPath.h"

#include "RimSegmentCollection.h"
#include "RimSegmentInterval.h"
#include "RimWellPath.h"

#include "cafAssert.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

//--------------------------------------------------------------------------------------------------
/// Custom intervals define exact segment boundaries where specified
//--------------------------------------------------------------------------------------------------
std::vector<std::pair<double, double>>
    RicMswTableDataTools::createSubSegmentMDPairs( double                                        startMD,
                                                   double                                        endMD,
                                                   const std::vector<std::pair<double, double>>& customSegmentIntervals )
{
    std::vector<std::pair<double, double>> subSegmentMDPairs;

    if ( customSegmentIntervals.empty() )
    {
        subSegmentMDPairs.push_back( std::make_pair( startMD, endMD ) );
        return subSegmentMDPairs;
    }

    // Collect all boundaries (start, end, custom interval boundaries) and sort them
    std::set<double> boundaries;
    boundaries.insert( startMD );
    boundaries.insert( endMD );

    // Add custom interval boundaries that overlap with [startMD, endMD]
    for ( const auto& [customStart, customEnd] : customSegmentIntervals )
    {
        // Check if custom interval overlaps with [startMD, endMD]
        if ( customEnd > startMD && customStart < endMD )
        {
            // Clip custom interval to [startMD, endMD] range
            double clippedStart = std::max( customStart, startMD );
            double clippedEnd   = std::min( customEnd, endMD );

            if ( clippedStart < clippedEnd )
            {
                boundaries.insert( clippedStart );
                boundaries.insert( clippedEnd );
            }
        }
    }

    // Convert boundaries to sorted vector
    std::vector<double> sortedBoundaries( boundaries.begin(), boundaries.end() );

    // For each gap between boundaries, use the exact boundary pair
    for ( size_t i = 0; i + 1 < sortedBoundaries.size(); ++i )
    {
        subSegmentMDPairs.push_back( std::make_pair( sortedBoundaries[i], sortedBoundaries[i + 1] ) );
    }

    return subSegmentMDPairs;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RicMswTableDataTools::SegmentationInterval>
    RicMswTableDataTools::segmentationIntervals( const RimSegmentCollection* segmentCollection, const std::optional<QDateTime>& exportDate )
{
    std::vector<SegmentationInterval> result;
    if ( !segmentCollection ) return result;

    for ( const auto* interval : segmentCollection->segmentationIntervals( exportDate ) )
    {
        result.push_back(
            { interval->startMD(), interval->endMD(), interval->minSegmentLength(), interval->maxSegmentLength(), interval->fixedSegmentLength() } );
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RicMswTableDataTools::SegmentationSettings RicMswTableDataTools::segmentationSettings( const RimSegmentCollection*     segmentCollection,
                                                                                       const std::optional<QDateTime>& exportDate )
{
    SegmentationSettings settings;
    if ( !segmentCollection ) return settings;

    settings.intervals                           = segmentationIntervals( segmentCollection, exportDate );
    settings.singleSegmentBeforeFirstPerforation = segmentCollection->singleSegmentBeforeFirstPerforation();
    settings.singleSegmentAfterLastPerforation   = segmentCollection->singleSegmentAfterLastPerforation();
    return settings;
}

namespace
{
const RicMswTableDataTools::SegmentationInterval* intervalAtMD( const std::vector<RicMswTableDataTools::SegmentationInterval>& intervals,
                                                                double                                                         md )
{
    for ( const auto& interval : intervals )
    {
        if ( md >= interval.startMD && md <= interval.endMD ) return &interval;
    }
    return nullptr;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double> RicMswTableDataTools::placeSegmentNodes( double                                   outletMD,
                                                             const std::vector<double>&               allCandidateNodes,
                                                             const std::vector<SegmentationInterval>& intervals,
                                                             double                                   lastMD,
                                                             double                                   firstMD )
{
    if ( intervals.empty() ) return allCandidateNodes;

    const double tolerance = 1.0e-6;

    // Fixed length: replace the candidates inside the interval by nodes at the centre of fixed length segments
    std::vector<double> candidateNodes;
    for ( double candidate : allCandidateNodes )
    {
        const auto* interval = intervalAtMD( intervals, candidate );
        if ( !interval || !interval->fixedLength.has_value() ) candidateNodes.push_back( candidate );
    }
    for ( const auto& interval : intervals )
    {
        if ( !interval.fixedLength.has_value() || *interval.fixedLength <= 0.0 ) continue;

        const double length = *interval.fixedLength;
        const double endMD  = std::min( interval.endMD, lastMD );
        for ( int k = 0;; ++k )
        {
            const double segmentStart = std::max( { interval.startMD + k * length, outletMD, firstMD } );
            const double segmentEnd   = std::min( interval.startMD + ( k + 1 ) * length, endMD );
            if ( interval.startMD + k * length >= endMD - tolerance ) break;
            if ( segmentEnd - segmentStart > tolerance ) candidateNodes.push_back( 0.5 * ( segmentStart + segmentEnd ) );
        }
    }
    std::ranges::sort( candidateNodes );

    // Min length: greedily keep candidates at least the min length from the previous kept node
    std::vector<double> keptNodes;
    double              previousMD = outletMD;
    for ( size_t i = 0; i < candidateNodes.size(); )
    {
        const auto* interval = intervalAtMD( intervals, candidateNodes[i] );
        if ( !interval || !interval->minLength.has_value() )
        {
            keptNodes.push_back( candidateNodes[i] );
            previousMD = candidateNodes[i++];
            continue;
        }

        const double minLength = *interval->minLength;
        bool         anyKept   = false;
        size_t       j         = i;
        for ( ; j < candidateNodes.size() && intervalAtMD( intervals, candidateNodes[j] ) == interval; ++j )
        {
            if ( candidateNodes[j] - previousMD >= minLength - tolerance )
            {
                keptNodes.push_back( candidateNodes[j] );
                previousMD = candidateNodes[j];
                anyKept    = true;
            }
        }

        // Keep one node for an interval shorter than the min length, the last one gives the longest segment
        if ( !anyKept )
        {
            keptNodes.push_back( candidateNodes[j - 1] );
            previousMD = candidateNodes[j - 1];
        }
        i = j;
    }

    // Max length: insert evenly spaced nodes where the spacing to the previous node is too long
    std::vector<double> nodes;
    previousMD = outletMD;
    for ( double nodeMD : keptNodes )
    {
        const auto* interval = intervalAtMD( intervals, nodeMD );
        if ( interval && interval->maxLength.has_value() )
        {
            const double maxLength  = *interval->maxLength;
            const double splitStart = std::max( previousMD, interval->startMD );
            const double gap        = nodeMD - splitStart;
            if ( gap > maxLength + tolerance )
            {
                const int    segmentCount = static_cast<int>( std::ceil( ( gap - tolerance ) / maxLength ) );
                const double spacing      = gap / segmentCount;
                for ( int k = 1; k < segmentCount; ++k )
                {
                    nodes.push_back( splitStart + k * spacing );
                }
            }
        }
        nodes.push_back( nodeMD );
        previousMD = nodeMD;
    }

    return nodes;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double> RicMswTableDataTools::collapseNodesOutsidePerforations( const std::vector<double>& nodes,
                                                                            double                     regionStartMD,
                                                                            double                     regionEndMD,
                                                                            double                     firstPerforationMD,
                                                                            double                     lastPerforationMD,
                                                                            bool                       singleBefore,
                                                                            bool                       singleAfter )
{
    if ( firstPerforationMD > lastPerforationMD ) return nodes;

    const auto countBefore    = std::ranges::count_if( nodes, [&]( double md ) { return md < firstPerforationMD; } );
    const auto countAfter     = std::ranges::count_if( nodes, [&]( double md ) { return md > lastPerforationMD; } );
    const bool collapseBefore = singleBefore && countBefore >= 2;
    const bool collapseAfter  = singleAfter && countAfter >= 2;

    std::vector<double> result;
    if ( collapseBefore ) result.push_back( 0.5 * ( regionStartMD + firstPerforationMD ) );
    bool afterAdded = false;
    for ( double md : nodes )
    {
        if ( collapseBefore && md < firstPerforationMD ) continue;
        if ( collapseAfter && md > lastPerforationMD )
        {
            if ( !afterAdded ) result.push_back( 0.5 * ( lastPerforationMD + regionEndMD ) );
            afterAdded = true;
            continue;
        }
        result.push_back( md );
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<double> RicMswTableDataTools::insertRequiredNodes( const std::vector<double>&                    nodes,
                                                               const std::vector<double>&                    requiredMDs,
                                                               double                                        outletMD,
                                                               double                                        lastMD,
                                                               const std::vector<SegmentationInterval>&      intervals,
                                                               const std::vector<std::pair<double, double>>& singleSegmentRegions,
                                                               std::vector<size_t>*                          ruleNodeToNode,
                                                               const std::vector<std::pair<double, double>>& cellPieces )
{
    const double tolerance = 1.0e-3;

    // Required depths within tolerance of each other are merged. Sorting first makes the lowest depth the one that is
    // kept, and it is never moved, so it is always exported exactly.
    std::vector<double> sortedRequiredMDs = requiredMDs;
    std::ranges::sort( sortedRequiredMDs );

    std::vector<double> required;
    for ( double md : sortedRequiredMDs )
    {
        if ( md <= outletMD + tolerance || md > lastMD + tolerance ) continue;
        if ( !required.empty() && md - required.back() <= tolerance ) continue;
        required.push_back( md );
    }

    const auto regionContaining = [&singleSegmentRegions]( double md ) -> const std::pair<double, double>*
    {
        for ( const auto& region : singleSegmentRegions )
        {
            if ( md > region.first && md < region.second ) return &region;
        }
        return nullptr;
    };

    // A rule node is dropped if a required depth is closer than the min length of its segmentation interval (the
    // tolerance if there is no min length), if its single segment region contains a required depth, or if it is the
    // centre of a cell piece with the outlet or a required depth at both ends
    const auto isBoundary = [&]( double md )
    {
        return std::abs( md - outletMD ) <= tolerance ||
               std::ranges::any_of( required, [&]( double r ) { return std::abs( r - md ) <= tolerance; } );
    };

    std::vector<bool>                  keepRuleNode( nodes.size(), true );
    std::vector<std::optional<double>> centrelessPieceEndMD( nodes.size() );
    for ( size_t i = 0; i < nodes.size(); ++i )
    {
        const double nodeMD      = nodes[i];
        const auto*  interval    = intervalAtMD( intervals, nodeMD );
        const double minDistance = interval && interval->minLength.has_value() ? std::max( *interval->minLength, tolerance ) : tolerance;
        const auto*  region      = regionContaining( nodeMD );
        const bool   closeToReq  = std::ranges::any_of( required, [&]( double md ) { return std::abs( md - nodeMD ) < minDistance; } );
        const bool regionHasReq  = region && std::ranges::any_of( required, [&]( double md ) { return regionContaining( md ) == region; } );
        const auto pieceBetweenReq = interval ? cellPieces.end()
                                              : std::ranges::find_if( cellPieces,
                                                                      [&]( const std::pair<double, double>& piece )
                                                                      {
                                                                          return nodeMD > piece.first && nodeMD < piece.second &&
                                                                                 isBoundary( piece.first ) && isBoundary( piece.second );
                                                                      } );
        if ( pieceBetweenReq != cellPieces.end() ) centrelessPieceEndMD[i] = pieceBetweenReq->second;

        keepRuleNode[i] = !closeToReq && !regionHasReq && !centrelessPieceEndMD[i].has_value();
    }

    std::vector<double> result = required;
    for ( size_t i = 0; i < nodes.size(); ++i )
    {
        if ( keepRuleNode[i] ) result.push_back( nodes[i] );
    }
    std::ranges::sort( result );

    if ( ruleNodeToNode )
    {
        ruleNodeToNode->clear();
        for ( size_t i = 0; i < nodes.size(); ++i )
        {
            // A dropped rule node is served by the nearest required depth, inside its single segment region if any.
            // The centre node of a cell piece is served by the node at the end of the piece, as the segment of that
            // node covers the piece. The node at the start of the piece is the end of the segment above it.
            std::vector<double> candidates = result;
            double              searchMD   = nodes[i];
            if ( centrelessPieceEndMD[i] )
            {
                candidates = required;
                searchMD   = *centrelessPieceEndMD[i];
            }
            else if ( !keepRuleNode[i] )
            {
                const auto* region = regionContaining( nodes[i] );
                candidates.clear();
                for ( double md : required )
                {
                    if ( !region || regionContaining( md ) == region ) candidates.push_back( md );
                }
                if ( candidates.empty() ) candidates = result;
            }

            const auto   nearest = nearestNodeIndex( candidates, searchMD );
            const double target  = nearest ? candidates[*nearest] : nodes[i];
            ruleNodeToNode->push_back( std::ranges::lower_bound( result, target ) - result.begin() );
        }
    }

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<size_t> RicMswTableDataTools::upstreamNodeIndex( const std::vector<double>& nodes, double md )
{
    if ( nodes.empty() ) return std::nullopt;

    std::optional<size_t> upstream;
    double                minDistance = std::numeric_limits<double>::infinity();
    for ( size_t i = 0; i < nodes.size(); ++i )
    {
        const double distance = md - nodes[i];
        if ( distance >= 0.0 && distance < minDistance )
        {
            minDistance = distance;
            upstream    = i;
        }
    }

    // md is upstream of all nodes, use the most upstream node
    if ( !upstream ) upstream = std::ranges::min_element( nodes ) - nodes.begin();
    return upstream;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<size_t> RicMswTableDataTools::nearestNodeIndex( const std::vector<double>& nodes, double md, bool downstreamNodeWinsTies )
{
    // Distances closer than this are a tie, so that the choice does not depend on rounding
    const double tieTolerance = 1.0e-6;

    std::optional<size_t> nearest;
    double                minDistance = std::numeric_limits<double>::infinity();
    for ( size_t i = 0; i < nodes.size(); ++i )
    {
        const double distance = std::abs( md - nodes[i] );
        if ( downstreamNodeWinsTies )
        {
            const bool isTie = nearest && std::abs( distance - minDistance ) <= tieTolerance;
            if ( !nearest || ( isTie ? nodes[i] > nodes[*nearest] : distance < minDistance ) )
            {
                minDistance = distance;
                nearest     = i;
            }
        }
        else if ( distance < minDistance )
        {
            minDistance = distance;
            nearest     = i;
        }
    }
    return nearest;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RicMswTableDataTools::tvdFromMeasuredDepth( const RimWellPath* wellPath, double measuredDepth )
{
    auto wellPathGeometry = wellPath->wellPathGeometry();
    CAF_ASSERT( wellPathGeometry );

    double tvdValue = -wellPathGeometry->interpolatedPointAlongWellPath( measuredDepth ).z();

    return tvdValue;
}
