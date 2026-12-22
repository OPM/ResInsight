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

#include "RiaPropertyWriter.h"

#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultInfo.h"
#include "RigGridBase.h"
#include "RigMainGrid.h"
#include "RigResultModifier.h"

#include "RimEclipseCase.h"
#include "RimEclipseCellColors.h"
#include "RimEclipseInputCase.h"
#include "RimEclipseInputProperty.h"
#include "RimEclipseInputPropertyCollection.h"
#include "RimEclipseView.h"
#include "RimIntersectionCollection.h"

#include <algorithm>
#include <utility>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Makes the frame hold one value for every cell. Values packed for the active cells are moved to
/// the position of their cell, other cells and empty frames get the fill value.
//--------------------------------------------------------------------------------------------------
void expandToAllCells( std::vector<double>& frame, const RigActiveCellInfo* activeCellInfo, size_t totalCellCount, double fillValue )
{
    if ( frame.size() == totalCellCount ) return;

    std::vector<double> allCellValues( totalCellCount, fillValue );

    if ( frame.size() == activeCellInfo->reservoirActiveCellCount() )
    {
        const size_t cellCount = std::min( totalCellCount, activeCellInfo->reservoirCellCount() );
        for ( size_t cellIdx = 0; cellIdx < cellCount; cellIdx++ )
        {
            const size_t activeCellIdx = activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value();
            if ( activeCellIdx != cvf::UNDEFINED_SIZE_T ) allCellValues[cellIdx] = frame[activeCellIdx];
        }
    }

    frame = std::move( allCellValues );
}

//--------------------------------------------------------------------------------------------------
/// Writes values given for the active cells into a frame holding one value for every cell. Cells
/// sharing a result index (coarsening) get the same value.
//--------------------------------------------------------------------------------------------------
class ActiveValuesToAllCellsModifier : public RigResultModifier
{
public:
    ActiveValuesToAllCellsModifier( const RigActiveCellInfo* activeCellInfo, std::vector<double>* allCellValues )
        : m_allCellValues( allCellValues )
    {
        const size_t cellCount = std::min( allCellValues->size(), activeCellInfo->reservoirCellCount() );
        m_resultAndCellIndices.reserve( activeCellInfo->reservoirActiveCellCount() );
        for ( size_t cellIdx = 0; cellIdx < cellCount; cellIdx++ )
        {
            const size_t activeCellIdx = activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value();
            if ( activeCellIdx != cvf::UNDEFINED_SIZE_T ) m_resultAndCellIndices.emplace_back( activeCellIdx, cellIdx );
        }

        if ( !std::is_sorted( m_resultAndCellIndices.begin(), m_resultAndCellIndices.end() ) )
        {
            std::sort( m_resultAndCellIndices.begin(), m_resultAndCellIndices.end() );
        }
    }

