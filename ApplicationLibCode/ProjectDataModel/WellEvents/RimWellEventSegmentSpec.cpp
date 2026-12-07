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

#include "RimWellEventSegmentSpec.h"

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"
#include "cafPdmUiTreeOrdering.h"

CAF_PDM_SOURCE_INIT( RimWellEventSegmentSpec, "WellEventSegmentSpec" );

namespace
{
RimSegmentCollection::CompsegsSegmentNumberType compsegsSegmentNumberType( bool exportSegmentNumber )
{
    return exportSegmentNumber ? RimSegmentCollection::CompsegsSegmentNumberType::EXPORTED
                               : RimSegmentCollection::CompsegsSegmentNumberType::ASSIGNED_BY_SIMULATOR;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventSegmentSpec::RimWellEventSegmentSpec()
{
    CAF_PDM_InitScriptableObject( "Segment Specification Event", "", "", "WellEventSegmentSpec" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_pressureDrop, "PressureDrop", "Pressure Drop" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_lengthAndDepth, "LengthAndDepth", "Length and Depth" );
    CAF_PDM_InitScriptableFieldNoDefault( &m_compsegsSegmentNumber, "CompsegsSegmentNumber", "COMPSEGS Segment Number (ISEG)" );
    CAF_PDM_InitScriptableField( &m_singleSegmentBeforeFirstPerforation,
                                 "SingleSegmentBeforeFirstPerforation",
                                 false,
                                 "Single Segment Before First Perforation" );
    CAF_PDM_InitScriptableField( &m_singleSegmentAfterLastPerforation,
                                 "SingleSegmentAfterLastPerforation",
                                 false,
                                 "Single Segment After Last Perforation" );

    CAF_PDM_InitFieldNoDefault( &m_baselinePressureDrop, "BaselinePressureDrop", "Baseline Pressure Drop" );
    CAF_PDM_InitFieldNoDefault( &m_baselineLengthAndDepth, "BaselineLengthAndDepth", "Baseline Length and Depth" );
    CAF_PDM_InitFieldNoDefault( &m_baselineCompsegsSegmentNumber, "BaselineCompsegsSegmentNumber", "Baseline COMPSEGS Segment Number" );
    CAF_PDM_InitField( &m_baselineSingleSegmentBeforeFirstPerforation,
                       "BaselineSingleSegmentBeforeFirstPerforation",
                       false,
                       "Baseline Single Segment Before First Perforation" );
    CAF_PDM_InitField( &m_baselineSingleSegmentAfterLastPerforation,
                       "BaselineSingleSegmentAfterLastPerforation",
                       false,
                       "Baseline Single Segment After Last Perforation" );

    setDeletable( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventSegmentSpec::~RimWellEventSegmentSpec()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSegmentSpecData RimWellEventSegmentSpec::segmentSpecData() const
{
    return { m_pressureDrop(),
             m_lengthAndDepth(),
             m_compsegsSegmentNumber() == RimSegmentCollection::CompsegsSegmentNumberType::EXPORTED,
             m_singleSegmentBeforeFirstPerforation(),
             m_singleSegmentAfterLastPerforation() };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSegmentSpecData RimWellEventSegmentSpec::baselineData() const
{
    return { m_baselinePressureDrop(),
             m_baselineLengthAndDepth(),
             m_baselineCompsegsSegmentNumber() == RimSegmentCollection::CompsegsSegmentNumberType::EXPORTED,
             m_baselineSingleSegmentBeforeFirstPerforation(),
             m_baselineSingleSegmentAfterLastPerforation() };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventSegmentSpec::setSegmentSpecData( const RimSegmentSpecData& data )
{
    m_pressureDrop                        = data.pressureDrop;
    m_lengthAndDepth                      = data.lengthAndDepth;
    m_compsegsSegmentNumber               = compsegsSegmentNumberType( data.exportCompsegsSegmentNumber );
    m_singleSegmentBeforeFirstPerforation = data.singleSegmentBeforeFirstPerforation;
    m_singleSegmentAfterLastPerforation   = data.singleSegmentAfterLastPerforation;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventSegmentSpec::setBaselineData( const RimSegmentSpecData& data )
{
    m_baselinePressureDrop                        = data.pressureDrop;
    m_baselineLengthAndDepth                      = data.lengthAndDepth;
    m_baselineCompsegsSegmentNumber               = compsegsSegmentNumberType( data.exportCompsegsSegmentNumber );
    m_baselineSingleSegmentBeforeFirstPerforation = data.singleSegmentBeforeFirstPerforation;
    m_baselineSingleSegmentAfterLastPerforation   = data.singleSegmentAfterLastPerforation;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEvent::EventType RimWellEventSegmentSpec::eventType() const
{
    return EventType::SEGMENTSPEC;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWellEventSegmentSpec::generateScheduleKeyword( const QString& wellName ) const
{
    return QString( "-- %1 SEGMENTSPEC\n" ).arg( wellName );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventSegmentSpec::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    RimWellEvent::defineUiOrdering( uiConfigName, uiOrdering );
    uiOrdering.add( &m_pressureDrop );
    uiOrdering.add( &m_lengthAndDepth );
    uiOrdering.add( &m_compsegsSegmentNumber );
    uiOrdering.add( &m_singleSegmentBeforeFirstPerforation );
    uiOrdering.add( &m_singleSegmentAfterLastPerforation );
    uiOrdering.skipRemainingFields();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventSegmentSpec::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName )
{
    setUiName( QString( "SEGMENTSPEC %1" ).arg( m_eventDate().toString( "yyyy-MM-dd" ) ) );
    uiTreeOrdering.skipRemainingChildren();
}
