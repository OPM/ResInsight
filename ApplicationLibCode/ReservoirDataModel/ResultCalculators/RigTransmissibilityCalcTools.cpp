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

#include "RigTransmissibilityCalcTools.h"

#include "RiaDefines.h"
#include "RiaResultNames.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigCell.h"
#include "RigEclipseResultAddress.h"
#include "RigGeometryTools.h"
#include "RigTypeSafeIndex.h"

#include "cafAssert.h"

#include "cvfMath.h"

#include <algorithm>
#include <cmath>
#include <vector>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::array<QString, RigTransmissibilityCalcTools::COMPONENT_COUNT> RigTransmissibilityCalcTools::transmissibilityNames()
{
    return { "TRANX", "TRANY", "TRANZ" };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::array<QString, RigTransmissibilityCalcTools::COMPONENT_COUNT> RigTransmissibilityCalcTools::permeabilityNames()
{
    return { "PERMX", "PERMY", "PERMZ" };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::array<QString, RigTransmissibilityCalcTools::COMPONENT_COUNT> RigTransmissibilityCalcTools::riTransmissibilityNames()
{
    return { RiaResultNames::riTranXResultName(), RiaResultNames::riTranYResultName(), RiaResultNames::riTranZResultName() };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::array<QString, RigTransmissibilityCalcTools::COMPONENT_COUNT> RigTransmissibilityCalcTools::riMultiplierNames()
{
    return { RiaResultNames::riMultXResultName(), RiaResultNames::riMultYResultName(), RiaResultNames::riMultZResultName() };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::array<QString, RigTransmissibilityCalcTools::COMPONENT_COUNT> RigTransmissibilityCalcTools::riAreaNormalizedTransmissibilityNames()
{
    return { RiaResultNames::riAreaNormTranXResultName(),
             RiaResultNames::riAreaNormTranYResultName(),
             RiaResultNames::riAreaNormTranZResultName() };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::StructGridInterface::FaceType RigTransmissibilityCalcTools::positiveFace( size_t componentIndex )
{
    if ( componentIndex == 0 ) return cvf::StructGridInterface::POS_I;
    if ( componentIndex == 1 ) return cvf::StructGridInterface::POS_J;
    if ( componentIndex == 2 ) return cvf::StructGridInterface::POS_K;

    return cvf::StructGridInterface::NO_FACE;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigTransmissibilityCalcTools::componentIndex( const std::array<QString, COMPONENT_COUNT>& names, const QString& name )
{
    return static_cast<size_t>( std::distance( names.begin(), std::find( names.begin(), names.end(), name ) ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultAddress RigTransmissibilityCalcTools::staticAddress( const QString& resultName )
{
    return RigEclipseResultAddress( RiaDefines::ResultCatType::STATIC_NATIVE, resultName );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RigTransmissibilityCalcTools::hasCompleteTransmissibilityResults( const RigCaseCellResultsData& resultsData )
{
    const auto names = transmissibilityNames();

    return std::all_of( names.begin(),
                        names.end(),
                        [&resultsData]( const QString& name ) { return resultsData.hasResultEntry( staticAddress( name ) ); } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigTransmissibilityCalcTools::clearResultsComputedFromFaults( RigCaseCellResultsData& resultsData )
{
    for ( const auto& names : { riTransmissibilityNames(), riMultiplierNames(), riAreaNormalizedTransmissibilityNames() } )
    {
        for ( const QString& name : names )
        {
            const RigEclipseResultAddress address = staticAddress( name );

            // Results read from file are not computed from the faults
            if ( resultsData.hasResultEntry( address ) && resultsData.mustBeCalculated( address ) )
                resultsData.clearScalarResult( address );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigTransmissibilityCalcTools::calculateConnectionGeometry( const RigCell&                     c1,
                                                                const RigCell&                     c2,
                                                                std::span<const cvf::Vec3d>        nodes,
                                                                cvf::StructGridInterface::FaceType faceId,
                                                                cvf::Vec3d*                        faceAreaVec )
{
    CAF_ASSERT( faceAreaVec );

    *faceAreaVec = cvf::Vec3d::ZERO;

    std::vector<size_t>     polygon;
    std::vector<cvf::Vec3d> intersections;
    std::array<size_t, 4>   face1;
    std::array<size_t, 4>   face2;
    c1.faceIndices( faceId, &face1 );
    c2.faceIndices( cvf::StructGridInterface::oppositeFace( faceId ), &face2 );

    bool foundOverlap = RigGeometryTools::calculateOverlapPolygonOfTwoQuads( polygon,
                                                                             intersections,
                                                                             (EdgeIntersectStorage<size_t>*)nullptr,
                                                                             cvf::wrapArrayConst( nodes.data(), nodes.size() ),
                                                                             face1.data(),
                                                                             face2.data(),
                                                                             1e-6 );

    if ( foundOverlap )
    {
        std::vector<cvf::Vec3d> realPolygon;

        for ( size_t pIdx = 0; pIdx < polygon.size(); ++pIdx )
        {
            if ( polygon[pIdx] < nodes.size() )
                realPolygon.push_back( nodes[polygon[pIdx]] );
            else
                realPolygon.push_back( intersections[polygon[pIdx] - nodes.size()] );
        }

        // Polygon area vector

        *faceAreaVec = RigGeometryTools::polygonAreaNormal3D( realPolygon );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RigTransmissibilityCalcTools::halfCellTransmissibility( double perm, double ntg, const cvf::Vec3d& centerToFace, const cvf::Vec3d& faceAreaVec )
{
    return perm * ntg * ( faceAreaVec * centerToFace ) / ( centerToFace * centerToFace );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RigTransmissibilityCalcTools::newtran( double cdarchy, double mult, double halfCellTrans, double neighborHalfCellTrans )
{
    if ( cvf::Math::abs( halfCellTrans ) < 1e-15 || cvf::Math::abs( neighborHalfCellTrans ) < 1e-15 )
    {
        return 0.0;
    }

    double result = cdarchy * mult / ( ( 1 / halfCellTrans ) + ( 1 / neighborHalfCellTrans ) );
    CAF_ASSERT( result == result );
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RigTransmissibilityCalcTools::riMult( double transResults, double riTransResults )
{
    if ( transResults == HUGE_VAL || riTransResults == HUGE_VAL ) return HUGE_VAL;

    const double epsilon = 1e-9;

    if ( cvf::Math::abs( riTransResults ) < epsilon )
    {
        if ( cvf::Math::abs( transResults ) < epsilon )
        {
            return 0.0;
        }

        return HUGE_VAL;
    }

    double result = transResults / riTransResults;

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigTransmissibilityCalcTools::directReservoirCellIndex( const RigActiveCellInfo* activeCellinfo, size_t reservoirCellIndex )
{
    return reservoirCellIndex;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RigTransmissibilityCalcTools::reservoirActiveCellIndex( const RigActiveCellInfo* activeCellinfo, size_t reservoirCellIndex )
{
    return activeCellinfo->cellResultIndex( ReservoirCellIndex( reservoirCellIndex ) ).value();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigTransmissibilityCalcTools::ResultIndexFunction RigTransmissibilityCalcTools::resultIndexFunction( bool isUsingGlobalActiveIndex )
{
    return isUsingGlobalActiveIndex ? &reservoirActiveCellIndex : &directReservoirCellIndex;
}
