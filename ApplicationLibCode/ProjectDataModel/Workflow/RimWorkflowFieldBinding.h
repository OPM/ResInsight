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

#pragma once

#include "RimWorkflowConfigField.h"

#include "cafPdmField.h"
#include "cafPdmObject.h"

#include <QJsonValue>

class QJsonObject;

class RimWorkflowFieldBinding : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RimWorkflowFieldBinding();

    QString fieldName() const;
    void    setFieldName( const QString& name );
    void    setDescription( const QString& description );
    void    setRequired( bool required );

    virtual void       applySchema( const QJsonObject& fieldSchema );
    virtual void       applyConfigField( const RimWorkflowConfigField& field );
    virtual QJsonValue toJsonValue() const = 0;
    virtual bool       isObjectReference() const;
    virtual bool       isExplicitNull() const;
    virtual QString    displayValue() const;

    QJsonValue inheritedDefault() const;
    void       setInheritedDefault( const QJsonValue& value );
    bool       hasInheritedValue() const;
    bool       hasOwnValue() const;

    virtual caf::PdmFieldHandle* valueField() = 0;
    virtual void                 appendUiItems( caf::PdmUiOrdering& uiOrdering );

protected:
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;

    bool hasValue() const;
    void setHasValue( bool hasValue );
    void notifyValueChangedByUi( bool hasValue = true );

    caf::PdmField<QString> m_fieldName;
    caf::PdmField<QString> m_description;
    caf::PdmField<bool>    m_required;
    caf::PdmField<bool>    m_hasValue;
    caf::PdmField<QString> m_inheritedDefault;
};
