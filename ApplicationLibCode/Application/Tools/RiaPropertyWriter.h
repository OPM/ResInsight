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

#include "RiaPorosityModel.h"

#include "RigEclipseResultAddress.h"
#include "RigResultModifier.h"

#include "cvfObject.h"

#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

class RimEclipseCase;

//--------------------------------------------------------------------------------------------------
/// Writes the values of one result for the active cells or for all cells of one grid, one frame at a
/// time. Shared by the Octave socket interface and the gRPC interface.
///
/// The writer owns the storage handling: frames are added when needed and the frame size is
/// matched to the destination. A result holding values for all cells keeps that layout when written
/// for the active cells. Values are appended in cell order until the frame is full. The transports
/// decide how values are received, and how to acknowledge them.
//--------------------------------------------------------------------------------------------------
class RiaPropertyWriter
{
public:
    // Adds the result as a generated result if it does not exist, with the time steps of the case
    // and at least minimumFrameCount frames. Returns false if the case has no results for the
    // porosity model.
    static bool registerResult( RimEclipseCase&                eclipseCase,
                                RiaDefines::PorosityModelType  porosityModel,
                                const RigEclipseResultAddress& address,
                                size_t                         minimumFrameCount );

    // One value for each active cell. New cells are initialized with 'fillValue'.
    static std::optional<RiaPropertyWriter> openActiveCells( RimEclipseCase&                eclipseCase,
                                                             RiaDefines::PorosityModelType  porosityModel,
                                                             const RigEclipseResultAddress& address,
                                                             double                         fillValue );

    // One value for each cell in the grid. Returns nullopt if the grid does not exist.
    static std::optional<RiaPropertyWriter> openGrid( RimEclipseCase&                eclipseCase,
                                                      size_t                         gridIndex,
                                                      RiaDefines::PorosityModelType  porosityModel,
                                                      const RigEclipseResultAddress& address,
                                                      double                         fillValue );

    // Number of values expected in each frame
    size_t valueCount() const;

    // Makes the frame ready for writing, adding it if needed, and positions the cursor at the first
    // value. Returns false if the frame can not be written.
    bool beginFrame( size_t frameIndex );

    // Writes values to the current frame, from the cursor. Values past the end of the frame are
    // ignored. Returns the number of values written.
    size_t write( const double* values, size_t count );

    // Updates the statistics and the views, and creates the input property for input cases
    void finish();

    // Reduces the result to a single frame, if only the first frame holds data
    void makeStaticIfOnlyFirstFrameHasData();

    // Marks the result as unsaved for input cases, by adding it to the input properties
    static void markAsInputProperty( RimEclipseCase& eclipseCase, const QString& propertyName );

    // Updates the views connected to the case so new or modified results are shown
    static void refreshViews( RimEclipseCase& eclipseCase );

private:
    RiaPropertyWriter( RimEclipseCase&                eclipseCase,
                       std::optional<size_t>          gridIndex,
                       RiaDefines::PorosityModelType  porosityModel,
                       const RigEclipseResultAddress& address,
                       double                         fillValue );

private:
    RimEclipseCase*               m_eclipseCase;
    std::optional<size_t>         m_gridIndex;
    RiaDefines::PorosityModelType m_porosityModel;
    RigEclipseResultAddress       m_address;
    double                        m_fillValue;
    size_t                        m_frameIndex;
    size_t                        m_nextValue;
    std::vector<double>*          m_frame;
    cvf::ref<RigResultModifier>   m_modifier;
};
