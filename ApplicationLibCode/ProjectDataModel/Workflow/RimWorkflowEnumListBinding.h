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

#include <QJsonArray>

//==================================================================================================
/// A list of Enum or Literal values (e.g. `list[Literal["a", "b"]]`), selected with check boxes.
/// The selected values are listed in the order of the choices. An Optional list can be set to None.
/// A value that is not a list, e.g. from input.yaml, is kept as it is until values are selected.
//==================================================================================================
class RimWorkflowEnumListBinding : public RimWorkflowFieldBinding
{
    CAF_PDM_HEADER_INIT;

public:
    RimWorkflowEnumListBinding();

    void       applyConfigField( const RimWorkflowConfigField& field ) override;
    QJsonValue toJsonValue() const override;
    bool       isExplicitNull() const override;
    QString    displayValue() const override;

    caf::PdmFieldHandle* valueField() override;
    void                 appendUiItems( caf::PdmUiOrdering& uiOrdering ) override;

    QJsonArray choices() const;

protected:
    void initAfterRead() override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    QList<caf::PdmOptionItemInfo> calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions ) override;

private:
    void       setValues( const QJsonArray& values );
    QJsonArray selectedValues() const;
    QJsonValue matchingChoice( const QJsonValue& value ) const;

private:
    caf::PdmField<QString>              m_choices;
    caf::PdmField<bool>                 m_nullable;
    caf::PdmField<bool>                 m_isNone;
    caf::PdmField<QString>              m_value;
    caf::PdmField<QString>              m_notListValue;
    caf::PdmField<std::vector<QString>> m_selection;
};
