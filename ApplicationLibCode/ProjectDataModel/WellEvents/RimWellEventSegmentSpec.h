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

#include "RimSegmentCollection.h"
#include "RimSegmentSpecData.h"
#include "RimWellEvent.h"

#include "cafPdmField.h"

//==================================================================================================
/// Dated WELSEGS/COMPSEGS settings of a multi segment well
//==================================================================================================
class RimWellEventSegmentSpec : public RimWellEvent
{
    CAF_PDM_HEADER_INIT;

public:
    RimWellEventSegmentSpec();
    ~RimWellEventSegmentSpec() override;

    RimSegmentSpecData segmentSpecData() const;
    RimSegmentSpecData baselineData() const;

    void setSegmentSpecData( const RimSegmentSpecData& data );
    void setBaselineData( const RimSegmentSpecData& data );

    EventType eventType() const override;
    QString   generateScheduleKeyword( const QString& wellName ) const override;

protected:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    void defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName = "" ) override;

private:
    caf::PdmField<RimSegmentCollection::PressureDropEnum>          m_pressureDrop;
    caf::PdmField<RimSegmentCollection::LengthAndDepthEnum>        m_lengthAndDepth;
    caf::PdmField<RimSegmentCollection::CompsegsSegmentNumberEnum> m_compsegsSegmentNumber;
    caf::PdmField<bool>                                            m_singleSegmentBeforeFirstPerforation;
    caf::PdmField<bool>                                            m_singleSegmentAfterLastPerforation;

    caf::PdmField<RimSegmentCollection::PressureDropEnum>          m_baselinePressureDrop;
    caf::PdmField<RimSegmentCollection::LengthAndDepthEnum>        m_baselineLengthAndDepth;
    caf::PdmField<RimSegmentCollection::CompsegsSegmentNumberEnum> m_baselineCompsegsSegmentNumber;
    caf::PdmField<bool>                                            m_baselineSingleSegmentBeforeFirstPerforation;
    caf::PdmField<bool>                                            m_baselineSingleSegmentAfterLastPerforation;
};
