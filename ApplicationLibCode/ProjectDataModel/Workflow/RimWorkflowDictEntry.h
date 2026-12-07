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

#include "cafFilePath.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"

#include <QJsonValue>

//==================================================================================================
/// A key and value of a dict config field, shown as a row in the table of RimWorkflowDictBinding.
/// The value type is one of the types of RimWorkflowSchemaTools::dictValueType.
/// A row added in the table is not part of the value until a key is entered, while an empty key
/// of a row from a value (e.g. input.yaml) or with an entered key is a key.
//==================================================================================================
class RimWorkflowDictEntry : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RimWorkflowDictEntry();

    QString key() const;
    void    setKey( const QString& key );

    bool isKeyEntered() const;
    void setKeyEntered( bool isEntered );

    QString valueType() const;
    void    setValueType( const QString& valueType );

    QJsonValue value() const;
    void       setValue( const QJsonValue& value );

    bool isDuplicateKey() const;
    void setDuplicateKey( bool isDuplicate );

    bool isRemoveRequested() const;

protected:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void initAfterRead() override;

private:
    caf::PdmFieldHandle* valueField();

private:
    caf::PdmField<QString>       m_key;
    caf::PdmField<bool>          m_isKeyEntered;
    caf::PdmField<QString>       m_valueType;
    caf::PdmField<QString>       m_stringValue;
    caf::PdmField<caf::FilePath> m_pathValue;
    caf::PdmField<qint64>        m_intValue;
    caf::PdmField<double>        m_doubleValue;
    caf::PdmField<bool>          m_boolValue;
    caf::PdmField<bool>          m_remove;

    bool m_isDuplicateKey  = false;
    bool m_removeRequested = false;
};
