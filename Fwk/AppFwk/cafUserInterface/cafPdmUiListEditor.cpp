//##################################################################################################
//
//   Custom Visualization Core library
//   Copyright (C) 2011-2013 Ceetron AS
//
//   This library may be used under the terms of either the GNU General Public License or
//   the GNU Lesser General Public License as follows:
//
//   GNU General Public License Usage
//   This library is free software: you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation, either version 3 of the License, or
//   (at your option) any later version.
//
//   This library is distributed in the hope that it will be useful, but WITHOUT ANY
//   WARRANTY; without even the implied warranty of MERCHANTABILITY or
//   FITNESS FOR A PARTICULAR PURPOSE.
//
//   See the GNU General Public License at <<http://www.gnu.org/licenses/gpl.html>>
//   for more details.
//
//   GNU Lesser General Public License Usage
//   This library is free software; you can redistribute it and/or modify
//   it under the terms of the GNU Lesser General Public License as published by
//   the Free Software Foundation; either version 2.1 of the License, or
//   (at your option) any later version.
//
//   This library is distributed in the hope that it will be useful, but WITHOUT ANY
//   WARRANTY; without even the implied warranty of MERCHANTABILITY or
//   FITNESS FOR A PARTICULAR PURPOSE.
//
//   See the GNU Lesser General Public License at <<http://www.gnu.org/licenses/lgpl-2.1.html>>
//   for more details.
//
//##################################################################################################

#include "cafPdmUiListEditor.h"

#include "cafPdmField.h"
#include "cafPdmLogging.h"
#include "cafPdmObject.h"
#include "cafPdmUiDefaultObjectEditor.h"
#include "cafPdmUiFieldEditorHandle.h"

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QClipboard>
#include <QDebug>
#include <QEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QStringListModel>
#include <QTimer>

//==================================================================================================
/// Helper class used to override flags to disable editable items
//==================================================================================================
class MyStringListModel : public QStringListModel
{
public:
    explicit MyStringListModel( QObject* parent = nullptr )
        : QStringListModel( parent )
        , m_isItemsEditable( false )
    {
    }

    Qt::ItemFlags flags( const QModelIndex& index ) const override
    {
        if ( m_isItemsEditable )
            return Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable;
        else
            return Qt::ItemIsSelectable | Qt::ItemIsEnabled;
    }

    void setItemsEditable( bool isEditable ) { m_isItemsEditable = isEditable; }

    void setIcons( const QList<QIcon>& icons ) { m_icons = icons; }

    QVariant data( const QModelIndex& index, int role ) const override
    {
        if ( role == Qt::DecorationRole )
        {
            if ( index.isValid() && index.row() < m_icons.size() && !m_icons[index.row()].isNull() )
            {
                return m_icons[index.row()];
            }
            return QVariant();
        }
        return QStringListModel::data( index, role );
    }

private:
    bool         m_isItemsEditable;
    QList<QIcon> m_icons;
};

//==================================================================================================
/// Helper class used to control height of size hint
//==================================================================================================
class QListViewHeightHint : public QListView
{
public:
    explicit QListViewHeightHint( QWidget* parent = nullptr )
        : m_heightHint( -1 )
    {
    }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    QSize sizeHint() const override
    {
        QSize mySize = QListView::sizeHint();

        if ( m_heightHint > 0 )
        {
            mySize.setHeight( m_heightHint );
        }

        return mySize;
    }

    //--------------------------------------------------------------------------------------------------
    ///
    //--------------------------------------------------------------------------------------------------
    void setHeightHint( int heightHint ) { m_heightHint = heightHint; }

private:
    int m_heightHint;
};

