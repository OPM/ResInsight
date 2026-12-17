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

#pragma once

#include "cafPdmUiFieldLabelEditorHandle.h"

#include <QCheckBox>
#include <QColor>
#include <QLabel>
#include <QPointer>
#include <QToolButton>
#include <QWidget>

namespace caf
{
//==================================================================================================
/// Editor for a field of type std::pair<bool, color>, shown as a check box and a button used to select the color. The
/// color can be changed when the check box is checked. See cafPdmFieldCvfColor for conversion between cvf::Color3f and
/// QColor.
//==================================================================================================
class PdmUiCheckBoxAndColorEditor : public PdmUiFieldLabelEditorHandle
{
    Q_OBJECT
    CAF_PDM_UI_FIELD_EDITOR_HEADER_INIT;

public:
    PdmUiCheckBoxAndColorEditor();
    ~PdmUiCheckBoxAndColorEditor() override {}

protected:
    QWidget* createEditorWidget( QWidget* parent ) override;
    void     configureAndUpdateUi( const QString& uiConfigName ) override;

protected slots:
    void slotCheckBoxClicked();
    void slotColorSelectionClicked();

private:
    void setColorOnWidget( const QColor& color );
    void setPairValueToField();

private:
    QColor                m_color;
    QPointer<QCheckBox>   m_checkBox;
    QPointer<QToolButton> m_colorSelectionButton;
    QPointer<QLabel>      m_colorPreviewLabel;
};

} // end namespace caf
