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
#include "cafPdmUiFilePathEditor.h"

CAF_PDM_SOURCE_INIT( RicExportGridQCReportUi, "RicExportGridQCReportUi" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RicExportGridQCReportUi::RicExportGridQCReportUi()
{
    CAF_PDM_InitObject( "Export Grid Quality Report" );

    CAF_PDM_InitFieldNoDefault( &m_exportFileName, "ExportFileName", "Export File Name" );
    m_exportFileName.uiCapability()->setAttribute( caf::PdmUiFilePathEditor::Keys::SELECT_SAVE_FILE_NAME, true );
    m_exportFileName.uiCapability()->setAttribute( caf::PdmUiFilePathEditor::Keys::FILE_SELECTION_FILTER,
                                                   QString( "Text files (*.txt *.TXT);;All files (*.*)" ) );

    CAF_PDM_InitField( &m_exportToFile, "exportToFile", false, "Export Report to a File" );
    CAF_PDM_InitField( &m_showInDock, "showInDock", true, "Show Report in a Dockable Window" );

    CAF_PDM_InitField( &m_includeCellsWithGap, "IncludeCellsWithGap", true, "Gap Below" );
    CAF_PDM_InitField( &m_includeIsolatedCells, "IncludeIsolatedCells", true, "Isolated" );
    CAF_PDM_InitField( &m_includeCellsWithNegativeThickness, "IncludeCellsWithNegativeThickness", true, "Negative Thickness" );
    CAF_PDM_InitField( &m_includeCollapsedCells, "IncludeCollapsedCells", true, "Collapsed" );
    CAF_PDM_InitField( &m_includeFaultedCells, "IncludeFaultedCells", false, "Faulted" );
    CAF_PDM_InitField( &m_includeConcaveCells, "IncludeConcaveCells", true, "Concave (projected)" );
    CAF_PDM_InitField( &m_includeCellsWithNnc, "IncludeCellsWithNnc", false, "Has NNC" );
    CAF_PDM_InitField( &m_includeCellsWithInactiveNnc, "IncludeCellsWithInactiveNnc", false, "Has Inactive NNC" );
    CAF_PDM_InitField( &m_includeNoOverlapNnc, "IncludeNoOverlapNnc", false, "Has No Overlap NNC" );

    CAF_PDM_InitField( &m_includeCellsMaxSideAngleAbove,
                       "IncludeCellsMaxSideAngleAbove",
                       std::make_pair( true, 135.0 ),
                       "Maximum Side Corner Angle Above" );

    CAF_PDM_InitField( &m_includeCellsMinSideAngleBelow,
                       "IncludeCellsMinSideAngleBelow",
                       std::make_pair( true, 35.0 ),
                       "Minimum Side Corner Angle Below" );

    CAF_PDM_InitField( &m_includeCellsMaxTopAngleAbove,
                       "IncludeCellsMaxTopAngleAbove",
                       std::make_pair( true, 135.0 ),
                       "Maximum Top Corner Angle Above" );

    CAF_PDM_InitField( &m_includeCellsMinTopAngleBelow,
                       "IncludeCellsMinTopAngleBelow",
                       std::make_pair( true, 35.0 ),
                       "Minimum Top Corner Angle Below" );

    CAF_PDM_InitField( &m_includeCellsPillarDeviationAbove,
                       "IncludeCellsPillarDeviationAbove",
                       std::make_pair( true, 20.0 ),
                       "Pillar Deviation Angle Above" );

    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_exportToFile );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_showInDock );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeFaultedCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCellsWithGap );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeIsolatedCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCellsWithNegativeThickness );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCollapsedCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeConcaveCells );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCellsWithNnc );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeCellsWithInactiveNnc );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeNoOverlapNnc );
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
    genGrp->add( &m_showInDock );
    genGrp->add( &m_exportToFile );
    if ( m_exportToFile() ) genGrp->add( &m_exportFileName );

    auto detailGrp = uiOrdering.addNewGroup( "Include Cells with the Following Issues in Details" );
    detailGrp->add( &m_includeIsolatedCells );
    detailGrp->add( &m_includeCellsWithNegativeThickness );
    detailGrp->add( &m_includeCollapsedCells );
    detailGrp->add( &m_includeConcaveCells );
    detailGrp->add( &m_includeCellsWithGap );
    detailGrp->add( &m_includeFaultedCells );
    detailGrp->add( &m_includeCellsWithNnc );
    detailGrp->add( &m_includeCellsWithInactiveNnc );
    detailGrp->add( &m_includeNoOverlapNnc );

    auto angleGrp = uiOrdering.addNewGroup( "Include Cells with the Following Angle Issues in Details" );
    angleGrp->add( &m_includeCellsMaxSideAngleAbove );
    angleGrp->addNewLabel( "(degrees)", { .newRow = false } );
    angleGrp->add( &m_includeCellsMinSideAngleBelow );
    angleGrp->addNewLabel( "(degrees)", { .newRow = false } );
    angleGrp->add( &m_includeCellsMaxTopAngleAbove );
    angleGrp->addNewLabel( "(degrees)", { .newRow = false } );
    angleGrp->add( &m_includeCellsMinTopAngleBelow );
    angleGrp->addNewLabel( "(degrees)", { .newRow = false } );

    auto columnGrp = uiOrdering.addNewGroup( "Include Cells Columns with the Following Angle Issues in Details" );

    columnGrp->add( &m_includeCellsPillarDeviationAbove );
    columnGrp->addNewLabel( "(degrees)", { .newRow = false } );

    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::exportToFile() const
{
    return m_exportToFile;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::showInDockView() const
{
    return m_showInDock;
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
bool RicExportGridQCReportUi::includeCellsWithNnc() const
{
    return m_includeCellsWithNnc;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeCellsWithInactiveNnc() const
{
    return m_includeCellsWithInactiveNnc;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicExportGridQCReportUi::includeNoOverlapNnc() const
{
    return m_includeNoOverlapNnc;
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
