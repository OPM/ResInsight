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

#include "RimWorkflowFieldBinding.h"

#include "cafPdmChildArrayField.h"

class RimWorkflowDictEntry;

//==================================================================================================
/// A dict config field with plain values, e.g. dict[str, Path], edited as a table of keys and values.
/// An Optional dict can be set to None, which keeps the rows until None is cleared.
/// A value that is not a dict, e.g. from input.yaml, is kept as it is until the rows are edited.
//==================================================================================================
class RimWorkflowDictBinding : public RimWorkflowFieldBinding
{
    CAF_PDM_HEADER_INIT;

public:
    RimWorkflowDictBinding();

    void       applyConfigField( const RimWorkflowConfigField& field ) override;
    QJsonValue toJsonValue() const override;
    bool       isExplicitNull() const override;
    bool       isObjectReference() const override;
    QString    displayValue() const override;

    caf::PdmFieldHandle* valueField() override;
    void                 appendUiItems( caf::PdmUiOrdering& uiOrdering ) override;

    std::vector<RimWorkflowDictEntry*> entries() const;
    RimWorkflowDictEntry*              addEntry( const QString& key, const QJsonValue& value );
    RimWorkflowDictEntry*              addEntryByUi();
    void                               removeEntryByUi( RimWorkflowDictEntry* entry );

protected:
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void childFieldChangedByUi( const caf::PdmFieldHandle* changedChildField ) override;
    void initAfterRead() override;

private:
    bool entriesAreValue() const;
    void updateDuplicateKeys();
    void notifyEntriesChangedByUi();

private:
    caf::PdmField<QString>                         m_valueType;
    caf::PdmField<bool>                            m_defaultHasEntries;
    caf::PdmField<bool>                            m_nullable;
    caf::PdmField<bool>                            m_isNone;
    caf::PdmField<QString>                         m_notDictValue;
    caf::PdmChildArrayField<RimWorkflowDictEntry*> m_entries;
};
