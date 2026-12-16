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

#include "RiaPerformanceTestTools.h"

#include "gtest/gtest.h"

#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
// Must be included after windows.h
#include <psapi.h>
#pragma comment( lib, "psapi.lib" )
#else
#include <ctime>
#include <unistd.h>
#endif

namespace
{
//--------------------------------------------------------------------------------------------------
/// The property is written to the gtest result file as perf.<metricName>.<unit>
//--------------------------------------------------------------------------------------------------
void recordMetric( const std::string& metricName, double value, const std::string& unit )
{
    const bool isValidName =
        !metricName.empty() &&
        std::all_of( metricName.begin(), metricName.end(), []( unsigned char c ) { return std::isalnum( c ) || c == '_'; } );
    if ( !isValidName )
    {
        ADD_FAILURE() << "Invalid performance metric name '" << metricName << "'";
        return;
    }

    std::ostringstream text;
    text << std::setprecision( 9 ) << value;

    ::testing::Test::RecordProperty( "perf." + metricName + "." + unit, text.str() );

    std::cout << "[PERF] " << std::left << std::setw( 40 ) << metricName << " : " << text.str() << " " << unit << std::endl;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPerformanceTestTools::recordSeconds( const std::string& metricName, double seconds )
{
    recordMetric( metricName, seconds, "s" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPerformanceTestTools::recordMebibytes( const std::string& metricName, size_t bytes )
{
    recordMetric( metricName, static_cast<double>( bytes ) / ( 1024.0 * 1024.0 ), "MiB" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RiaPerformanceTestTools::secondsSince( Clock::time_point start )
{
    return std::chrono::duration<double>( Clock::now() - start ).count();
}

//--------------------------------------------------------------------------------------------------
/// Current resident memory (working set) of this process in bytes. Returns 0 if unavailable.
//--------------------------------------------------------------------------------------------------
size_t RiaPerformanceTestTools::currentResidentBytes()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    if ( GetProcessMemoryInfo( GetCurrentProcess(), &pmc, sizeof( pmc ) ) ) return pmc.WorkingSetSize;
    return 0;
#else
    std::ifstream statm( "/proc/self/statm" );
    size_t        totalPages    = 0;
    size_t        residentPages = 0;
    if ( statm >> totalPages >> residentPages ) return residentPages * static_cast<size_t>( sysconf( _SC_PAGESIZE ) );
    return 0;
#endif
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaPerformanceTestTools::increase( size_t bytes, size_t referenceBytes )
{
    return bytes - ( std::min )( bytes, referenceBytes );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RiaPerformanceTestTools::processCpuSeconds()
{
#ifdef _WIN32
    FILETIME creationTime, exitTime, kernelTime, userTime;
    if ( !GetProcessTimes( GetCurrentProcess(), &creationTime, &exitTime, &kernelTime, &userTime ) ) return 0.0;

    auto toSeconds = []( const FILETIME& time )
    {
        ULARGE_INTEGER value;
        value.LowPart  = time.dwLowDateTime;
        value.HighPart = time.dwHighDateTime;
        return static_cast<double>( value.QuadPart ) * 1.0e-7; // 100 ns units
    };
    return toSeconds( kernelTime ) + toSeconds( userTime );
#else
    timespec time;
    if ( clock_gettime( CLOCK_PROCESS_CPUTIME_ID, &time ) != 0 ) return 0.0;
    return static_cast<double>( time.tv_sec ) + static_cast<double>( time.tv_nsec ) * 1.0e-9;
#endif
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPerformanceTestTools::writeSyntheticGrdecl( const std::string& fileName, size_t ni, size_t nj, size_t nk )
{
    std::ofstream out( fileName, std::ios::out | std::ios::trunc );
    out << "SPECGRID\n" << ni << " " << nj << " " << nk << " 1 F /\n";

    const int dxy = 10;
    const int dz  = 1;

    out << "COORD\n";
    for ( size_t j = 0; j <= nj; j++ )
    {
        for ( size_t i = 0; i <= ni; i++ )
        {
            const size_t x = i * dxy;
            const size_t y = j * dxy;
            out << x << " " << y << " 0 " << x << " " << y << " " << nk * dz << "\n";
        }
    }
    out << "/\n";

    // Corner point ordering: for each layer top and bottom, for each j two rows (south/north edge),
    // for each i two values (west/east edge)
    out << "ZCORN\n";
    for ( size_t k = 0; k < nk; k++ )
    {
        for ( size_t layerEdge = 0; layerEdge < 2; layerEdge++ )
        {
            const size_t z = ( k + layerEdge ) * dz;
            for ( size_t j = 0; j < nj; j++ )
            {
                for ( size_t row = 0; row < 2; row++ )
                {
                    for ( size_t i = 0; i < ni; i++ )
                    {
                        out << z << " " << z << " ";
                    }
                    out << "\n";
                }
            }
        }
    }
    out << "/\n";

    out << "ACTNUM\n";
    const size_t cellCount = ni * nj * nk;
    for ( size_t n = 0; n < cellCount; n++ )
    {
        out << "1 ";
        if ( n % 100 == 99 ) out << "\n";
    }
    out << "/\n";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaPerformanceTestTools::PeakMemorySampler::PeakMemorySampler()
    : m_peak( currentResidentBytes() )
    , m_stop( false )
    , m_thread(
          [this]()
          {
              while ( !m_stop )
              {
                  update();
                  std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
              }
          } )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaPerformanceTestTools::PeakMemorySampler::~PeakMemorySampler()
{
    stop();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaPerformanceTestTools::PeakMemorySampler::stop()
{
    if ( !m_stop.exchange( true ) ) m_thread.join();
    update();
    return m_peak;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPerformanceTestTools::PeakMemorySampler::update()
{
    size_t current = currentResidentBytes();
    size_t peak    = m_peak;
    while ( current > peak && !m_peak.compare_exchange_weak( peak, current ) )
    {
    }
}
