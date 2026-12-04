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

#pragma once

#include <QDateTime>

#include <limits>
#include <optional>
#include <utility>
#include <vector>

class RigWellPath;
class RimSegmentCollection;

//--------------------------------------------------------------------------------------------------
/// Helper functions shared by the MSW table data export code paths.
//--------------------------------------------------------------------------------------------------
namespace RicMswTableDataTools
{

//--------------------------------------------------------------------------------------------------
/// MD range where the spacing between consecutive segment nodes is controlled. A fixed length cannot
/// be combined with min/max length, min and max length can be combined. A rule applies to the
/// segments whose node lies inside [startMD, endMD].
//--------------------------------------------------------------------------------------------------
struct SegmentationInterval
{
    double                startMD;
    double                endMD;
    std::optional<double> minLength;
    std::optional<double> maxLength;
    std::optional<double> fixedLength;
};

//--------------------------------------------------------------------------------------------------
/// Segmentation rules of a segment collection
//--------------------------------------------------------------------------------------------------
struct SegmentationSettings
{
    std::vector<SegmentationInterval> intervals;
    bool                              singleSegmentBeforeFirstPerforation = false;
    bool                              singleSegmentAfterLastPerforation   = false;
};

std::vector<std::pair<double, double>>
    createSubSegmentMDPairs( double startMD, double endMD, const std::vector<std::pair<double, double>>& customSegmentIntervals = {} );

std::vector<SegmentationInterval> segmentationIntervals( const RimSegmentCollection*     segmentCollection,
                                                         const std::optional<QDateTime>& exportDate );

SegmentationSettings segmentationSettings( const RimSegmentCollection* segmentCollection, const std::optional<QDateTime>& exportDate );

//--------------------------------------------------------------------------------------------------
/// Place the segment nodes of a branch. Candidate nodes are the cell (piece) centres in MD order.
/// Inside a fixed length interval, the candidates are replaced by nodes at the centre of segments of
/// the fixed length, starting at the interval start and limited to [max(outletMD, firstMD), lastMD].
/// Inside a min length interval, candidates closer than the min length to the previous node are
/// dropped. Inside a max length interval, evenly spaced nodes are inserted until no spacing exceeds
/// the max length; the spacing is measured from the previous node, but never from before the interval start.
//--------------------------------------------------------------------------------------------------
std::vector<double> placeSegmentNodes( double                                   outletMD,
                                       const std::vector<double>&               candidateNodes,
                                       const std::vector<SegmentationInterval>& intervals,
                                       double                                   lastMD  = std::numeric_limits<double>::infinity(),
                                       double                                   firstMD = -std::numeric_limits<double>::infinity() );

//--------------------------------------------------------------------------------------------------
/// Replace the nodes in [regionStartMD, firstPerforationMD) and/or (lastPerforationMD, regionEndMD]
/// by a single node at the centre of the region. Regions with a single node are unchanged.
//--------------------------------------------------------------------------------------------------
std::vector<double> collapseNodesOutsidePerforations( const std::vector<double>& nodes,
                                                      double                     regionStartMD,
                                                      double                     regionEndMD,
                                                      double                     firstPerforationMD,
                                                      double                     lastPerforationMD,
                                                      bool                       singleBefore,
                                                      bool                       singleAfter );

//--------------------------------------------------------------------------------------------------
/// Add nodes at the required measured depths, so that these depths are exported unmodified as WELSEGS
/// node lengths. The required depths always take precedence over the nodes placed by the segmentation
/// rules. Required depths at or above outletMD or below lastMD are ignored, and depths within the
/// tolerance of each other are merged. A rule node in 'nodes' is dropped if
///  - a required depth is closer than the min length of the segmentation interval it is inside (the
///    tolerance if there is no min length)
///  - it is inside a single segment region (exclusive bounds) that contains a required depth
///  - it is inside a cell piece (exclusive bounds) that starts and ends at the outlet or a required
///    depth, and no segmentation interval applies to it. The piece is then covered by the nodes at
///    its ends, instead of an extra node in the middle.
/// If ruleNodeToNode is given, it is set to the index in the returned nodes of the node serving each
/// rule node: the rule node itself, or for a dropped rule node the nearest required depth (inside its
/// single segment region if it has one). The centre node of a cell piece is served by the node at the
/// end of the piece, as the segment of that node covers the piece.
//--------------------------------------------------------------------------------------------------
std::vector<double> insertRequiredNodes( const std::vector<double>&                    nodes,
                                         const std::vector<double>&                    requiredMDs,
                                         double                                        outletMD,
                                         double                                        lastMD,
                                         const std::vector<SegmentationInterval>&      intervals            = {},
                                         const std::vector<std::pair<double, double>>& singleSegmentRegions = {},
                                         std::vector<size_t>*                          ruleNodeToNode       = nullptr,
                                         const std::vector<std::pair<double, double>>& cellPieces           = {} );

//--------------------------------------------------------------------------------------------------
/// Index of the nearest node upstream of md, i.e. the node with the largest MD not greater than md.
/// If md is upstream of all nodes, the most upstream node is used. Returns std::nullopt if there are
/// no nodes.
//--------------------------------------------------------------------------------------------------
std::optional<size_t> upstreamNodeIndex( const std::vector<double>& nodes, double md );

//--------------------------------------------------------------------------------------------------
/// Index of the node nearest to md, the first node wins ties. Mirrors the COMPSEGS connection to
/// segment assignment in OPM (Compsegs.cpp). If downstreamNodeWinsTies is set, the node with the
/// largest MD wins when two nodes are equally near: the segment of a node covers the pipe above the
/// node, so a cell between two nodes belongs to the segment of the downstream node.
/// Returns std::nullopt if there are no nodes.
//--------------------------------------------------------------------------------------------------
std::optional<size_t> nearestNodeIndex( const std::vector<double>& nodes, double md, bool downstreamNodeWinsTies = false );

double tvdFromMeasuredDepth( const RigWellPath& wellPathGeometry, double measuredDepth );

inline constexpr double valveSegmentLength = 0.1;

} // namespace RicMswTableDataTools
