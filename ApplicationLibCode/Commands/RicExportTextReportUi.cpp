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

#include "RicExportTextReportUi.h"

#include "cafPdmUiCheckBoxEditor.h"
#include "cafPdmUiFilePathEditor.h"

CAF_PDM_SOURCE_INIT( RicExportTextReportUi, "RicExportTextReportUi" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RicExportTextReportUi::RicExportTextReportUi()
    : exportRequested( this )
{
    CAF_PDM_InitObject( "Export Text Report to File" );

    CAF_PDM_InitFieldNoDefault( &m_exportFileName, "ExportFileName", "Export File Name" );
    m_exportFileName.uiCapability()->setAttribute( caf::PdmUiFilePathEditor::Keys::SELECT_SAVE_FILE_NAME, true );
    m_exportFileName.uiCapability()->setAttribute( caf::PdmUiFilePathEditor::Keys::FILE_SELECTION_FILTER,
                                                   QString( "Text files (*.txt *.TXT);;All files (*.*)" ) );

    CAF_PDM_InitField( &m_includeDetails, "IncludeDetails", true, "Include Details in Exported Report" );

    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_includeDetails );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RicExportTextReportUi::~RicExportTextReportUi()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportTextReportUi::setExportFileName( QString fileName )
{
    m_exportFileName = caf::FilePath( fileName );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RicExportTextReportUi::exportFileName() const
{
    return m_exportFileName().path();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicExportTextReportUi::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    uiOrdering.addNewLabel( "" );
    uiOrdering.addNewLabel( "" );
    uiOrdering.add( &m_exportFileName );
    uiOrdering.addNewButton( "Export", [this]() { exportRequested.send( { exportFileName(), m_includeDetails() } ); }, { .newRow = false } );
    uiOrdering.add( &m_includeDetails );

    uiOrdering.skipRemainingFields( true );
}
