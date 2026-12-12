#include "gtest/gtest.h"

#include "RiaPerformanceTestTools.h"

#include "RiuSummaryQuantityNameInfoProvider.h"
#include <chrono>
#include <iomanip>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiuSummaryQuantityNameInfoProvider, TestInit )
{
    {
        std::string s( "SRSFC" );
        auto        cat = RiuSummaryQuantityNameInfoProvider::instance()->identifyCategory( s );
        EXPECT_TRUE( cat == RifEclipseSummaryAddressDefines::SummaryCategory::SUMMARY_WELL_SEGMENT );

        auto longName = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s );
        EXPECT_TRUE( longName == "Reach brine concentration" );
    }

    {
        std::string s( "SRSFC" );
        auto        test = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s );

        EXPECT_TRUE( test == "Reach brine concentration" );
    }

    {
        std::string s( "does not exist" );
        auto        cat = RiuSummaryQuantityNameInfoProvider::instance()->identifyCategory( s );
        EXPECT_TRUE( cat == RifEclipseSummaryAddressDefines::SummaryCategory::SUMMARY_INVALID );

        auto longName = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s );

        EXPECT_TRUE( longName.empty() );
    }

    {
        std::string s( "does not exist" );
        auto        test = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s );

        EXPECT_TRUE( test.empty() );
    }

    {
        std::string s( "does not exist" );
        auto        test = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s, true );

        EXPECT_TRUE( test == s );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiuSummaryQuantityNameInfoProvider, TestCustomNaming )
{
    {
        std::string s( "SRSFCABC" );
        auto        cat = RiuSummaryQuantityNameInfoProvider::instance()->identifyCategory( s );
        EXPECT_TRUE( cat == RifEclipseSummaryAddressDefines::SummaryCategory::SUMMARY_WELL_SEGMENT );

        auto longName = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s );
        EXPECT_TRUE( longName == "Reach brine concentration" );
    }

    {
        std::string s( "BHD__ABC" );
        auto        test = RiuSummaryQuantityNameInfoProvider::instance()->longNameFromVectorName( s );

        EXPECT_TRUE( test == "Hydraulic head" );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RiuSummaryQuantityNameInfoProvider, Test6x )
{
    {
        std::string s( "GLIT" );
        auto        cat = RiuSummaryQuantityNameInfoProvider::instance()->identifyCategory( s );
        EXPECT_TRUE( cat == RifEclipseSummaryAddressDefines::SummaryCategory::SUMMARY_GROUP );
    }

    {
        std::string s( "WSBVPROP" );
        auto        cat = RiuSummaryQuantityNameInfoProvider::instance()->identifyCategory( s );
        EXPECT_TRUE( cat == RifEclipseSummaryAddressDefines::SummaryCategory::SUMMARY_WELL );
    }
}

TEST( RiuSummaryQuantityNameInfoProvider, DISABLED_Perf_Lookup )
{
    std::vector<std::string> values;

    values.emplace_back( "WOPT" );
    values.emplace_back( "WOPR" );
    values.emplace_back( "FOPT" );
    values.emplace_back( "FOPR" );
    values.emplace_back( "BHP" );
    values.emplace_back( "nothing" );

    const size_t iterationCount = 10000000;
    size_t       wellCount      = 0;

    const double seconds = RiaPerformanceTestTools::measureSeconds(
        [&]()
        {
            for ( size_t i = 0; i < iterationCount; i++ )
            {
                for ( const auto& s : values )
                {
                    auto category = RiuSummaryQuantityNameInfoProvider::instance()->identifyCategory( s );
                    if ( category == RifEclipseSummaryAddressDefines::SummaryCategory::SUMMARY_WELL ) wellCount++;
                }
            }
        } );

    // WOPT and WOPR
    EXPECT_EQ( 2 * iterationCount, wellCount );

    RiaPerformanceTestTools::recordSeconds( "identify_category", seconds );
}
