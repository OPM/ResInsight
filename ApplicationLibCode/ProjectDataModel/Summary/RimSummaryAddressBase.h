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

#include "cafPdmObject.h"

#include "RifEclipseSummaryAddress.h"

#include <QString>

//--------------------------------------------------------------------------------------------------
/// Common read interface for objects representing a summary address, either as persisted
/// fields (RimSummaryAddress) or as a lightweight node in the data vector tree
/// (RimSummaryAddressNode).
//--------------------------------------------------------------------------------------------------
class RimSummaryAddressBase : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RimSummaryAddressBase();
    ~RimSummaryAddressBase() override;

    virtual RifEclipseSummaryAddress address() const      = 0;
    virtual int                      caseId() const       = 0;
    virtual int                      ensembleId() const   = 0;
    virtual QString                  quantityName() const = 0;

    bool isEnsemble() const;

protected:
    void updateUiNameAndIcon();

    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;

    std::vector<caf::PdmUiTreeViewItemTag> treeItemTags() override;

private:
    QString iconResourceText() const;
};
