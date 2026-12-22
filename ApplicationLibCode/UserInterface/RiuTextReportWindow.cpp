/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RiuTextReportWindow.h"

#include "RiaLogging.h"

#include "RicExportTextReportUi.h"

#include <QContextMenuEvent>
#include <QFile>
#include <QFont>
#include <QInputDialog>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QShortcut>
#include <QTabWidget>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWidget>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Helper widget class that adds find text to qtextedit
//--------------------------------------------------------------------------------------------------
class TextEditWithFind : public QTextEdit
{
public:
    using QTextEdit::QTextEdit;

    TextEditWithFind( QWidget* parent = nullptr )
        : QTextEdit( parent )
    {
        auto* findShortcut = new QShortcut( QKeySequence::Find, this );
        findShortcut->setContext( Qt::WidgetWithChildrenShortcut );
        connect( findShortcut, &QShortcut::activated, this, &TextEditWithFind::findText );
        auto* nextShortcut = new QShortcut( QKeySequence( Qt::Key_F3 ), this );
        nextShortcut->setContext( Qt::WidgetWithChildrenShortcut );
        connect( nextShortcut, &QShortcut::activated, this, &TextEditWithFind::findNext );
        auto* previousShortcut = new QShortcut( QKeySequence( Qt::SHIFT | Qt::Key_F3 ), this );
        previousShortcut->setContext( Qt::WidgetWithChildrenShortcut );
        connect( previousShortcut, &QShortcut::activated, this, &TextEditWithFind::findPrevious );
    }

    void findText()
    {
        bool ok = false;

        QString selectedText = textCursor().selectedText();

        QString text =
            QInputDialog::getText( this, "Find", "Search text:", QLineEdit::Normal, selectedText.isEmpty() ? m_searchText : selectedText, &ok );

        if ( ok && !text.isEmpty() )
        {
            m_searchText = text;
            findNext();
        }
    }

    void findNext() { findWithWrap( false ); }
    void findPrevious() { findWithWrap( true ); }

protected:
    void contextMenuEvent( QContextMenuEvent* event ) override
    {
        // get default menu
        QMenu* menu = createStandardContextMenu();
        // add find operations
        menu->addSeparator();
        menu->addAction( "Find...", this, &TextEditWithFind::findText );
        QAction* nextAction     = menu->addAction( "Find Next", this, &TextEditWithFind::findNext );
        QAction* previousAction = menu->addAction( "Find Previous", this, &TextEditWithFind::findPrevious );
        nextAction->setEnabled( !m_searchText.isEmpty() );
        previousAction->setEnabled( !m_searchText.isEmpty() );

        menu->exec( event->globalPos() );
        delete menu;
    }

private:
    void findWithWrap( bool backward )
    {
        if ( m_searchText.isEmpty() ) return;

        QTextDocument::FindFlags flags;
        if ( backward ) flags |= QTextDocument::FindBackward;

        // wrap around if not found
        if ( !find( m_searchText, flags ) )
        {
            QTextCursor cursor = textCursor();
            cursor.movePosition( backward ? QTextCursor::End : QTextCursor::Start );
            setTextCursor( cursor );
            find( m_searchText, flags );
        }
    }

private:
    QString m_searchText;
};

} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuTextReportWindow::RiuTextReportWindow( QWidget* parent )
    : QWidget( parent )
{
    m_textReportUi = std::make_unique<RicExportTextReportUi>();

    m_reportSummaryTextEdit = new TextEditWithFind( this );
    m_reportSummaryTextEdit->setReadOnly( true );
    m_reportSummaryTextEdit->setLineWrapMode( QTextEdit::NoWrap );

    m_reportDetailsTextEdit = new TextEditWithFind( this );
    m_reportDetailsTextEdit->setReadOnly( true );
    m_reportDetailsTextEdit->setLineWrapMode( QTextEdit::NoWrap );

    QFont font;
    font.setStyleHint( QFont::Monospace );
    font.setFamily( "monospace" );
    m_reportSummaryTextEdit->setFont( font );
    m_reportDetailsTextEdit->setFont( font );

    m_tabWidget = new QTabWidget( this );
    m_tabWidget->addTab( m_reportSummaryTextEdit, "Summary" );
    m_tabWidget->addTab( m_reportDetailsTextEdit, "Details" );

    m_pdmUiPropertyView = std::make_unique<caf::PdmUiPropertyView>( this );
    m_pdmUiPropertyView->setUiConfigurationName( "" );

    m_tabWidget->addTab( m_pdmUiPropertyView.get(), "Export" );
    m_pdmUiPropertyView->showProperties( m_textReportUi.get() );

    m_textReportUi->exportRequested.connect( this, &RiuTextReportWindow::onExportRequested );

    m_tabWidget->setCurrentIndex( 0 );

    auto mainLayout = new QVBoxLayout( this );
    mainLayout->setContentsMargins( 4, 4, 4, 4 );
    mainLayout->setSpacing( 4 );

    mainLayout->addWidget( m_tabWidget );

    setLayout( mainLayout );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuTextReportWindow::~RiuTextReportWindow()
{
    m_pdmUiPropertyView->showProperties( nullptr );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuTextReportWindow::showReport( QStringList& reportSummary, QStringList& reportDetails, QString defaultExportFileName )
{
    m_reportSummaryTextEdit->setText( reportSummary.join( "\n" ) );
    m_reportDetailsTextEdit->setText( reportDetails.join( "\n" ) );
    m_textReportUi->setExportFileName( defaultExportFileName );
    m_textReportUi->updateConnectedEditors();
    m_tabWidget->setCurrentIndex( 0 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuTextReportWindow::resetReport()
{
    QStringList emptyList;
    showReport( emptyList, emptyList, "" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuTextReportWindow::onExportRequested( const caf::SignalEmitter* emitter, std::pair<QString, bool> filenameAndDetails )
{
    auto [filename, includeDetails] = filenameAndDetails;

    // Open file for writing
    QFile file( filename );
    if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) )
    {
        RiaLogging::error( "Error opening file for writing - " + filename.toStdString() );
        return;
    }

    // Write text to file
    QTextStream out( &file );
    out << m_reportSummaryTextEdit->toPlainText() << '\n';

    if ( includeDetails )
    {
        out << m_reportDetailsTextEdit->toPlainText() << '\n';
    }
    file.close();

    RiaLogging::info( "Text Report exported to: " + filename.toStdString() );
}
