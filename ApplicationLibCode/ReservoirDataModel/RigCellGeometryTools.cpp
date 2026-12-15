/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2017     Statoil ASA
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

#include "RigCellGeometryTools.h"
#include "RigCell.h"
#include "RigGeometryTools.h"
#include "cvfStructGrid.h"

#include "cafAssert.h"
#include "cafHexGridIntersectionTools/cafHexGridIntersectionTools.h"
#include "cvfBoundingBox.h"
#include "cvfMatrix3.h"

#include "clipper2/clipper.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

//--------------------------------------------------------------------------------------------------
/// Efficient Computation of Volume of Hexahedral Cells
/// Jeffrey Grandy, Lawrence Livermore National Laboratory
/// https://www.osti.gov/servlets/purl/632793/
///
/// Note that in the paper the following vertex numbering is used
///     6---------7
///    /|        /|     |k
///   / |       / |     | /j
///  4---------5  |     |/
///  |  2------|--3     *---i
///  | /       | /
///  |/        |/
///  0---------1
///
/// While in ResInsight, this is the numbering. Thus we need to swap 2<->3, 6<->7 in the equations.
/// Note the negative k! This causes an additional set of 0<->4, 1<->5, etc. index swaps.
///     7---------6
///    /|        /|     |-k
///   / |       / |     | /j
///  4---------5  |     |/
///  |  3------|--2     *---i
///  | /       | /
///  |/        |/
///  0---------1
//--------------------------------------------------------------------------------------------------
double RigCellGeometryTools::calculateCellVolume( const std::array<cvf::Vec3d, 8>& x )
{
    // 6 * 3 flops = 18 flops

    // Perform index swap when retrieving corners but keep indices in variable names matching paper.
    cvf::Vec3d x3mx0 = x[6] - x[4]; // Swap 3->2, then negate z by 2->6 and 0->4
    cvf::Vec3d x5mx0 = x[1] - x[4]; // Negate z by Swap 5->1 and 0->4
    cvf::Vec3d x6mx0 = x[3] - x[4]; // Swap 6->7, then negate z by 7->3 and 0->4
    cvf::Vec3d x7mx1 = x[2] - x[5]; // Swap 7->6, then negate z by 6->2 and 1->5
    cvf::Vec3d x7mx2 = x[2] - x[7]; // Swap 7->6, 2->3, then negate z by 6->2 and 3->7
    cvf::Vec3d x7mx4 = x[2] - x[0]; // Swap 7->6 then negate z by 6->2 and 4->0

    // 3 flops for summation + 5 for dot product + 9 flops for cross product = 17 flops
    double det1 = ( x7mx1 + x6mx0 ) * ( x7mx2 ^ x3mx0 );
    // 3 flops for summation + 5 for dot product + 9 flops for cross product = 17 flops
    double det2 = x6mx0 * ( ( x7mx2 + x5mx0 ) ^ x7mx4 );
    // 3 flops for summation + 5 for dot product + 9 flops for cross product = 17 flops
    double det3 = x7mx1 * ( x5mx0 ^ ( x7mx4 + x3mx0 ) );

    // 2 flops for summation + 1 for division = 3 flops
    double volume = ( det1 + det2 + det3 ) / 12.0;

    // In order for this to work in any rotation of the cell, we need the absolute value. 1 flop.
    return std::abs( volume ); // Altogether 18 + 3*17 + 3 + 1 flops = 73 flops.
}