    void setCellScalar( size_t activeCellIdx, double scalarValue ) override
    {
        auto it = std::lower_bound( m_resultAndCellIndices.begin(), m_resultAndCellIndices.end(), std::pair( activeCellIdx, size_t( 0 ) ) );
        for ( ; it != m_resultAndCellIndices.end() && it->first == activeCellIdx; ++it )
        {
            ( *m_allCellValues )[it->second] = scalarValue;
        }
    }

private:
    std::vector<double>*                   m_allCellValues;
    std::vector<std::pair<size_t, size_t>> m_resultAndCellIndices;
};
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaPropertyWriter::registerResult( RimEclipseCase&                eclipseCase,
                                        RiaDefines::PorosityModelType  porosityModel,
                                        const RigEclipseResultAddress& address,
                                        size_t                         minimumFrameCount )
{
    RigCaseCellResultsData* results = eclipseCase.results( porosityModel );
    if ( !results ) return false;

    if ( !results->ensureKnownResultLoaded( address ) )
    {
        results->createResultEntry( address, true );

        RigEclipseResultAddress addrToMaxTimeStepCountResult;
        results->maxTimeStepCount( &addrToMaxTimeStepCountResult );
        const std::vector<RigEclipseTimeStepInfo> timeStepInfos = results->timeStepInfos( addrToMaxTimeStepCountResult );
        results->setTimeStepInfos( address, timeStepInfos );
    }

    // Existing results are also extended to the time steps of the case, but never shrunk
    std::vector<std::vector<double>>* frames = results->modifiableCellScalarResultTimesteps( address );
    if ( !frames ) return false;

    const size_t frameCount = std::max( minimumFrameCount, results->maxTimeStepCount() );
    if ( frames->size() < frameCount ) frames->resize( frameCount );

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaPropertyWriter::RiaPropertyWriter( RimEclipseCase&                eclipseCase,
                                      std::optional<size_t>          gridIndex,
                                      RiaDefines::PorosityModelType  porosityModel,
                                      const RigEclipseResultAddress& address,
                                      double                         fillValue )
    : m_eclipseCase( &eclipseCase )
    , m_gridIndex( gridIndex )
    , m_porosityModel( porosityModel )
    , m_address( address )
    , m_fillValue( fillValue )
    , m_frameIndex( 0 )
    , m_nextValue( 0 )
    , m_frame( nullptr )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<RiaPropertyWriter> RiaPropertyWriter::openActiveCells( RimEclipseCase&                eclipseCase,
                                                                     RiaDefines::PorosityModelType  porosityModel,
                                                                     const RigEclipseResultAddress& address,
                                                                     double                         fillValue )
{
    RigEclipseCaseData* caseData = eclipseCase.eclipseCaseData();
    if ( !caseData || !caseData->activeCellInfo( porosityModel ) || !eclipseCase.results( porosityModel ) ) return std::nullopt;

    return RiaPropertyWriter( eclipseCase, std::nullopt, porosityModel, address, fillValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<RiaPropertyWriter> RiaPropertyWriter::openGrid( RimEclipseCase&                eclipseCase,
                                                              size_t                         gridIndex,
                                                              RiaDefines::PorosityModelType  porosityModel,
                                                              const RigEclipseResultAddress& address,
                                                              double                         fillValue )
{
    RigEclipseCaseData* caseData = eclipseCase.eclipseCaseData();
    if ( !caseData || gridIndex >= caseData->gridCount() || !eclipseCase.results( porosityModel ) ) return std::nullopt;

    return RiaPropertyWriter( eclipseCase, gridIndex, porosityModel, address, fillValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaPropertyWriter::valueCount() const
{
    RigEclipseCaseData* caseData = m_eclipseCase->eclipseCaseData();

    if ( m_gridIndex ) return caseData->grid( *m_gridIndex )->cellCount();

    return caseData->activeCellInfo( m_porosityModel )->reservoirActiveCellCount();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaPropertyWriter::beginFrame( size_t frameIndex )
{
    m_frame     = nullptr;
    m_modifier  = cvf::ref<RigResultModifier>();
    m_nextValue = 0;

    RigEclipseCaseData*     caseData = m_eclipseCase->eclipseCaseData();
    RigCaseCellResultsData* results  = m_eclipseCase->results( m_porosityModel );

    if ( !results->hasResultEntry( m_address ) ) return false;

    std::vector<std::vector<double>>* frames = results->modifiableCellScalarResultTimesteps( m_address );
    if ( !frames || frameIndex >= frames->max_size() ) return false;

    if ( frames->size() <= frameIndex ) frames->resize( frameIndex + 1 );

    std::vector<double>& frame = frames->at( frameIndex );

    if ( m_gridIndex )
    {
        // Result data is stored in an array containing all cells for all grids. The size must match
        // the test in RigCaseCellResultsData::isUsingGlobalActiveIndex(), as it is used to determine
        // if we have data for active cells or all cells. That test only looks at the first frame, so
        // it must hold values for all cells as well.
        const size_t totalCellCount = caseData->mainGrid()->totalCellCount();

        for ( size_t i = 0; i < frames->size(); i++ )
        {
            std::vector<double>& existingFrame = frames->at( i );
            if ( i == 0 || i == frameIndex || !existingFrame.empty() )
            {
                expandToAllCells( existingFrame, caseData->activeCellInfo( m_porosityModel ), totalCellCount, m_fillValue );
            }
        }

        const RigGridBase* grid = caseData->grid( *m_gridIndex );
        m_modifier              = new RigAllGridCellsResultModifier( grid, &frame );
    }
    else
    {
        const RigActiveCellInfo* activeCellInfo  = caseData->activeCellInfo( m_porosityModel );
        const size_t             activeCellCount = activeCellInfo->reservoirActiveCellCount();
        const size_t             totalCellCount  = caseData->mainGrid()->totalCellCount();

        // A result holding values for all cells keeps that layout, as the first frame defines the
        // layout of all frames (see above)
        if ( frames->front().size() == totalCellCount )
        {
            expandToAllCells( frame, activeCellInfo, totalCellCount, m_fillValue );
            m_modifier = new ActiveValuesToAllCellsModifier( activeCellInfo, &frame );
        }
        else if ( frame.size() != activeCellCount )
        {
            std::vector<double> activeCellValues( activeCellCount, m_fillValue );

            // A frame with values for all cells is reduced to the active cells
            if ( frame.size() == activeCellInfo->reservoirCellCount() )
            {
                for ( size_t cellIdx = 0; cellIdx < frame.size(); cellIdx++ )
                {
                    const size_t activeCellIdx = activeCellInfo->cellResultIndex( ReservoirCellIndex( cellIdx ) ).value();
                    if ( activeCellIdx != cvf::UNDEFINED_SIZE_T ) activeCellValues[activeCellIdx] = frame[cellIdx];
                }
            }

            frame = std::move( activeCellValues );
        }
    }

    m_frameIndex = frameIndex;
    m_frame      = &frame;

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RiaPropertyWriter::write( const double* values, size_t count )
{
    if ( !m_frame ) return 0;

    const size_t available = valueCount() - std::min( m_nextValue, valueCount() );
    const size_t toWrite   = std::min( count, available );

    for ( size_t i = 0; i < toWrite; i++ )
    {
        if ( m_modifier.notNull() )
        {
            m_modifier->setCellScalar( m_nextValue + i, values[i] );
        }
        else
        {
            ( *m_frame )[m_nextValue + i] = values[i];
        }
    }

    m_nextValue += toWrite;

    return toWrite;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPropertyWriter::makeStaticIfOnlyFirstFrameHasData()
{
    std::vector<std::vector<double>>* frames = m_eclipseCase->results( m_porosityModel )->modifiableCellScalarResultTimesteps( m_address );
    if ( !frames || frames->empty() ) return;

    const bool laterFrameHasData =
        std::any_of( frames->begin() + 1, frames->end(), []( const std::vector<double>& frame ) { return !frame.empty(); } );

    if ( !laterFrameHasData && !frames->front().empty() ) frames->resize( 1 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPropertyWriter::finish()
{
    m_frame    = nullptr;
    m_modifier = cvf::ref<RigResultModifier>();

    m_eclipseCase->results( m_porosityModel )->recalculateStatistics( m_address );

    markAsInputProperty( *m_eclipseCase, m_address.resultName() );
    refreshViews( *m_eclipseCase );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPropertyWriter::markAsInputProperty( RimEclipseCase& eclipseCase, const QString& propertyName )
{
    auto* inputCase = dynamic_cast<RimEclipseInputCase*>( &eclipseCase );
    if ( !inputCase ) return;

    RimEclipseInputProperty* inputProperty = inputCase->inputPropertyCollection()->findInputProperty( propertyName );
    if ( !inputProperty )
    {
        inputProperty                 = new RimEclipseInputProperty;
        inputProperty->resultName     = propertyName;
        inputProperty->eclipseKeyword = "";
        inputProperty->fileName       = QString( "" );
        inputCase->inputPropertyCollection()->addItem( inputProperty );
    }
    inputProperty->resolvedState = RimEclipseInputProperty::RESOLVED_NOT_SAVED;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPropertyWriter::refreshViews( RimEclipseCase& eclipseCase )
{
    for ( RimEclipseView* view : eclipseCase.reservoirViews() )
    {
        // As new result might have been introduced, update all editors connected
        view->cellResult()->updateConnectedEditors();

        // It is usually not needed to create new display model, but if any derived geometry based on
        // generated data a full display model rebuild is required
        view->scheduleCreateDisplayModelAndRedraw();
        view->intersectionCollection()->scheduleCreateDisplayModelAndRedraw2dIntersectionViews();
    }
}
