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

#include <QString>
#include <QStringList>

#include "cafPdmUiPropertyView.h"
#include "cafSignal.h"

#include <QWidget>

#include <memory>

class QTextEdit;
class QTabWidget;
class RicExportTextReportUi;

//==================================================================================================
/// Shows report data from a RiaReportDataProducer as tables, with one tab per report section. The
/// data can be copied or exported as CSV or plain text.
//==================================================================================================
class RiuTextReportWindow : public QWidget, public caf::SignalObserver
{
    Q_OBJECT

public:
    explicit RiuTextReportWindow( QWidget* parent = nullptr );
    ~RiuTextReportWindow() override;

    void showReport( QStringList& reportSummary, QStringList& reportDetails, QString defaultExportFileName );
    void resetReport();

    void onExportRequested( const caf::SignalEmitter* emitter, std::pair<QString, bool> filenameAndDetails );

private:
    QTextEdit*                              m_reportSummaryTextEdit;
    QTextEdit*                              m_reportDetailsTextEdit;
    QTabWidget*                             m_tabWidget;
    std::unique_ptr<caf::PdmUiPropertyView> m_pdmUiPropertyView;
    std::unique_ptr<RicExportTextReportUi>  m_textReportUi;
};
