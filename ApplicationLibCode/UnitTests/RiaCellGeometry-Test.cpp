/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026 Equinor ASA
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

#include "RiaCellGeometry.h"

#include "RifReaderMockModel.h"

#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"

#include "RimEclipseResultCase.h"

#include "cvfStructGrid.h"

#include <memory>

namespace
{
class CellGeometryFixture
{
public:
    CellGeometryFixture()
        : m_resultCase( new RimEclipseResultCase )
    {
        m_caseData = new RigEclipseCaseData( m_resultCase.get() );

        cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
        mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
        mockReader->setCellCounts( cvf::Vec3st( 2, 3, 4 ) );
        mockReader->setResultInfo( 0, 0 );
        mockReader->enableWellData( false );
        mockReader->open( "", m_caseData.p() );
        m_caseData->mainGrid()->computeCachedData();
    }

    RigEclipseCaseData* caseData() { return m_caseData.p(); }

private:
    std::unique_ptr<RimEclipseResultCase> m_resultCase;
    cvf::ref<RigEclipseCaseData>          m_caseData;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// Depth is flipped to positive, and the simulator order is a permutation of the geometry order
//--------------------------------------------------------------------------------------------------
TEST( RiaCellGeometry, FlipsDepthAndMapsCornerOrder )
{
    CellGeometryFixture fixture;
    const RigMainGrid*  grid = fixture.caseData()->mainGrid();

    const size_t cellIndex = 5;

    const cvf::Vec3d internalCenter = grid->cell( cellIndex ).center();
    const cvf::Vec3d center         = RiaCellGeometry::center( *grid, cellIndex );
    EXPECT_DOUBLE_EQ( internalCenter.x(), center.x() );
    EXPECT_DOUBLE_EQ( internalCenter.y(), center.y() );
    EXPECT_DOUBLE_EQ( -internalCenter.z(), center.z() );

    const auto internalCorners  = grid->cellCornerVertices( cellIndex );
    const auto geometryCorners  = RiaCellGeometry::corners( *grid, cellIndex );
    const auto simulatorCorners = RiaCellGeometry::corners( *grid, cellIndex, RiaCellGeometry::CornerOrder::ReservoirSimulator );

    for ( size_t i = 0; i < 8; i++ )
    {
        const size_t mapped = cvf::StructGridInterface::reservoirSimulatorCornerIndexMapping()[i];

        EXPECT_DOUBLE_EQ( internalCorners[i].x(), geometryCorners[i].x() );
        EXPECT_DOUBLE_EQ( -internalCorners[i].z(), geometryCorners[i].z() );

        EXPECT_DOUBLE_EQ( internalCorners[mapped].y(), simulatorCorners[i].y() );
        EXPECT_DOUBLE_EQ( -internalCorners[mapped].z(), simulatorCorners[i].z() );
    }
}
