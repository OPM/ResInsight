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
#pragma once

#include "cafClassTypeName.h"
#include "cafFactory.h"
#include "cafPdmUiEditorHandle.h"

#include <QPoint>

class QAction;
class QLabel;

namespace caf
{
//==================================================================================================
/// Macros helping in development of PDM UI editors
//==================================================================================================

/// CAF_PDM_UI_FIELD_EDITOR_HEADER_INIT assists the factory used when creating editors
/// Place this in the header file inside the class definition of your PdmUiEditor

#define CAF_PDM_UI_FIELD_EDITOR_HEADER_INIT \
public:                                     \
    static QString uiEditorTypeName()

/// CAF_PDM_UI_FIELD_EDITOR_SOURCE_INIT implements editorTypeName() and registers the field editor in the field editor
/// factory Place this in the cpp file, preferably above the constructor

#define CAF_PDM_UI_FIELD_EDITOR_SOURCE_INIT( EditorClassName ) \
    QString EditorClassName::uiEditorTypeName()                \
    {                                                          \
        return #EditorClassName;                               \
    }                                                          \
    CAF_FACTORY_REGISTER( caf::PdmUiFieldEditorHandle, EditorClassName, QString, EditorClassName::uiEditorTypeName() )

/// CAF_PDM_UI_REGISTER_DEFAULT_FIELD_EDITOR registers what default editor to use with a field of a certain type
/// Place this in the cpp file, preferably above the constructor

#define CAF_PDM_UI_REGISTER_DEFAULT_FIELD_EDITOR( EditorClassName, TypeName )                                                  \
    CAF_FACTORY_REGISTER( caf::PdmUiFieldEditorHandle, EditorClassName, QString, qStringTypeName( caf::PdmField<TypeName> ) ); \
    CAF_FACTORY_REGISTER2( caf::PdmUiFieldEditorHandle,                                                                        \
                           EditorClassName,                                                                                    \
                           QString,                                                                                            \
                           qStringTypeName( caf::PdmProxyValueField<TypeName> ) )

class PdmFieldHandle;
class PdmUiGroup;
class PdmUiFieldHandle;

//==================================================================================================
/// Abstract class to handle editors of PdmFields
//==================================================================================================

class PdmUiFieldEditorHandle : public PdmUiEditorHandle
{
    Q_OBJECT
public:
    PdmUiFieldEditorHandle();
    ~PdmUiFieldEditorHandle() override;

    PdmUiFieldHandle* uiField();
    void              setUiField( PdmUiFieldHandle* uiFieldHandle );

    void     createWidgets( QWidget* parent );
    QWidget* combinedWidget();
    QWidget* editorWidget();
    QWidget* labelWidget();
    QMargins labelContentMargins() const;
    int      rowStretchFactor() const;

    /// True if this editor occupies the bottom-most row of the entire form. Editors that can grow
    /// vertically may use this to fill the remaining space instead of being constrained to a height hint.
    void setIsInLastFormRow( bool isLast );
    bool isInLastFormRow() const;

    void updateValidationState();

protected: // Virtual interface to override
    /// Implement one of these, or both editor and label. The widgets will be used in the parent layout according to
    /// being "Label" Editor" or a single combined widget.

    virtual QWidget* createCombinedWidget( QWidget* parent );
    virtual QWidget* createEditorWidget( QWidget* parent );
    virtual QWidget* createLabelWidget( QWidget* parent );

    void setValueToField( const QVariant& value );

    void             updateLabelFromField( QLabel* label, const QString& uiConfigName = "" ) const;
    virtual QMargins calculateLabelContentMargins() const;
    virtual bool     isMultiRowEditor() const;

    void updateEditorState() override;
    void applyValidationStyling( QWidget* widget, const QString& errorMessage );

    virtual void updateContextMenuPolicy();

protected slots:
    virtual void customMenuRequested( const QPoint& pos );

private:
    QPointer<QWidget> m_combinedWidget;
    QPointer<QWidget> m_editorWidget;
    QPointer<QWidget> m_labelWidget;
    QPointer<QAction> m_validationErrorAction;
    bool              m_isInLastFormRow = true;
};

//==================================================================================================
/// Abstract base class to handle special editor dependent attributes
//==================================================================================================

class PdmUiEditorAttribute
{
public:
    PdmUiEditorAttribute() {}
    virtual ~PdmUiEditorAttribute() {}
};

} // End of namespace caf
