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

#include "gtest/gtest.h"

#include "Surface/RigSurface.h"
#include "Well/RigGeoGuidedWellPlacementTools.h"
#include "Well/RigWellLogExtractor.h"

#include <set>

namespace
{
// Vertical ray through ten 10 m thick layers, from z = 0 down to z = -100. Cell index equals layer index.
std::vector<WellPathCellIntersectionInfo> layeredRay()
{
    std::vector<WellPathCellIntersectionInfo> intersections;
    for ( size_t k = 0; k < 10; ++k )
    {
        WellPathCellIntersectionInfo info{};
        info.globCellIndex = k;
        info.startPoint    = { 0.0, 0.0, -10.0 * k };
        info.endPoint      = { 0.0, 0.0, -10.0 * ( k + 1 ) };
        info.startMD       = 10.0 * k;
        info.endMD         = 10.0 * ( k + 1 );
        intersections.push_back( info );
    }
    return intersections;
}

// Plane z = z0 + slope * x covering [0, 100] x [0, 100]
cvf::ref<RigSurface> planeSurface( double z0, double slope = 0.0 )
{
    std::vector<cvf::Vec3d> vertices;
    for ( double y : { 0.0, 100.0 } )
    {
        for ( double x : { 0.0, 100.0 } )
        {
            vertices.push_back( { x, y, z0 + slope * x } );
        }
    }

    auto surface = cvf::make_ref<RigSurface>();
    surface->setTriangleData( { 0, 1, 3, 0, 3, 2 }, vertices );
    return surface;
}

std::function<bool( size_t )> includeCells( std::set<size_t> cells )
{
    return [cells]( size_t cellIndex ) { return cells.contains( cellIndex ); };
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, SingleZoneAndFraction )
{
    auto intervals = RigGeoGuidedWellPlacementTools::filterIntervals( layeredRay(), includeCells( { 2, 3, 4 } ) );
    ASSERT_EQ( 1u, intervals.size() );
    EXPECT_DOUBLE_EQ( -20.0, intervals[0].top );
    EXPECT_DOUBLE_EQ( -50.0, intervals[0].bottom );

    EXPECT_DOUBLE_EQ( -50.0, RigGeoGuidedWellPlacementTools::zAtFraction( intervals[0], 0.0 ) );
    EXPECT_DOUBLE_EQ( -35.0, RigGeoGuidedWellPlacementTools::zAtFraction( intervals[0], 0.5 ) );
    EXPECT_DOUBLE_EQ( -20.0, RigGeoGuidedWellPlacementTools::zAtFraction( intervals[0], 1.0 ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, DisjointZonesSelectClosest )
{
    auto intervals = RigGeoGuidedWellPlacementTools::filterIntervals( layeredRay(), includeCells( { 1, 2, 7 } ) );
    ASSERT_EQ( 2u, intervals.size() );
    EXPECT_DOUBLE_EQ( -10.0, intervals[0].top );
    EXPECT_DOUBLE_EQ( -30.0, intervals[0].bottom );
    EXPECT_DOUBLE_EQ( -70.0, intervals[1].top );
    EXPECT_DOUBLE_EQ( -80.0, intervals[1].bottom );

    // Inside a zone
    auto inside = RigGeoGuidedWellPlacementTools::closestInterval( intervals, -75.0 );
    ASSERT_TRUE( inside.has_value() );
    EXPECT_DOUBLE_EQ( -70.0, inside->top );

    // Between the zones, closer to the upper one
    auto between = RigGeoGuidedWellPlacementTools::closestInterval( intervals, -40.0 );
    ASSERT_TRUE( between.has_value() );
    EXPECT_DOUBLE_EQ( -10.0, between->top );

    // Below all zones
    auto below = RigGeoGuidedWellPlacementTools::closestInterval( intervals, -200.0 );
    ASSERT_TRUE( below.has_value() );
    EXPECT_DOUBLE_EQ( -80.0, below->bottom );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, GapAlongRaySplitsZone )
{
    // A gap in the grid between layer 2 and 3 splits otherwise consecutive filter cells
    auto intersections = layeredRay();
    for ( size_t k = 3; k < intersections.size(); ++k )
    {
        intersections[k].startMD += 5.0;
        intersections[k].endMD += 5.0;
    }

    auto intervals = RigGeoGuidedWellPlacementTools::filterIntervals( intersections, includeCells( { 2, 3 } ) );
    EXPECT_EQ( 2u, intervals.size() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, NoHit )
{
    auto intervals = RigGeoGuidedWellPlacementTools::filterIntervals( layeredRay(), includeCells( {} ) );
    EXPECT_TRUE( intervals.empty() );
    EXPECT_FALSE( RigGeoGuidedWellPlacementTools::closestInterval( intervals, -10.0 ).has_value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, ThinExcludedLayerSplitsZone )
{
    // Layer 3 is excluded and only 0.05 m thick, thinner than the gap tolerance
    std::vector<WellPathCellIntersectionInfo> intersections;
    double                                    z = 0.0;
    for ( size_t k = 0; k < 5; ++k )
    {
        const double thickness = k == 3 ? 0.05 : 10.0;

        WellPathCellIntersectionInfo info{};
        info.globCellIndex = k;
        info.startPoint    = { 0.0, 0.0, z };
        info.endPoint      = { 0.0, 0.0, z - thickness };
        info.startMD       = -z;
        info.endMD         = -z + thickness;
        intersections.push_back( info );
        z -= thickness;
    }

    auto intervals = RigGeoGuidedWellPlacementTools::filterIntervals( intersections, includeCells( { 1, 2, 4 } ) );
    ASSERT_EQ( 2u, intervals.size() );
    EXPECT_DOUBLE_EQ( -10.0, intervals[0].top );
    EXPECT_DOUBLE_EQ( -30.0, intervals[0].bottom );
    EXPECT_DOUBLE_EQ( -30.05, intervals[1].top );
    EXPECT_DOUBLE_EQ( -40.05, intervals[1].bottom );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, ZeroLengthExcludedIntersectionDoesNotSplitZone )
{
    // A pinched out cell between layer 2 and 3, excluded by the filter, gives a zero length intersection
    auto                         intersections = layeredRay();
    WellPathCellIntersectionInfo pinched{};
    pinched.globCellIndex = 100;
    pinched.startPoint    = { 0.0, 0.0, -30.0 };
    pinched.endPoint      = { 0.0, 0.0, -30.0 };
    pinched.startMD       = 30.0;
    pinched.endMD         = 30.0;
    intersections.insert( intersections.begin() + 3, pinched );

    auto intervals = RigGeoGuidedWellPlacementTools::filterIntervals( intersections, includeCells( { 2, 3 } ) );
    ASSERT_EQ( 1u, intervals.size() );
    EXPECT_DOUBLE_EQ( -20.0, intervals[0].top );
    EXPECT_DOUBLE_EQ( -40.0, intervals[0].bottom );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, SurfaceZ )
{
    auto surface = planeSurface( -1000.0, 0.5 );

    auto z = RigGeoGuidedWellPlacementTools::surfaceZ( surface.p(), { 20.0, 50.0 } );
    ASSERT_TRUE( z.has_value() );
    EXPECT_NEAR( -990.0, *z, 1e-9 );

    EXPECT_FALSE( RigGeoGuidedWellPlacementTools::surfaceZ( surface.p(), { 200.0, 50.0 } ).has_value() );
    EXPECT_FALSE( RigGeoGuidedWellPlacementTools::surfaceZ( nullptr, { 20.0, 50.0 } ).has_value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, AdjustedZBetweenSurfaces )
{
    auto top    = planeSurface( -1000.0 );
    auto bottom = planeSurface( -1100.0 );

    const cvf::Vec3d point( 30.0, 60.0, -500.0 );

    auto z = RigGeoGuidedWellPlacementTools::computeAdjustedZBetweenSurfaces( top.p(), bottom.p(), point, 0.25 );
    ASSERT_TRUE( z.has_value() );
    EXPECT_NEAR( -1075.0, z.value(), 1e-9 );

    // Swapped surfaces give the same zone
    auto swapped = RigGeoGuidedWellPlacementTools::computeAdjustedZBetweenSurfaces( bottom.p(), top.p(), point, 0.25 );
    ASSERT_TRUE( swapped.has_value() );
    EXPECT_NEAR( -1075.0, swapped.value(), 1e-9 );

    // Outside the surfaces
    EXPECT_FALSE( RigGeoGuidedWellPlacementTools::computeAdjustedZBetweenSurfaces( top.p(), bottom.p(), { 200.0, 50.0, -500.0 }, 0.5 ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RigGeoGuidedWellPlacementTools, AdjustedZFromSurfaceAndDepthOffset )
{
    auto surface = planeSurface( -1000.0 );

    const cvf::Vec3d point( 30.0, 60.0, -500.0 );

    // A positive depth offset is below the surface
    auto below = RigGeoGuidedWellPlacementTools::computeAdjustedZFromSurface( surface.p(), 200.0, point, 0.0 );
    ASSERT_TRUE( below.has_value() );
    EXPECT_NEAR( -1200.0, below.value(), 1e-9 );

    auto belowTop = RigGeoGuidedWellPlacementTools::computeAdjustedZFromSurface( surface.p(), 200.0, point, 1.0 );
    ASSERT_TRUE( belowTop.has_value() );
    EXPECT_NEAR( -1000.0, belowTop.value(), 1e-9 );

    // A negative depth offset is above the surface
    auto above = RigGeoGuidedWellPlacementTools::computeAdjustedZFromSurface( surface.p(), -200.0, point, 0.75 );
    ASSERT_TRUE( above.has_value() );
    EXPECT_NEAR( -850.0, above.value(), 1e-9 );

    EXPECT_FALSE( RigGeoGuidedWellPlacementTools::computeAdjustedZFromSurface( surface.p(), 200.0, { 200.0, 50.0, -500.0 }, 0.5 ) );
}
