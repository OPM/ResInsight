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

#include "RiaSimWellInfo.h"

#include "RifReaderMockModel.h"

#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "Well/RigSimWellData.h"

#include "RimEclipseResultCase.h"

#include <memory>

namespace
{
// The mock reader creates a single producer named "Well 0" with connections in the main grid
class SimWellFixture
{
public:
    SimWellFixture()
        : m_resultCase( new RimEclipseResultCase )
    {
        m_caseData = new RigEclipseCaseData( m_resultCase.get() );

        cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
        mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
        mockReader->setCellCounts( cvf::Vec3st( 3, 4, 5 ) );
        mockReader->setResultInfo( 0, 2 );
        mockReader->open( "", m_caseData.p() );
        m_caseData->mainGrid()->computeCachedData();
    }

    const RigEclipseCaseData& caseData() const { return *m_caseData; }

private:
    std::unique_ptr<RimEclipseResultCase> m_resultCase;
    cvf::ref<RigEclipseCaseData>          m_caseData;
};
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaSimWellInfo, FindsWellsByName )
{
    SimWellFixture fixture;

    const std::vector<QString> names = RiaSimWellInfo::wellNames( fixture.caseData() );
    ASSERT_EQ( 1u, names.size() );
    EXPECT_EQ( "Well 0", names[0].toStdString() );

    EXPECT_TRUE( RiaSimWellInfo::findWell( fixture.caseData(), "Well 0" ).notNull() );
    EXPECT_TRUE( RiaSimWellInfo::findWell( fixture.caseData(), "No such well" ).isNull() );
}

//--------------------------------------------------------------------------------------------------
/// Time steps without well data are reported as NotDefined and closed, and have no cells
//--------------------------------------------------------------------------------------------------
TEST( RiaSimWellInfo, ReportsStatusAndCellsPerTimeStep )
{
    SimWellFixture fixture;

    const auto well = RiaSimWellInfo::findWell( fixture.caseData(), "Well 0" );
    ASSERT_TRUE( well.notNull() );

    const RiaSimWellStatus status = RiaSimWellInfo::status( *well, 0 );
    EXPECT_EQ( "Producer", status.type.toStdString() );
    EXPECT_TRUE( status.isOpen );

    const auto cells = RiaSimWellInfo::cells( fixture.caseData(), *well, 0 );
    ASSERT_FALSE( cells.empty() );
    EXPECT_EQ( 1u, cells.front().i );
    for ( const RiaSimWellCell& cell : cells )
    {
        EXPECT_EQ( 0u, cell.gridIndex );
    }

    const RiaSimWellStatus missing = RiaSimWellInfo::status( *well, 99 );
    EXPECT_EQ( "NotDefined", missing.type.toStdString() );
    EXPECT_FALSE( missing.isOpen );
    EXPECT_TRUE( RiaSimWellInfo::cells( fixture.caseData(), *well, 99 ).empty() );
}
