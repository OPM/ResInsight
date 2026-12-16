/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026   Equinor ASA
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

#include "cafFilePath.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"

#include <QString>

#include <utility>

//==================================================================================================
///
//==================================================================================================
class RicExportGridQCReportUi : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RicExportGridQCReportUi();
    ~RicExportGridQCReportUi() override;

    void    setExportFileName( QString fileName );
    QString exportFileName() const;

    bool includeOnlySummary() const;
    bool showSummaryInDockView() const;

    bool includeFaultedCells() const;
    bool includeCellsWithGap() const;
    bool includeIsolatedCells() const;
    bool includeCellsWithNegativeThickness() const;
    bool includeCollapsedCells() const;
    bool includeConcaveCells() const;
    bool includeCellsWithNnc() const;
    bool includeCellsWithInactiveNnc() const;
    bool includeNoOverlapNnc() const;

    std::pair<bool, double> includeCellsMaxSideAngleAbove() const;
    std::pair<bool, double> includeCellsMinSideAngleBelow() const;
    std::pair<bool, double> includeCellsMaxTopAngleAbove() const;
    std::pair<bool, double> includeCellsMinTopAngleBelow() const;
    std::pair<bool, double> includeCellsPillarDeviationAbove() const;

protected:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;

private:
    caf::PdmField<bool> m_onlyShowSummary;
    caf::PdmField<bool> m_showSummaryInDock;

    caf::PdmField<bool> m_includeFaultedCells;
    caf::PdmField<bool> m_includeCellsWithGap;
    caf::PdmField<bool> m_includeIsolatedCells;
    caf::PdmField<bool> m_includeCellsWithNegativeThickness;
    caf::PdmField<bool> m_includeCollapsedCells;
    caf::PdmField<bool> m_includeConcaveCells;

    caf::PdmField<bool> m_includeCellsWithNnc;
    caf::PdmField<bool> m_includeCellsWithInactiveNnc;
    caf::PdmField<bool> m_includeNoOverlapNnc;

    caf::PdmField<std::pair<bool, double>> m_includeCellsMaxSideAngleAbove;
    caf::PdmField<std::pair<bool, double>> m_includeCellsMinSideAngleBelow;

    caf::PdmField<std::pair<bool, double>> m_includeCellsMaxTopAngleAbove;
    caf::PdmField<std::pair<bool, double>> m_includeCellsMinTopAngleBelow;

    caf::PdmField<std::pair<bool, double>> m_includeCellsPillarDeviationAbove;

    caf::PdmField<caf::FilePath> m_exportFileName;
};
