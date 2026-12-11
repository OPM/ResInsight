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

#include "RicExportGridQCReportUi.h"

#include "cafPdmUiCheckBoxEditor.h"

CAF_PDM_SOURCE_INIT( RicExportGridQCReportUi, "RicExportGridQCReportUi" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RicExportGridQCReportUi::RicExportGridQCReportUi()
{
    CAF_PDM_InitObject( "Export Grid Quality Report" );

    CAF_PDM_InitFieldNoDefault( &m_exportFileName, "ExportFileName", "Export File Name" );

    CAF_PDM_InitField( &m_includeCellsWithGap, "IncludeCellsWithGap", true, "Cells with Gap Below" );
    CAF_PDM_InitField( &m_includeIsolatedCells, "IncludeIsolatedCells", true, "Isolated Cells" );
    CAF_PDM_InitField( &m_includeCellsWithNegativeThickness, "IncludeCellsWithNegativeThickness", true, "Cells with Negative Thickness" );
    CAF_PDM_InitField( &m_includeCollapsedCells, "IncludeCollapsedCells", true, "Collapsed Cells" );
    CAF_PDM_InitField( &m_includeFaultedCells, "IncludeFaultedCells", false, "Faulted Cells" );
    CAF_PDM_InitField( &m_includeConcaveCells, "IncludeConcaveCells", true, "Concave Cells (projected)" );

    CAF_PDM_InitField( &m_includeCellsMaxSideAngleAbove,
                       "IncludeCellsMaxSideAngleAbove",
                       std::make_pair( true, 120.0 ),
                       "Cells with Maximum Side Angle Above" );

    CAF_PDM_InitField( &m_includeCellsMinSideAngleBelow,
                       "IncludeCellsMinSideAngleBelow",
                       std::make_pair( true, 45.0 ),
                       "Cells with Minimum Side Angle Below" );

    CAF_PDM_InitField( &m_includeCellsMaxTopAngleAbove,
                       "IncludeCellsMaxTopAngleAbove",
                       std::make_pair( true, 120.0 ),
                       "Cells with Maximum Top Angle Above" );

    CAF_PDM_InitField( &m_includeCellsMinTopAngleBelow,
                       "IncludeCellsMinTopAngleBelow",
                       std::make_pair( true, 45.0 ),
                       "Cells with Min Top Angle Below" );

    CAF_PDM_InitField( &m_includeCellsPillarDeviationAbove,
                       "IncludeCellsPillarDeviationAbove",
                       std::make_pair( true, 20.0 ),
                       "Cells with Pillar Deviation Angle Above" );

    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeFaultedCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCellsWithGap );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeIsolatedCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCellsWithNegativeThickness );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCollapsedCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeConcaveCells );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RicExportGridQCReportUi::~RicExportGridQCReportUi()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportUi::setExportFileName( QString fileName )
{
    m_exportFileName = caf::FilePath( fileName );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RicExportGridQCReportUi::exportFileName() const
{
    return m_exportFileName().path();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportGridQCReportUi::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    auto genGrp = uiOrdering.addNewGroup( "Grid Quality Report Options" );
    genGrp->add( &m_exportFileName );

    auto detailGrp = uiOrdering.addNewGroup( "Include Cells with the Following Issues in Details" );
    detailGrp->add( &m_includeIsolatedCells );
    detailGrp->add( &m_includeCellsWithNegativeThickness );
    detailGrp->add( &m_includeCollapsedCells );
    detailGrp->add( &m_includeConcaveCells );
    detailGrp->add( &m_includeCellsWithGap );
    detailGrp->add( &m_includeFaultedCells );

    auto angleGrp = uiOrdering.addNewGroup( "Include Cells with the Following Angle Issues in Details" );
    angleGrp->add( &m_includeCellsMaxSideAngleAbove );
    angleGrp->add( &m_includeCellsMinSideAngleBelow );
    angleGrp->add( &m_includeCellsMaxTopAngleAbove );
    angleGrp->add( &m_includeCellsMinTopAngleBelow );
    angleGrp->add( &m_includeCellsPillarDeviationAbove );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeFaultedCells() const
{
    return m_includeFaultedCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeCellsWithGap() const
{
    return m_includeCellsWithGap;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeIsolatedCells() const
{
    return m_includeIsolatedCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeCellsWithNegativeThickness() const
{
    return m_includeCellsWithNegativeThickness;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeCollapsedCells() const
{
    return m_includeCollapsedCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeConcaveCells() const
{
    return m_includeConcaveCells;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<bool, double> RicExportGridQCReportUi::includeCellsMaxSideAngleAbove() const
{
    return m_includeCellsMaxSideAngleAbove;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<bool, double> RicExportGridQCReportUi::includeCellsMinSideAngleBelow() const
{
    return m_includeCellsMinSideAngleBelow;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<bool, double> RicExportGridQCReportUi::includeCellsMaxTopAngleAbove() const
{
    return m_includeCellsMaxTopAngleAbove;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<bool, double> RicExportGridQCReportUi::includeCellsMinTopAngleBelow() const
{
    return m_includeCellsMinTopAngleBelow;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::pair<bool, double> RicExportGridQCReportUi::includeCellsPillarDeviationAbove() const
{
    return m_includeCellsPillarDeviationAbove;
}
