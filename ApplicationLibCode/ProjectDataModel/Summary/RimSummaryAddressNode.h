/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RimSummaryAddressBase.h"

//--------------------------------------------------------------------------------------------------
/// Lightweight, non-persistent tree node wrapping a summary address. A summary case can have
/// thousands of addresses, so this class intentionally has no PDM fields.
//--------------------------------------------------------------------------------------------------
class RimSummaryAddressNode : public RimSummaryAddressBase
{
    CAF_PDM_HEADER_INIT;

public:
    RimSummaryAddressNode();
    ~RimSummaryAddressNode() override;

    static RimSummaryAddressNode* create( const RifEclipseSummaryAddress& addr, int caseId = -1, int ensembleId = -1 );

    void setAddress( const RifEclipseSummaryAddress& addr );
    void setCaseId( int caseId );
    void setEnsembleId( int ensembleId );

    RifEclipseSummaryAddress address() const override;
    int                      caseId() const override;
    int                      ensembleId() const override;
    QString                  quantityName() const override;

private:
    RifEclipseSummaryAddress m_address;
    int                      m_caseId;
    int                      m_ensembleId;
};