namespace caf
{
//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
CAF_PDM_UI_FIELD_EDITOR_SOURCE_INIT( PdmUiListEditor );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
PdmUiListEditor::PdmUiListEditor()
    : m_isEditOperationsAvailable( true )
    , m_optionItemCount( 0 )
    , m_isScrollToItemAllowed( true )
    , m_useInternalContextMenu( true )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
PdmUiListEditor::~PdmUiListEditor()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::configureAndUpdateUi( const QString& uiConfigName )
{
    // TODO: Fix CAF_ASSERT( here when undoing in testapp
    // See PdmUiComboBoxEditor for pattern
    // This might also apply to other editors

    CAF_ASSERT( !m_listView.isNull() );
    CAF_ASSERT( !m_label.isNull() );
    CAF_ASSERT( m_listView->selectionModel() );

    PdmUiFieldEditorHandle::updateLabelFromField( m_label, uiConfigName );

    m_listView->setEnabled( !uiField()->isUiReadOnly( uiConfigName ) );
    m_listView->setToolTip( uiField()->uiToolTip( uiConfigName ) );

    QList<PdmOptionItemInfo> options = uiField()->valueOptions();
    m_optionItemCount                = options.size();
    if ( !options.empty() || uiField()->isUiReadOnly( uiConfigName ) )
    {
        m_isEditOperationsAvailable = false;
    }
    else
    {
        m_isEditOperationsAvailable = true;
    }

    uiField()->validateAttributes( "PdmUiListEditor", SUPPORTED_ATTRIBUTES, uiConfigName );

    const int     heightHint = uiField()->attribute<int>( Keys::HEIGHT_HINT, uiConfigName ).value_or( 2000 );
    const QString qssState   = uiField()->attribute<QString>( Keys::QSS_STATE, uiConfigName ).value_or( QString() );
    const bool    allowHorizontalScrollBar =
        uiField()->attribute<bool>( Keys::ALLOW_HORIZONTAL_SCROLL_BAR, uiConfigName ).value_or( true );

    m_listView->setHeightHint( heightHint );
    if ( !allowHorizontalScrollBar )
    {
        m_listView->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    }

    m_listView->setProperty( "state", qssState );
    m_listView->style()->unpolish( m_listView );
    m_listView->style()->polish( m_listView );

    MyStringListModel* strListModel = dynamic_cast<MyStringListModel*>( m_model.data() );

    CAF_ASSERT( strListModel );

    if ( !options.isEmpty() )
    {
        strListModel->setItemsEditable( false );
        QModelIndex currentItem = m_listView->selectionModel()->currentIndex();
        QStringList texts       = PdmOptionItemInfo::extractUiTexts( options );

        QList<QIcon> icons;
        for ( const auto& option : options )
        {
            auto icon = option.icon();
            icons.push_back( icon ? *icon : QIcon() );
        }
        strListModel->setIcons( icons );

        if ( auto iconSize = uiField()->attribute<QSize>( Keys::ICON_SIZE, uiConfigName ) )
        {
            m_listView->setIconSize( *iconSize );
        }
        strListModel->setStringList( texts );

        QVariant fieldValue = uiField()->uiValue();
        if ( fieldValue.metaType().id() == QMetaType::Int || fieldValue.metaType().id() == QMetaType::UInt )
        {
            int col = 0;
            int row = uiField()->uiValue().toInt();

            QModelIndex mi = strListModel->index( row, col );

            m_listView->selectionModel()->blockSignals( true );
            m_listView->setSelectionMode( QAbstractItemView::SingleSelection );
            if ( row >= 0 )
            {
                m_listView->selectionModel()->select( mi, QItemSelectionModel::SelectCurrent );
                m_listView->selectionModel()->setCurrentIndex( mi, QItemSelectionModel::SelectCurrent );
            }
            else // A negative value (Undefined UInt ) is interpreted as no selection
            {
                m_listView->selectionModel()->clearSelection();
            }

            m_listView->selectionModel()->blockSignals( false );
        }
        else if ( fieldValue.metaType().id() == QMetaType::QVariantList )
        {
            QList<QVariant> valuesSelectedInField = fieldValue.toList();
            QItemSelection  selection;

            for ( int i = 0; i < valuesSelectedInField.size(); ++i )
            {
                QModelIndex mi = strListModel->index( valuesSelectedInField[i].toInt(), 0 );
                selection.append( QItemSelectionRange( mi ) );
            }

            m_listView->selectionModel()->blockSignals( true );

            m_listView->setSelectionMode( QAbstractItemView::ExtendedSelection );
            m_listView->selectionModel()->select( selection, QItemSelectionModel::Select );
            m_listView->selectionModel()->setCurrentIndex( currentItem, QItemSelectionModel::Current );

            m_listView->selectionModel()->blockSignals( false );
        }
    }
    else
    {
        m_listView->selectionModel()->blockSignals( true );

        QItemSelection selection   = m_listView->selectionModel()->selection();
        QModelIndex    currentItem = m_listView->selectionModel()->currentIndex();
        QVariant       fieldValue  = uiField()->uiValue();
        QStringList    texts       = fieldValue.toStringList();
        texts.push_back( "" );
        strListModel->setIcons( {} );
        strListModel->setStringList( texts );

        strListModel->setItemsEditable( true );

        m_listView->setSelectionMode( QAbstractItemView::ExtendedSelection );
        m_listView->selectionModel()->select( selection, QItemSelectionModel::Select );
        m_listView->selectionModel()->setCurrentIndex( currentItem, QItemSelectionModel::Current );

        m_listView->selectionModel()->blockSignals( false );
    }

    QTimer::singleShot( 150, this, SLOT( slotScrollToSelectedItem() ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QWidget* PdmUiListEditor::createEditorWidget( QWidget* parent )
{
    m_listView = new QListViewHeightHint( parent );

    m_model = new MyStringListModel( m_listView );
    m_listView->setModel( m_model );
    m_listView->setContextMenuPolicy( Qt::ContextMenuPolicy::CustomContextMenu );

    connect( m_listView->selectionModel(),
             SIGNAL( selectionChanged( const QItemSelection&, const QItemSelection& ) ),
             this,
             SLOT( slotSelectionChanged( const QItemSelection&, const QItemSelection& ) ) );
    connect( m_model,
             SIGNAL( dataChanged( const QModelIndex&, const QModelIndex& ) ),
             this,
             SLOT( slotListItemEdited( const QModelIndex&, const QModelIndex& ) ) );

    // Used to track key press
    m_listView->installEventFilter( this );

    // Used to track mouse events
    m_listView->viewport()->installEventFilter( this );

    return m_listView;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::slotSelectionChanged( const QItemSelection& selected, const QItemSelection& deselected )
{
    if ( m_optionItemCount == 0 ) return;

    m_isScrollToItemAllowed = false;

    QVariant fieldValue = uiField()->uiValue();
    if ( fieldValue.metaType().id() == QMetaType::Int || fieldValue.metaType().id() == QMetaType::UInt )
    {
        // NOTE : Workaround for update issue seen on RHEL6 with Qt 4.6.2
        // An invalid call to setSelection() from QAbstractItemView::keyPressEvent() causes the stepping using arrow
        // keys in a single selection list to not work as expected.
        //
        // See also https://github.com/OPM/ResInsight/issues/879
        //
        // WORKAROUND : The list view is in single selection mode, and the selection is set based on current index
        m_listView->selectionModel()->select( m_listView->currentIndex(), QItemSelectionModel::SelectCurrent );

        QModelIndexList idxList = m_listView->selectionModel()->selectedIndexes();
        if ( !idxList.empty() )
        {
            if ( idxList[0].row() < m_optionItemCount )
            {
                this->setValueToField( QVariant( static_cast<unsigned int>( idxList[0].row() ) ) );
            }
        }
    }
    else if ( fieldValue.metaType().id() == QMetaType::QVariantList )
    {
        QModelIndexList idxList = m_listView->selectionModel()->selectedIndexes();

        QList<QVariant> valuesSelectedInField = fieldValue.toList();

        if ( idxList.size() == 1 && valuesSelectedInField.size() == 1 )
        {
            // NOTE : Workaround for update issue seen on RHEL6 with Qt 4.6.2
            // An invalid call to setSelection() from QAbstractItemView::keyPressEvent() causes the stepping using arrow
            // keys in a multi selection list to not work as expected.
            //
            // See also https://github.com/OPM/ResInsight/issues/879
            //
            // WORKAROUND : The list view has one or none items selected, manually set the selection from current index
            m_listView->selectionModel()->select( m_listView->currentIndex(), QItemSelectionModel::SelectCurrent );

            // Update the list of indexes after selection has been modified
            idxList = m_listView->selectionModel()->selectedIndexes();
        }

        QList<QVariant> valuesToSetInField;
        for ( int i = 0; i < idxList.size(); ++i )
        {
            if ( idxList[i].row() < m_optionItemCount )
            {
                valuesToSetInField.push_back( QVariant( static_cast<unsigned int>( idxList[i].row() ) ) );
            }
        }

        this->setValueToField( valuesToSetInField );
    }

    m_isScrollToItemAllowed = true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::slotListItemEdited( const QModelIndex&, const QModelIndex& )
{
    CAF_ASSERT( m_isEditOperationsAvailable );

    QStringList uiList = m_model->stringList();

    trimAndSetValuesToField( uiList );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::slotScrollToSelectedItem() const
{
    if ( m_isScrollToItemAllowed )
    {
        QModelIndex mi = m_listView->currentIndex();
        if ( mi.isValid() )
        {
            m_listView->scrollTo( mi );
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString PdmUiListEditor::contentAsString() const
{
    QString str;

    if ( m_model )
    {
        QStringList uiList = m_model->stringList();

        str = uiList.join( "\n" );
    }

    return str;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::pasteFromString( const QString& content )
{
    QStringList strList = content.split( "\n" );

    trimAndSetValuesToField( strList );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::trimAndSetValuesToField( const QStringList& stringList )
{
    QStringList result;
    for ( const auto& str : stringList )
    {
        if ( str != "" && str != " " ) result += str;
    }

    this->setValueToField( result );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool PdmUiListEditor::eventFilter( QObject* object, QEvent* event )
{
    if ( !m_listView )
    {
        return false;
    }
    if ( object == m_listView->viewport() && event->type() == QEvent::MouseMove )
    {
        QMouseEvent* mouseEvent = dynamic_cast<QMouseEvent*>( event );
        if ( mouseEvent )
        {
            if ( mouseEvent->buttons() & Qt::LeftButton && mouseEvent->modifiers() & Qt::ControlModifier )
            {
                // When Ctrl button is pressed, left mouse button is pressed, and the mouse is moving,
                // a possible bug in Qt is observed causing the selection to end up with single item selection
                // When returning here without doing anything, system behaves as expected

                // NOTE: The mouse event is handled by the viewport() of the list view, not the list view itself

                return true;
            }
        }
    }

    if ( object == m_listView && event->type() == QEvent::KeyPress )
    {
        QKeyEvent* keyEv = static_cast<QKeyEvent*>( event );

        if ( m_isEditOperationsAvailable )
        {
            if ( keyEv->key() == Qt::Key_Delete || keyEv->key() == Qt::Key_Backspace )
            {
                QModelIndexList idxList      = m_listView->selectionModel()->selectedIndexes();
                bool            isAnyDeleted = false;
                while ( !idxList.empty() )
                {
                    m_model->removeRow( idxList[0].row() );
                    idxList      = m_listView->selectionModel()->selectedIndexes();
                    isAnyDeleted = true;
                }

                if ( isAnyDeleted )
                {
                    QStringList uiList = m_model->stringList();

                    trimAndSetValuesToField( uiList );
                }
                return true;
            }
        }

        if ( keyEv->modifiers() & Qt::ControlModifier )
        {
            if ( keyEv->key() == Qt::Key_C )
            {
                return copyContent();
            }
            else if ( m_isEditOperationsAvailable && keyEv->key() == Qt::Key_V )
            {
                return pasteContent();
            }
        }
    }

    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool PdmUiListEditor::isMultiRowEditor() const
{
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool PdmUiListEditor::copyContent() const
{
    QClipboard* clipboard = QApplication::clipboard();
    if ( clipboard )
    {
        QString content = contentAsString();
        clipboard->setText( content );
        return true;
    }
    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool PdmUiListEditor::pasteContent()
{
    QClipboard* clipboard = QApplication::clipboard();
    if ( m_isEditOperationsAvailable && clipboard != nullptr )
    {
        QString content = clipboard->text();
        pasteFromString( content );
        return true;
    }
    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::customMenuRequested( const QPoint& pos )
{
    // forward to base class if not our internal menu should be used
    if ( !m_useInternalContextMenu )
    {
        PdmUiFieldLabelEditorHandle::customMenuRequested( pos );
        return;
    }

    // build a custom menu with copy, paste and delete
    QAction pasteAction( "Paste\t(Ctrl-V)", m_listView );
    connect( &pasteAction, &QAction::triggered, [this]() { pasteContent(); } );

    QAction copyAction( "Copy All\t(Ctrl-C)", m_listView );
    connect( &copyAction, &QAction::triggered, [this]() { copyContent(); } );

    QAction deleteAction( "Delete All", m_listView );
    connect( &deleteAction,
             &QAction::triggered,
             [this]()
             {
                 if ( m_isEditOperationsAvailable )
                 {
                     m_model->removeRows( 0, m_model->rowCount() );
                     QStringList uiList = m_model->stringList();
                     trimAndSetValuesToField( uiList );
                 }
             } );

    QMenu menu;
    menu.addAction( &pasteAction );
    menu.addAction( &copyAction );
    menu.addSeparator();
    menu.addAction( &deleteAction );

    if ( !menu.actions().empty() )
    {
        QPoint globalPos = m_listView->viewport()->mapToGlobal( pos );
        menu.exec( globalPos );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiListEditor::updateContextMenuPolicy()
{
    if ( m_listView.isNull() ) return;

    // we always use a custom context menu, check if we should use our internal context
    // menu or the one provided by the field
    PdmUiFieldHandle* field  = uiField();
    m_useInternalContextMenu = !( field && field->isCustomContextMenuEnabled() );
    m_listView->setContextMenuPolicy( Qt::CustomContextMenu );
}

} // end namespace caf
