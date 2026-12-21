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

#include "RigEclipseResultAddress.h"

#include <cstddef>
#include <optional>
#include <vector>

class RigActiveCellInfo;
class RigCaseCellResultsData;

//--------------------------------------------------------------------------------------------------
/// Read-only, bounded access to the active cell values of one result. Shared by the Octave socket
/// interface and the gRPC interface.
///
/// A frame is read in reservoir cell order, one value per active cell. Stored frames can either
/// hold one value per reservoir cell (input files) or one value per active cell (calculated or
/// uploaded data); both layouts are accepted. Reading never modifies the stored result.
///
/// Values are read in chunks with a cursor, so a small chunk size does not cause repeated scans.
/// The result data is looked up for every chunk, so no reference to a stored frame is kept between
/// calls.
//--------------------------------------------------------------------------------------------------
class RiaActiveCellPropertyReader
{
public:
    // Returns nullopt if the result can not be found or loaded. 'missingValue' is returned for
    // active cells that have no value in the stored frame.
    static std::optional<RiaActiveCellPropertyReader> open( RigCaseCellResultsData*        resultsData,
                                                            const RigActiveCellInfo*       activeCellInfo,
                                                            const RigEclipseResultAddress& address,
                                                            double                         missingValue );

    size_t frameCount() const;

    // Number of values in each frame
    size_t valueCount() const;

    // Positions the cursor at the first value of a frame. Returns false if the frame does not exist.
    bool beginFrame( size_t frameIndex );

    // Reads up to maxCount values from the current frame. Returns the number of values written to
    // dest. Returns 0 when the frame is exhausted.
    size_t read( double* dest, size_t maxCount );

private:
    RiaActiveCellPropertyReader( RigCaseCellResultsData*        resultsData,
                                 const RigActiveCellInfo*       activeCellInfo,
                                 const RigEclipseResultAddress& address,
                                 double                         missingValue );

private:
    RigCaseCellResultsData*  m_resultsData;
    const RigActiveCellInfo* m_activeCellInfo;
    RigEclipseResultAddress  m_address;
    double                   m_missingValue;
    size_t                   m_valueCount;
    bool                     m_cellsShareResultIndex;
    size_t                   m_frameIndex;
    size_t                   m_nextCell;
    size_t                   m_readCount;
    std::vector<bool>        m_resultIndexRead;
};