//--------------------------------------------------------------------------------------------------
/// A reasonable approximation to the overlap volume
//--------------------------------------------------------------------------------------------------
bool RigCellGeometryTools::estimateHexOverlapWithBoundingBox( const std::array<cvf::Vec3d, 8>& hexCorners,
                                                              const cvf::BoundingBox&          boundingBox,
                                                              std::array<cvf::Vec3d, 8>*       overlapElement,
                                                              cvf::BoundingBox*                overlapBoundingBox )
{
    CAF_ASSERT( overlapElement && overlapBoundingBox );
    *overlapBoundingBox = cvf::BoundingBox();

    std::vector<cvf::Vec3d> uniqueTopPoints = { hexCorners[0], hexCorners[1], hexCorners[2], hexCorners[3] };
    auto                    uniqueTopEnd    = std::unique( uniqueTopPoints.begin(), uniqueTopPoints.end() );

    if ( uniqueTopEnd - uniqueTopPoints.begin() < 3u ) return false;

    cvf::Plane topPlane;
    if ( !topPlane.setFromPoints( uniqueTopPoints[0], uniqueTopPoints[1], uniqueTopPoints[2] ) ) return false;

    std::vector<cvf::Vec3d> uniqueBottomPoints = { hexCorners[4], hexCorners[5], hexCorners[6], hexCorners[7] };
    auto                    uniqueBottomEnd    = std::unique( uniqueBottomPoints.begin(), uniqueBottomPoints.end() );
    if ( uniqueBottomEnd - uniqueBottomPoints.begin() < 3u ) return false;

    cvf::Plane bottomPlane;
    if ( !bottomPlane.setFromPoints( uniqueBottomPoints[0], uniqueBottomPoints[1], uniqueBottomPoints[2] ) ) return false;

    const cvf::Vec3d& boundingMin = boundingBox.min();
    const cvf::Vec3d& boundingMax = boundingBox.max();

    for ( size_t i = 0; i < 4; ++i )
    {
        const cvf::Vec3d& hexCorner = hexCorners[i];
        double            x         = std::clamp( hexCorner.x(), boundingMin.x(), boundingMax.x() );
        double            y         = std::clamp( hexCorner.y(), boundingMin.y(), boundingMax.y() );
        cvf::Vec3d        corner;
        cvf::Vec3d        maxZCorner( x, y, boundingMax.z() );
        cvf::Vec3d        minZCorner( x, y, boundingMin.z() );
        if ( topPlane.intersect( minZCorner, maxZCorner, &corner ) )
        {
            overlapBoundingBox->add( corner );
            std::swap( ( *overlapElement )[i], corner );
        }
        else
        {
            double     z = std::clamp( hexCorner.z(), boundingMin.z(), boundingMax.z() );
            cvf::Vec3d clampedCorner( x, y, z );
            overlapBoundingBox->add( clampedCorner );
            ( *overlapElement )[i] = clampedCorner;
        }
    }
    for ( size_t i = 4; i < 8; ++i )
    {
        const cvf::Vec3d& hexCorner = hexCorners[i];
        double            x         = std::clamp( hexCorner.x(), boundingMin.x(), boundingMax.x() );
        double            y         = std::clamp( hexCorner.y(), boundingMin.y(), boundingMax.y() );
        cvf::Vec3d        corner;
        cvf::Vec3d        maxZCorner( x, y, boundingMax.z() );
        cvf::Vec3d        minZCorner( x, y, boundingMin.z() );
        if ( bottomPlane.intersect( minZCorner, maxZCorner, &corner ) )
        {
            overlapBoundingBox->add( corner );
            std::swap( ( *overlapElement )[i], corner );
        }
        else
        {
            double     z = std::clamp( hexCorner.z(), boundingMin.z(), boundingMax.z() );
            cvf::Vec3d clampedCorner( x, y, z );
            overlapBoundingBox->add( clampedCorner );
            ( *overlapElement )[i] = clampedCorner;
        }
    }

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigCellGeometryTools::createPolygonFromLineSegments( std::list<std::pair<cvf::Vec3d, cvf::Vec3d>>& intersectionLineSegments,
                                                          std::vector<std::vector<cvf::Vec3d>>&         polygons,
                                                          double                                        tolerance )
{
    bool startNewPolygon = true;
    while ( !intersectionLineSegments.empty() )
    {
        if ( startNewPolygon )
        {
            std::vector<cvf::Vec3d> polygon;
            // Add first line segments to polygon and remove from list
            std::pair<cvf::Vec3d, cvf::Vec3d> linesegment = intersectionLineSegments.front();
            polygon.push_back( linesegment.first );
            polygon.push_back( linesegment.second );
            intersectionLineSegments.remove( linesegment );
            polygons.push_back( polygon );
            startNewPolygon = false;
        }

        std::vector<cvf::Vec3d>& polygon = polygons.back();

        // Search remaining list for next point...

        bool isFound = false;

        for ( std::list<std::pair<cvf::Vec3d, cvf::Vec3d>>::iterator lIt = intersectionLineSegments.begin();
              lIt != intersectionLineSegments.end();
              lIt++ )
        {
            cvf::Vec3d lineSegmentStart = lIt->first;
            cvf::Vec3d lineSegmentEnd   = lIt->second;
            cvf::Vec3d polygonEnd       = polygon.back();

            double lineSegmentLength = ( lineSegmentStart - lineSegmentEnd ).lengthSquared();
            if ( lineSegmentLength < tolerance * tolerance )
            {
                intersectionLineSegments.erase( lIt );
                isFound = true;
                break;
            }

            double lineSegmentStartDiff = ( lineSegmentStart - polygonEnd ).lengthSquared();
            if ( lineSegmentStartDiff < tolerance * tolerance )
            {
                polygon.push_back( lIt->second );
                intersectionLineSegments.erase( lIt );
                isFound = true;
                break;
            }

            double lineSegmentEndDiff = ( lineSegmentEnd - polygonEnd ).lengthSquared();
            if ( lineSegmentEndDiff < tolerance * tolerance )
            {
                polygon.push_back( lIt->first );
                intersectionLineSegments.erase( lIt );
                isFound = true;
                break;
            }
        }

        if ( isFound )
        {
            continue;
        }
        else
        {
            startNewPolygon = true;
        }
    }
}

//==================================================================================================
///
//==================================================================================================
void RigCellGeometryTools::findCellLocalXYZ( const std::array<cvf::Vec3d, 8>& hexCorners,
                                             cvf::Vec3d&                      localXdirection,
                                             cvf::Vec3d&                      localYdirection,
                                             cvf::Vec3d&                      localZdirection )
{
    cvf::ubyte                         faceVertexIndices[4];
    cvf::StructGridInterface::FaceEnum face;

    face = cvf::StructGridInterface::NEG_I;
    cvf::StructGridInterface::cellFaceVertexIndices( face, faceVertexIndices );
    cvf::Vec3d faceCenterNegI = RigGeometryTools::computeFaceCenter( hexCorners[faceVertexIndices[0]],
                                                                     hexCorners[faceVertexIndices[1]],
                                                                     hexCorners[faceVertexIndices[2]],
                                                                     hexCorners[faceVertexIndices[3]] );
    // TODO: Should we use face centroids instead of face centers?

    face = cvf::StructGridInterface::POS_I;
    cvf::StructGridInterface::cellFaceVertexIndices( face, faceVertexIndices );
    cvf::Vec3d faceCenterPosI = RigGeometryTools::computeFaceCenter( hexCorners[faceVertexIndices[0]],
                                                                     hexCorners[faceVertexIndices[1]],
                                                                     hexCorners[faceVertexIndices[2]],
                                                                     hexCorners[faceVertexIndices[3]] );

    face = cvf::StructGridInterface::NEG_J;
    cvf::StructGridInterface::cellFaceVertexIndices( face, faceVertexIndices );
    cvf::Vec3d faceCenterNegJ = RigGeometryTools::computeFaceCenter( hexCorners[faceVertexIndices[0]],
                                                                     hexCorners[faceVertexIndices[1]],
                                                                     hexCorners[faceVertexIndices[2]],
                                                                     hexCorners[faceVertexIndices[3]] );

    face = cvf::StructGridInterface::POS_J;
    cvf::StructGridInterface::cellFaceVertexIndices( face, faceVertexIndices );
    cvf::Vec3d faceCenterPosJ = RigGeometryTools::computeFaceCenter( hexCorners[faceVertexIndices[0]],
                                                                     hexCorners[faceVertexIndices[1]],
                                                                     hexCorners[faceVertexIndices[2]],
                                                                     hexCorners[faceVertexIndices[3]] );

    cvf::Vec3d faceCenterCenterVectorI = faceCenterPosI - faceCenterNegI;
    cvf::Vec3d faceCenterCenterVectorJ = faceCenterPosJ - faceCenterNegJ;

    localZdirection.cross( faceCenterCenterVectorI, faceCenterCenterVectorJ );
    localZdirection.normalize();

    cvf::Vec3d crossPoductJZ;
    crossPoductJZ.cross( faceCenterCenterVectorJ, localZdirection );
    localXdirection = faceCenterCenterVectorI + crossPoductJZ;
    localXdirection.normalize();

    cvf::Vec3d crossPoductIZ;
    crossPoductIZ.cross( faceCenterCenterVectorI, localZdirection );
    localYdirection = faceCenterCenterVectorJ - crossPoductIZ;
    localYdirection.normalize();

    // TODO: Check if we end up with 0-vectors, and handle this case...
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RigCellGeometryTools::polygonLengthInLocalXdirWeightedByArea( const std::vector<cvf::Vec3d>& polygonToCalcLengthOf )
{
    // Find bounding box
    cvf::BoundingBox polygonBBox;
    for ( cvf::Vec3d nodeCoord : polygonToCalcLengthOf )
        polygonBBox.add( nodeCoord );
    cvf::Vec3d bboxCorners[8];
    polygonBBox.cornerVertices( bboxCorners );

    // Split bounding box in multiple polygons (2D)
    int    resolutionOfLengthCalc = 20;
    double widthOfPolygon         = polygonBBox.extent().y() / resolutionOfLengthCalc;

    std::vector<double> areasOfPolygonContributions;
    std::vector<double> lengthOfPolygonContributions;

    cvf::Vec3d directionOfLength( 1, 0, 0 );

    for ( int i = 0; i < resolutionOfLengthCalc; i++ )
    {
        cvf::Vec3d pointOnLine1( bboxCorners[0].x(), bboxCorners[0].y() + i * widthOfPolygon, 0 );
        cvf::Vec3d pointOnLine2( bboxCorners[0].x(), bboxCorners[0].y() + ( i + 1 ) * widthOfPolygon, 0 );

        std::pair<cvf::Vec3d, cvf::Vec3d> line1 = getLineThroughBoundingBox( directionOfLength, polygonBBox, pointOnLine1 );
        std::pair<cvf::Vec3d, cvf::Vec3d> line2 = getLineThroughBoundingBox( directionOfLength, polygonBBox, pointOnLine2 );

        std::vector<cvf::Vec3d> polygon;
        polygon.push_back( line1.first );
        polygon.push_back( line1.second );
        polygon.push_back( line2.second );
        polygon.push_back( line2.first );

        // Use clipper to find overlap between bbpolygon and fracture
        std::vector<std::vector<cvf::Vec3d>> clippedPolygons = intersectionWithPolygon( polygonToCalcLengthOf, polygon );

        double     area       = 0;
        double     length     = 0;
        cvf::Vec3d areaVector = cvf::Vec3d::ZERO;

        // Calculate length (max-min) and area
        for ( std::vector<cvf::Vec3d> clippedPolygon : clippedPolygons )
        {
            areaVector = RigGeometryTools::polygonAreaNormal3D( clippedPolygon );
            area += areaVector.length();
            length += ( getLengthOfPolygonAlongLine( line1, clippedPolygon ) + getLengthOfPolygonAlongLine( line2, clippedPolygon ) ) / 2;
        }
        areasOfPolygonContributions.push_back( area );
        lengthOfPolygonContributions.push_back( length );
    }

    // Calculate area-weighted length average.
    double totalArea        = 0.0;
    double totalAreaXlength = 0.0;

    for ( size_t i = 0; i < areasOfPolygonContributions.size(); i++ )
    {
        totalArea += areasOfPolygonContributions[i];
        totalAreaXlength += ( areasOfPolygonContributions[i] * lengthOfPolygonContributions[i] );
    }

    double areaWeightedLength = totalAreaXlength / totalArea;
    return areaWeightedLength;
}

double clipperConversionFactor = 10000; // For transform to clipper int

Clipper2Lib::Point64 toClipperPoint( const cvf::Vec3d& cvfPoint )
{
    int64_t xInt = cvfPoint.x() * clipperConversionFactor;
    int64_t yInt = cvfPoint.y() * clipperConversionFactor;
    int64_t zInt = cvfPoint.z() * clipperConversionFactor;

    return Clipper2Lib::Point64( xInt, yInt, zInt );
}

cvf::Vec3d fromClipperPoint( const Clipper2Lib::Point64& clipPoint )
{
    double zDValue;

    if ( clipPoint.z == std::numeric_limits<int>::max() )
    {
        zDValue = HUGE_VAL;
    }
    else
    {
        zDValue = clipPoint.z;
    }

    return cvf::Vec3d( clipPoint.x, clipPoint.y, zDValue ) / clipperConversionFactor;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::vector<cvf::Vec3d>>
    RigCellGeometryTools::intersectionWithPolygons( const std::vector<cvf::Vec3d>&              polygon1,
                                                    const std::vector<std::vector<cvf::Vec3d>>& polygonToIntersectWith )
{
    std::vector<std::vector<cvf::Vec3d>> clippedPolygons;

    // Convert to clipper2 format
    Clipper2Lib::Paths64 subject, clip;

    {
        Clipper2Lib::Path64 polygon1path;
        for ( const cvf::Vec3d& v : polygon1 )
        {
            polygon1path.push_back( toClipperPoint( v ) );
        }
        subject.push_back( polygon1path );
    }

    for ( const auto& path : polygonToIntersectWith )
    {
        Clipper2Lib::Path64 polygon2path;
        for ( const auto& v : path )
        {
            polygon2path.push_back( toClipperPoint( v ) );
        }
        clip.push_back( polygon2path );
    }

    Clipper2Lib::Paths64 solution = Clipper2Lib::Intersect( subject, clip, Clipper2Lib::FillRule::EvenOdd );

    // Convert back to std::vector<std::vector<cvf::Vec3d> >
    for ( const Clipper2Lib::Path64& pathInSol : solution )
    {
        std::vector<cvf::Vec3d> clippedPolygon;
        for ( const Clipper2Lib::Point64& IntPosition : pathInSol )
        {
            clippedPolygon.push_back( fromClipperPoint( IntPosition ) );
        }
        clippedPolygons.push_back( clippedPolygon );
    }

    return clippedPolygons;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::vector<cvf::Vec3d>> RigCellGeometryTools::intersectionWithPolygon( const std::vector<cvf::Vec3d>& polygon1,
                                                                                    const std::vector<cvf::Vec3d>& polygon2 )
{
    return intersectionWithPolygons( polygon1, { polygon2 } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::vector<cvf::Vec3d>> RigCellGeometryTools::subtractPolygons( const std::vector<cvf::Vec3d>& sourcePolygon,
                                                                             const std::vector<std::vector<cvf::Vec3d>>& polygonsToSubtract )
{
    Clipper2Lib::Paths64 subject, clip;

    {
        // Convert to clipper2 format
        Clipper2Lib::Path64 polygon1path;
        for ( const auto& v : sourcePolygon )
        {
            polygon1path.push_back( toClipperPoint( v ) );
        }
        subject.push_back( polygon1path );
    }

    for ( const auto& path : polygonsToSubtract )
    {
        Clipper2Lib::Path64 polygon2path;
        for ( const auto& v : path )
        {
            polygon2path.push_back( toClipperPoint( v ) );
        }
        clip.push_back( polygon2path );
    }

    Clipper2Lib::Paths64 solution = Clipper2Lib::Difference( subject, clip, Clipper2Lib::FillRule::EvenOdd );

    std::vector<std::vector<cvf::Vec3d>> clippedPolygons;

    // Convert back to std::vector<std::vector<cvf::Vec3d> >
    for ( const Clipper2Lib::Path64& pathInSol : solution )
    {
        std::vector<cvf::Vec3d> clippedPolygon;
        for ( const Clipper2Lib::Point64& IntPosition : pathInSol )
        {
            clippedPolygon.push_back( fromClipperPoint( IntPosition ) );
        }

        clippedPolygons.push_back( clippedPolygon );
    }

    return clippedPolygons;
}

std::vector<std::vector<cvf::Vec3d>> RigCellGeometryTools::subtractPolygon( const std::vector<cvf::Vec3d>& sourcePolygon,
                                                                            const std::vector<cvf::Vec3d>& polygonToSubtract )
{
    return subtractPolygons( sourcePolygon, { polygonToSubtract } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void fillInterpolatedSubjectZ( const Clipper2Lib::Point64& e1bot,
                               const Clipper2Lib::Point64& e1top,
                               const Clipper2Lib::Point64& e2bot,
                               const Clipper2Lib::Point64& e2top,
                               Clipper2Lib::Point64&       pt )
{
    Clipper2Lib::Point64 ePLbot;
    Clipper2Lib::Point64 ePLtop;

    if ( e1top.z == std::numeric_limits<int>::max() )
    {
        ePLtop = e2top;
        ePLbot = e2bot;
    }
    else
    {
        ePLtop = e1top;
        ePLbot = e1bot;
    }

    double ePLXRange = ( ePLtop.x - ePLbot.x );
    double ePLYRange = ( ePLtop.y - ePLbot.y );

    double ePLLength = sqrt( ePLXRange * ePLXRange + ePLYRange * ePLYRange );

    if ( ePLLength <= 1 )
    {
        pt.z = ePLbot.z;
        return;
    }

    double ePLBotPtXRange = pt.x - ePLbot.x;
    double ePLBotPtYRange = pt.y - ePLbot.y;

    double ePLBotPtLength = sqrt( ePLBotPtXRange * ePLBotPtXRange + ePLBotPtYRange * ePLBotPtYRange );

    double fraction = ePLBotPtLength / ePLLength;

    pt.z = std::nearbyint( ePLbot.z + fraction * ( ePLtop.z - ePLbot.z ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void fillUndefinedZ( const Clipper2Lib::Point64& e1bot,
                     const Clipper2Lib::Point64& e1top,
                     const Clipper2Lib::Point64& e2bot,
                     const Clipper2Lib::Point64& e2top,
                     Clipper2Lib::Point64&       pt )
{
    pt.z = std::numeric_limits<int>::max();
}

//--------------------------------------------------------------------------------------------------
/// Assumes x.y plane polygon. Polyline might have a Z, and the returned Z is the polyline Z, interpolated if it is
/// clipped.
//--------------------------------------------------------------------------------------------------
std::vector<std::vector<cvf::Vec3d>> RigCellGeometryTools::clipPolylineByPolygon( const std::vector<cvf::Vec3d>& polyLine,
                                                                                  const std::vector<cvf::Vec3d>& polygon,
                                                                                  ZInterpolationType             interpolType )
{
    std::vector<std::vector<cvf::Vec3d>> clippedPolyline;

    // Adjusting polygon to avoid clipper issue with interpolating z-values when lines crosses though polygon vertecies
    std::vector<cvf::Vec3d> adjustedPolygon = ajustPolygonToAvoidIntersectionsAtVertex( polyLine, polygon );

    // Convert to clipper2 format
    Clipper2Lib::Paths64 subject, clip;

    Clipper2Lib::Path64 polyLinePath;
    for ( const cvf::Vec3d& v : polyLine )
    {
        polyLinePath.push_back( toClipperPoint( v ) );
    }
    subject.push_back( polyLinePath );

    Clipper2Lib::Path64 polygonPath;
    for ( const cvf::Vec3d& v : adjustedPolygon )
    {
        Clipper2Lib::Point64 intp = toClipperPoint( v );
        intp.z                    = std::numeric_limits<int>::max();
        polygonPath.push_back( intp );
    }
    clip.push_back( polygonPath );

    Clipper2Lib::Clipper64 clpr;
    if ( interpolType == INTERPOLATE_LINE_Z )
    {
        clpr.SetZCallback( &fillInterpolatedSubjectZ );
    }
    else if ( interpolType == USE_HUGEVAL )
    {
        clpr.SetZCallback( &fillUndefinedZ );
    }

    // We only expect open paths from this method (unless the polyline is self intersecting, a condition we do not handle)
    clpr.AddOpenSubject( subject );
    clpr.AddClip( clip );

    Clipper2Lib::Paths64 closedPaths;
    Clipper2Lib::Paths64 openPaths;
    clpr.Execute( Clipper2Lib::ClipType::Intersection, Clipper2Lib::FillRule::EvenOdd, closedPaths, openPaths );

    // Convert back to std::vector<std::vector<cvf::Vec3d> >
    for ( const Clipper2Lib::Path64& pathInSol : openPaths )
    {
        std::vector<cvf::Vec3d> clippedPolygon;
        for ( const Clipper2Lib::Point64& IntPosition : pathInSol )
        {
            clippedPolygon.push_back( fromClipperPoint( IntPosition ) );
        }
        clippedPolyline.push_back( clippedPolygon );
    }

    return clippedPolyline;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<cvf::Vec3d, cvf::Vec3d> RigCellGeometryTools::getLineThroughBoundingBox( const cvf::Vec3d&       lineDirection,
                                                                                   const cvf::BoundingBox& polygonBBox,
                                                                                   const cvf::Vec3d&       pointOnLine )
{
    cvf::Vec3d bboxCorners[8];
    polygonBBox.cornerVertices( bboxCorners );

    cvf::Vec3d startPoint = pointOnLine;
    cvf::Vec3d endPoint   = pointOnLine;
    cvf::Vec3d lineDir    = lineDirection;

    // To avoid doing many iterations in loops below linedirection should be quite large.
    lineDir.normalize();
    lineDir = lineDir * polygonBBox.extent().length() / 5;

    // Extend line in positive direction
    while ( polygonBBox.contains( startPoint ) )
    {
        startPoint = startPoint + lineDir;
    }
    // Extend line in negative direction
    while ( polygonBBox.contains( endPoint ) )
    {
        endPoint = endPoint - lineDir;
    }

    std::pair<cvf::Vec3d, cvf::Vec3d> line;
    line = { startPoint, endPoint };
    return line;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RigCellGeometryTools::getLengthOfPolygonAlongLine( const std::pair<cvf::Vec3d, cvf::Vec3d>& line, const std::vector<cvf::Vec3d>& polygon )
{
    cvf::BoundingBox lineBoundingBox;

    for ( const cvf::Vec3d& polygonPoint : polygon )
    {
        cvf::Vec3d pointOnLine = RigGeometryTools::projectPointOnLine( line.first, line.second, polygonPoint );
        lineBoundingBox.add( pointOnLine );
    }

    double length = lineBoundingBox.extent().length();

    return length;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<cvf::Vec3d> RigCellGeometryTools::unionOfPolygons( const std::vector<std::vector<cvf::Vec3d>>& polygons )
{
    // Convert to clipper2 format
    Clipper2Lib::Paths64 subject;
    for ( const std::vector<cvf::Vec3d>& polygon : polygons )
    {
        Clipper2Lib::Path64 polygonPath;
        for ( const cvf::Vec3d& pp : polygon )
        {
            polygonPath.push_back( toClipperPoint( pp ) );
        }
        subject.push_back( polygonPath );
    }

    Clipper2Lib::Paths64 solution = Clipper2Lib::Union( subject, Clipper2Lib::FillRule::EvenOdd );

    // Convert back to std::vector<cvf::Vec3d>
    std::vector<cvf::Vec3d> unionPolygon;
    for ( const Clipper2Lib::Path64& pathInSol : solution )
    {
        for ( const Clipper2Lib::Point64& IntPosition : pathInSol )
        {
            unionPolygon.push_back( fromClipperPoint( IntPosition ) );
        }
    }

    return unionPolygon;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<cvf::Vec3d> RigCellGeometryTools::ajustPolygonToAvoidIntersectionsAtVertex( const std::vector<cvf::Vec3d>& polyLine,
                                                                                        const std::vector<cvf::Vec3d>& polygon )
{
    std::vector<cvf::Vec3d> adjustedPolygon;

    double threshold = ( 1.0 / 10000.0 ) * 5; // 5 times polygonScaleFactor for converting to int for clipper

    for ( cvf::Vec3d polygonPoint : polygon )
    {
        for ( size_t i = 0; i < polyLine.size() - 1; i++ )
        {
            cvf::Vec3d linePoint1( polyLine[i].x(), polyLine[i].y(), 0.0 );
            cvf::Vec3d linePoint2( polyLine[i + 1].x(), polyLine[i + 1].y(), 0.0 );

            double pointDistanceFromLine = RigGeometryTools::linePointSquareDist( linePoint1, linePoint2, polygonPoint );
            if ( pointDistanceFromLine < threshold )
            {
                // calculate new polygonPoint
                cvf::Vec3d directionOfLineSegment = linePoint2 - linePoint1;
                // finding normal to the direction of the line segment in the XY plane (z=0)
                cvf::Vec3d normalToLine( -directionOfLineSegment.y(), directionOfLineSegment.x(), 0.0 );
                normalToLine.normalize();
                polygonPoint = polygonPoint + normalToLine * 0.005;
            }
        }
        adjustedPolygon.push_back( polygonPoint );
    }

    return adjustedPolygon;
}

//--------------------------------------------------------------------------------------------------
///  tests if a point is Left|On|Right of an infinite line.
///    Input:  three points P1, P2, and P3
///    Return: >0 for P3 left of the line through P1 and P2
///            =0 for P3  on the line
///            <0 for P3  right of the line
///   ref. http://geomalgorithms.com/a01-_area.html
//--------------------------------------------------------------------------------------------------
inline double RigCellGeometryTools::isLeftOfLine2D( const cvf::Vec3d& point1, const cvf::Vec3d& point2, const cvf::Vec3d& point3 )
{
    return ( ( point2.x() - point1.x() ) * ( point3.y() - point1.y() ) - ( point3.x() - point1.x() ) * ( point2.y() - point1.y() ) );
}

//--------------------------------------------------------------------------------------------------
/// winding number test for a point in a polygon
/// Operates only in the XY plane
///      Input:   point = the point to test,
///               polygon[] = vertex points of a closed polygon of size n, where polygon[n-1]=polygon[0]
///
///      Return:  true if inside, false if outside)
/// ref. http://geomalgorithms.com/a03-_inclusion.html
//--------------------------------------------------------------------------------------------------
bool RigCellGeometryTools::pointInsidePolygon2D( const cvf::Vec3d point, const std::vector<cvf::Vec3d>& polygon )
{
    // Copyright 2000 softSurfer, 2012 Dan Sunday
    // This code may be freely used and modified for any purpose
    // providing that this copyright notice is included with it.
    // SoftSurfer makes no warranty for this code, and cannot be held
    // liable for any real or imagined damage resulting from its use.
    // Users of this code must verify correctness for their application

    int wn = 0; // the  winding number counter

    size_t N = polygon.size() - 1;

    // loop through all edges of the polygon
    for ( size_t i = 0; i < N; i++ )
    { // edge from V[i] to  V[i+1]
        if ( polygon[i].y() <= point.y() )
        { // start y <= P.y
            if ( polygon[i + 1].y() > point.y() ) // an upward crossing
                if ( isLeftOfLine2D( polygon[i], polygon[i + 1], point ) > 0 ) // P left of  edge
                    ++wn; // have  a valid up intersect
        }
        else
        { // start y > P.y
            if ( polygon[i + 1].y() <= point.y() ) // a downward crossing
                if ( isLeftOfLine2D( polygon[i], polygon[i + 1], point ) < 0 ) // P right of  edge
                    --wn; // have  a valid down intersect
        }
    }
    return wn != 0;
}

//--------------------------------------------------------------------------------------------------
/// Returns the intersection of line 1 (a1 to b1) and line 2 (a2 to b2).
/// - operates only in the XY plane
/// - returns true and the x,y intersection if the lines intersect
/// - returns false if they do not intersect
/// ref. http://www.paulbourke.net/geometry/pointlineplane/pdb.c
//--------------------------------------------------------------------------------------------------
std::pair<bool, cvf::Vec2d>
    RigCellGeometryTools::lineLineIntersection2D( const cvf::Vec3d a1, const cvf::Vec3d b1, const cvf::Vec3d a2, const cvf::Vec3d b2 )
{
    constexpr double EPS = 0.000001;
    double           mua, mub;
    double           denom, numera, numerb;
    const double     x1 = a1.x(), x2 = b1.x();
    const double     x3 = a2.x(), x4 = b2.x();
    const double     y1 = a1.y(), y2 = b1.y();
    const double     y3 = a2.y(), y4 = b2.y();

    denom  = ( y4 - y3 ) * ( x2 - x1 ) - ( x4 - x3 ) * ( y2 - y1 );
    numera = ( x4 - x3 ) * ( y1 - y3 ) - ( y4 - y3 ) * ( x1 - x3 );
    numerb = ( x2 - x1 ) * ( y1 - y3 ) - ( y2 - y1 ) * ( x1 - x3 );

    // Are the lines coincident?
    if ( ( std::abs( numera ) < EPS ) && ( std::abs( numerb ) < EPS ) && ( std::abs( denom ) < EPS ) )
    {
        return std::make_pair( true, cvf::Vec2d( ( x1 + x2 ) / 2, ( y1 + y2 ) / 2 ) );
    }

    // Are the lines parallel?
    if ( std::abs( denom ) < EPS )
    {
        return std::make_pair( false, cvf::Vec2d() );
    }

    // Is the intersection along the segments?
    mua = numera / denom;
    mub = numerb / denom;
    if ( mua < 0 || mua > 1 || mub < 0 || mub > 1 )
    {
        return std::make_pair( false, cvf::Vec2d() );
    }

    return std::make_pair( true, cvf::Vec2d( x1 + mua * ( x2 - x1 ), y1 + mua * ( y2 - y1 ) ) );
}

//--------------------------------------------------------------------------------------------------
///
/// Returns true if the line from a1 to b1 intersects the line from a2 to b2
/// Operates only in the XY plane
///
//--------------------------------------------------------------------------------------------------
bool RigCellGeometryTools::lineIntersectsLine2D( const cvf::Vec3d a1, const cvf::Vec3d b1, const cvf::Vec3d a2, const cvf::Vec3d b2 )
{
    return lineLineIntersection2D( a1, b1, a2, b2 ).first;
}

//--------------------------------------------------------------------------------------------------
///
/// Returns true if the line from a to b intersects the closed, simple polygon defined by the corner
/// points in the input polygon vector, otherwise false
/// Operates only in the XY plane
///
//--------------------------------------------------------------------------------------------------
bool RigCellGeometryTools::lineIntersectsPolygon2D( const cvf::Vec3d a, const cvf::Vec3d b, const std::vector<cvf::Vec3d>& polygon )
{
    int nPolyLines = (int)polygon.size();

    for ( int i = 1; i < nPolyLines; i++ )
    {
        if ( lineIntersectsLine2D( a, b, polygon[i - 1], polygon[i] ) ) return true;
    }

    return lineIntersectsLine2D( a, b, polygon[nPolyLines - 1], polygon[0] );
}

//--------------------------------------------------------------------------------------------------
///
/// Returns true if the polyline intersects the simple polygon defined by the NEGK face corners of the input cell
/// Operates only in the XY plane
///
//--------------------------------------------------------------------------------------------------
bool RigCellGeometryTools::polylineIntersectsCellNegK2D( const std::vector<cvf::Vec3d>& polyline, const std::array<cvf::Vec3d, 8>& cellCorners )
{
    const int nPoints  = (int)polyline.size();
    const int nCorners = 4;

    for ( int i = 1; i < nPoints; i++ )
    {
        for ( int j = 1; j < nCorners; j++ )
        {
            if ( lineIntersectsLine2D( polyline[i - 1], polyline[i], cellCorners[j - 1], cellCorners[j] ) ) return true;
        }
        if ( lineIntersectsLine2D( polyline[i - 1], polyline[i], cellCorners[nCorners - 1], cellCorners[0] ) ) return true;
    }

    return false;
}

//--------------------------------------------------------------------------------------------------
/// Returns true if the point in the XY plane is inside the given cell corners. Just the top (neg k) face is checked.
//--------------------------------------------------------------------------------------------------
bool RigCellGeometryTools::pointInsideCellNegK2D( const cvf::Vec3d& point, const std::array<cvf::Vec3d, 8>& cellCorners )
{
    std::vector<cvf::Vec3d> polygon;

    const auto& negK = cvf::StructGridInterface::cellFaceVertexIndices( cvf::StructGridInterface::NEG_K );
    for ( auto i : negK )
    {
        polygon.push_back( cellCorners[i] );
    }
    polygon.push_back( cellCorners[negK.front()] );

    return RigCellGeometryTools::pointInsidePolygon2D( point, polygon );
}

//--------------------------------------------------------------------------------------------------
/// Returns the angle between the line segments p2->p1 and p2->p3. If ignoreZ is true, the
/// Z component is ignored in the calculation. Angle returned is in degrees.
//--------------------------------------------------------------------------------------------------
double RigCellGeometryTools::lineAngle( const cvf::Vec3d& p1, const cvf::Vec3d& p2, const cvf::Vec3d& p3, bool ignoreZ )
{
    // define lines
    cvf::Vec3d v1 = p1 - p2;
    cvf::Vec3d v2 = p3 - p2;

    if ( ignoreZ )
    {
        v1.z() = 0;
        v2.z() = 0;
    }

    double dotProduct     = v1.dot( v2 );
    double lengthsProduct = v1.length() * v2.length();

    // Avoid division by zero
    if ( lengthsProduct == 0 ) return 0.0;

    double cosAngle = dotProduct / lengthsProduct;
    cosAngle        = std::clamp( cosAngle, -1.0, 1.0 ); // Clamp to avoid numerical issues

    // Return angle in degrees
    return std::acos( cosAngle ) * 180.0 / M_PI;
}

//--------------------------------------------------------------------------------------------------
/// Returns the minimum and maximum angle for the face defined by the 4 input points. If ignoreZ is true,
/// Z component is ignored in the calculation. Angles returned are in degrees.
//--------------------------------------------------------------------------------------------------
std::pair<double, double> RigCellGeometryTools::minMaxFaceAngles( const std::array<cvf::Vec3d, 4>& hexCorners, bool ignoreZ )
{
    std::vector<double> angles;
    for ( size_t i = 0; i < 4; ++i )
    {
        const cvf::Vec3d& p1    = hexCorners[i];
        const cvf::Vec3d& p2    = hexCorners[( i + 1 ) % 4];
        const cvf::Vec3d& p3    = hexCorners[( i + 2 ) % 4];
        double            angle = lineAngle( p1, p2, p3, ignoreZ );
        angles.push_back( angle );
    }
    auto [minAngleIt, maxAngleIt] = std::minmax_element( angles.begin(), angles.end() );
    return { *minAngleIt, *maxAngleIt };
}

//--------------------------------------------------------------------------------------------------
// Returns the angle between the pillar vector from p1 to p2 and the vertical axis (z-axis). Angle returned is in degrees.
//--------------------------------------------------------------------------------------------------
double RigCellGeometryTools::pillarAngle( const cvf::Vec3d& p1, const cvf::Vec3d& p2 )
{
    auto v1        = p1 - p2; // handle resinsight z convention
    auto magnitude = v1.length();
    if ( magnitude == 0 ) return 0.0; // Avoid division by zero

    return std::acos( std::clamp( v1.z() / magnitude, -1.0, 1.0 ) ) * 180.0 / M_PI; // Angle in degrees
}