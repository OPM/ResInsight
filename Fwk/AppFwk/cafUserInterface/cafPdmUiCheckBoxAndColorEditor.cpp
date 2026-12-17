//##################################################################################################
//
//   Custom Visualization Core library
//   Copyright (C) 2026 Ceetron Solutions AS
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

#include "cafPdmUiCheckBoxAndColorEditor.h"

#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmUiColorEditor.h"
#include "cafPdmUiFieldEditorHandle.h"

#include <QApplication>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QList>
#include <QVariant>

namespace caf
{
CAF_PDM_UI_FIELD_EDITOR_SOURCE_INIT( PdmUiCheckBoxAndColorEditor );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
PdmUiCheckBoxAndColorEditor::PdmUiCheckBoxAndColorEditor()
{
    m_color = QColor::Invalid;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiCheckBoxAndColorEditor::configureAndUpdateUi( const QString& uiConfigName )
{
    CAF_ASSERT( !m_checkBox.isNull() );
    CAF_ASSERT( !m_label.isNull() );

    PdmUiFieldEditorHandle::updateLabelFromField( m_label, uiConfigName );

    m_checkBox->setToolTip( uiField()->uiToolTip( uiConfigName ) );
    m_colorSelectionButton->setToolTip( uiField()->uiToolTip( uiConfigName ) );

    bool   isChecked = false;
    QColor color;

    // A pair is converted into a list of QVariant by pdmToVariant(const std::pair<T,U>&)
    auto variantValue = uiField()->uiValue();
    if ( variantValue.canConvert<QList<QVariant>>() )
    {
        QList<QVariant> lst = variantValue.toList();
        if ( lst.size() == 2 )
        {
            isChecked = lst[0].toBool();
            color     = lst[1].value<QColor>();
        }
    }

    m_checkBox->blockSignals( true );
    m_checkBox->setChecked( isChecked );
    m_checkBox->blockSignals( false );

    setColorOnWidget( color );

    bool isReadOnly = uiField()->isUiReadOnly( uiConfigName );
    m_checkBox->setDisabled( isReadOnly );
    m_colorSelectionButton->setDisabled( isReadOnly || !isChecked );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QWidget* PdmUiCheckBoxAndColorEditor::createEditorWidget( QWidget* parent )
{
    auto* containerWidget = new QWidget( parent );

    m_checkBox = new QCheckBox( "", containerWidget );
    connect( m_checkBox, SIGNAL( clicked() ), this, SLOT( slotCheckBoxClicked() ) );

    m_colorSelectionButton = new QToolButton( containerWidget );
    m_colorSelectionButton->setObjectName( "ColorSelectionButton" );
    m_colorSelectionButton->setSizePolicy( QSizePolicy( QSizePolicy::Preferred, QSizePolicy::Preferred ) );

    auto* buttonLayout = new QHBoxLayout;
    m_colorSelectionButton->setLayout( buttonLayout );
    buttonLayout->setContentsMargins( QMargins( 3, 3, 3, 3 ) );

    m_colorPreviewLabel = new QLabel( m_colorSelectionButton );
    m_colorPreviewLabel->setObjectName( "ColorPreviewLabel" );
    m_colorPreviewLabel->setText( QLatin1String( "..." ) );
    m_colorPreviewLabel->setAlignment( Qt::AlignCenter );
    buttonLayout->addWidget( m_colorPreviewLabel );

    QFontMetrics fontMetrics( QApplication::font() );
    m_colorSelectionButton->setMinimumWidth( fontMetrics.boundingRect( m_colorPreviewLabel->text() ).width() + 15 );

    connect( m_colorSelectionButton, SIGNAL( clicked() ), this, SLOT( slotColorSelectionClicked() ) );

    auto* layout = new QHBoxLayout;
    layout->addWidget( m_checkBox );
    layout->addItem( new QSpacerItem( 0, 0, QSizePolicy::Expanding, QSizePolicy::Ignored ) );
    layout->addWidget( m_colorSelectionButton );
    layout->setContentsMargins( 0, 0, 0, 0 );

    containerWidget->setLayout( layout );

    return containerWidget;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiCheckBoxAndColorEditor::slotCheckBoxClicked()
{
    setPairValueToField();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiCheckBoxAndColorEditor::slotColorSelectionClicked()
{
    QColor newColor = PdmUiColorEditor::getColor( m_color );
    if ( newColor.isValid() && newColor != m_color )
    {
        setColorOnWidget( newColor );
        setPairValueToField();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiCheckBoxAndColorEditor::setPairValueToField()
{
    QList<QVariant> pairValue;
    pairValue.push_back( m_checkBox->isChecked() );
    pairValue.push_back( m_color );

    setValueToField( QVariant( pairValue ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiCheckBoxAndColorEditor::setColorOnWidget( const QColor& color )
{
    if ( m_color == color ) return;

    m_color = color;

    if ( !color.isValid() )
    {
        m_colorPreviewLabel->setStyleSheet( "" );
        return;
    }

    QString styleTemplate = "QLabel#ColorPreviewLabel { background-color: %1; color: %1; border: 1px solid black; }";
    m_colorPreviewLabel->setStyleSheet( styleTemplate.arg( m_color.name() ) );
}

} // end namespace caf
