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

#include "RiaNNCTools.h"

#include "RifReaderMockModel.h"

#include "RigEclipseCaseData.h"
#include "RigMainGrid.h"
#include "RigNNCData.h"
#include "RigNncConnection.h"

#include "RimEclipseResultCase.h"

#include <cmath>
#include <memory>

namespace
{
class NncFixture
{
public:
    NncFixture()
        : m_resultCase( new RimEclipseResultCase )
    {
        m_caseData = new RigEclipseCaseData( m_resultCase.get() );

        cvf::ref<RifReaderMockModel> mockReader = new RifReaderMockModel;
        mockReader->setWorldCoordinates( cvf::Vec3d( 0, 0, 0 ), cvf::Vec3d( 100, 100, 100 ) );
        mockReader->setCellCounts( cvf::Vec3st( 3, 4, 5 ) );
        mockReader->setResultInfo( 0, 2 );
        mockReader->enableWellData( false );
        mockReader->open( "", m_caseData.p() );
        m_caseData->mainGrid()->computeCachedData();
        m_resultCase->setReservoirData( m_caseData.p() );

        RigMainGrid* mainGrid = m_caseData->mainGrid();
        RigNNCData*  nncData  = mainGrid->nncData();

        // The mock reader already adds a few connections, so the added connection is the last one
        m_firstValueIndex = nncData->allConnections().size();

        const size_t cell1 = mainGrid->cellIndexFromIJK( 0, 1, 2 );
        const size_t cell2 = mainGrid->cellIndexFromIJK( 2, 3, 4 );
        nncData->allConnections().push_back( RigConnection( cell1, cell2, cvf::StructGridInterface::POS_I, {} ) );

        nncData->makeStaticConnectionScalarResult( "MYTRAN" ).assign( m_firstValueIndex + 1, 1.5 );
        nncData->makeDynamicConnectionScalarResult( "MYFLOW", 2 ) = { std::vector<double>( m_firstValueIndex + 1, 10.0 ),
                                                                      std::vector<double>( m_firstValueIndex + 1, 20.0 ) };
    }

    RigEclipseCaseData& caseData() { return *m_caseData; }
    RimEclipseCase&     eclipseCase() { return *m_resultCase; }
    size_t              addedConnectionIndex() const { return m_firstValueIndex; }

private:
    std::unique_ptr<RimEclipseResultCase> m_resultCase;
    cvf::ref<RigEclipseCaseData>          m_caseData;
    size_t                                m_firstValueIndex = 0;
};
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaNNCTools, ReportsConnectionsWithZeroBasedIjk )
{
    NncFixture fixture;
    EXPECT_TRUE( RiaNNCTools::hasConnectionData( &fixture.caseData() ) );
    EXPECT_FALSE( RiaNNCTools::hasConnectionData( nullptr ) );

    ASSERT_EQ( fixture.addedConnectionIndex() + 1, RiaNNCTools::connectionCount( fixture.caseData() ) );

    const RiaNNCConnection connection = RiaNNCTools::connection( fixture.caseData(), fixture.addedConnectionIndex() );
    EXPECT_EQ( 0u, connection.cell1.gridIndex );
    EXPECT_EQ( 0u, connection.cell1.i );
    EXPECT_EQ( 1u, connection.cell1.j );
    EXPECT_EQ( 2u, connection.cell1.k );
    EXPECT_EQ( 2u, connection.cell2.i );
    EXPECT_EQ( 3u, connection.cell2.j );
    EXPECT_EQ( 4u, connection.cell2.k );
}

//--------------------------------------------------------------------------------------------------
/// Time steps are added as needed and existing values are kept when the storage is requested again
//--------------------------------------------------------------------------------------------------
TEST( RiaNNCTools, GeneratedValuesForWritingGrowsTimeStepsAndKeepsValues )
{
    NncFixture fixture;

    const size_t connectionCount = RiaNNCTools::connectionCount( fixture.caseData() );

    std::vector<double>* step2 = RiaNNCTools::generatedValuesForWriting( fixture.caseData(), "NEWPROP", 2 );
    ASSERT_NE( nullptr, step2 );
    ASSERT_EQ( connectionCount, step2->size() );
    EXPECT_EQ( HUGE_VAL, step2->front() );

    step2->at( 0 ) = 42.0;

    const std::vector<double>* again = RiaNNCTools::generatedValuesForWriting( fixture.caseData(), "NEWPROP", 2 );
    EXPECT_DOUBLE_EQ( 42.0, again->at( 0 ) );

    // The skipped time steps exist as well
    const auto* step0 = RiaNNCTools::values( fixture.caseData(), RigNNCData::NNCResultType::NNC_GENERATED, "NEWPROP", 0 );
    ASSERT_NE( nullptr, step0 );
}

//--------------------------------------------------------------------------------------------------
/// Native properties must not be overwritten by generated values
//--------------------------------------------------------------------------------------------------
TEST( RiaNNCTools, RegisterGeneratedPropertyRejectsNativeNames )
{
    NncFixture fixture;

    RigNNCData* nncData = fixture.caseData().mainGrid()->nncData();
    nncData->makeStaticConnectionScalarResult( RiaDefines::propertyNameCombTrans() ).assign( fixture.addedConnectionIndex() + 1, 2.5 );

    const auto model = RiaDefines::PorosityModelType::MATRIX_MODEL;
    EXPECT_FALSE( RiaNNCTools::registerGeneratedProperty( fixture.eclipseCase(), model, RiaDefines::propertyNameCombTrans() ) );
    EXPECT_TRUE( RiaNNCTools::registerGeneratedProperty( fixture.eclipseCase(), model, "NEWPROP" ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiaNNCTools, ListsPropertiesAndValuesByType )
{
    NncFixture fixture;

    auto typeOf = [&]( const QString& name )
    {
        for ( const RiaNNCProperty& property : RiaNNCTools::properties( fixture.caseData() ) )
        {
            if ( property.name == name ) return static_cast<int>( property.type );
        }
        return -1;
    };
    // Names that are not native Eclipse keywords are reported as generated
    EXPECT_NE( -1, typeOf( "MYFLOW" ) );
    EXPECT_NE( -1, typeOf( "MYTRAN" ) );
    EXPECT_EQ( -1, typeOf( "None" ) );

    const size_t idx = fixture.addedConnectionIndex();

    const auto* staticValues = RiaNNCTools::values( fixture.caseData(), RigNNCData::NNCResultType::NNC_STATIC, "MYTRAN", 0 );
    ASSERT_NE( nullptr, staticValues );
    EXPECT_DOUBLE_EQ( 1.5, staticValues->at( idx ) );

    const auto* step1 = RiaNNCTools::values( fixture.caseData(), RigNNCData::NNCResultType::NNC_DYNAMIC, "MYFLOW", 1 );
    ASSERT_NE( nullptr, step1 );
    EXPECT_DOUBLE_EQ( 20.0, step1->at( idx ) );

    EXPECT_EQ( nullptr, RiaNNCTools::values( fixture.caseData(), RigNNCData::NNCResultType::NNC_DYNAMIC, "MYFLOW", 2 ) );
    EXPECT_EQ( nullptr, RiaNNCTools::values( fixture.caseData(), RigNNCData::NNCResultType::NNC_GENERATED, "None", 0 ) );

    const auto* allSteps = RiaNNCTools::dynamicValues( fixture.caseData(), "MYFLOW" );
    ASSERT_NE( nullptr, allSteps );
    EXPECT_EQ( 2u, allSteps->size() );
}
