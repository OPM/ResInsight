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

#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <limits>
#include <string>
#include <thread>

//==================================================================================================
/// Tools for performance tests. See docs/performance-testing.md
///
/// A performance test is named DISABLED_Perf_<Name>, and reports its results with the record functions. The metrics are
/// written to the gtest result file, where scripts/performance/run_perf_tests.py reads them.
//==================================================================================================
namespace RiaPerformanceTestTools
{
using Clock = std::chrono::steady_clock;

// The metric name can contain letters, digits and underscore, and must be unique within the test
void recordSeconds( const std::string& metricName, double seconds );
void recordMebibytes( const std::string& metricName, size_t bytes );

double secondsSince( Clock::time_point start );

size_t currentResidentBytes();
size_t increase( size_t bytes, size_t referenceBytes );

// CPU time used by all threads of this process. Differs from wall time when work runs in parallel or waits.
double processCpuSeconds();

// Writes a regular box grid as a GRDECL file (SPECGRID, COORD, ZCORN, ACTNUM)
void writeSyntheticGrdecl( const std::string& fileName, size_t ni, size_t nj, size_t nk );

//--------------------------------------------------------------------------------------------------
/// Polls resident memory on a background thread and records the peak value
//--------------------------------------------------------------------------------------------------
class PeakMemorySampler
{
public:
    PeakMemorySampler();
    ~PeakMemorySampler();

    size_t stop();

private:
    void update();

    std::atomic<size_t> m_peak;
    std::atomic<bool>   m_stop;
    std::thread         m_thread;
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
template <typename Function>
double measureSeconds( Function&& function )
{
    const auto start = Clock::now();
    function();
    return secondsSince( start );
}

//--------------------------------------------------------------------------------------------------
/// The shortest of several runs is the value least disturbed by other activity on the machine
//--------------------------------------------------------------------------------------------------
template <typename Function>
double bestOfSeconds( int runCount, Function&& function )
{
    double best = std::numeric_limits<double>::infinity();
    for ( int run = 0; run < runCount; ++run )
    {
        best = std::min( best, measureSeconds( function ) );
    }
    return best;
}
} // namespace RiaPerformanceTestTools
