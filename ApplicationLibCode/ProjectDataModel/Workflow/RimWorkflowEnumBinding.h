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
/// An Enum or Literal config field, selected in a combo box. The value is stored as the literal
/// text of the choice (see RimWorkflowSchemaTools::textFromLiteral), so integer choices keep their type.
/// An empty text is not set, and the text `null` is an entered None.
//==================================================================================================
class RimWorkflowEnumBinding : public RimWorkflowFieldBinding
{
    CAF_PDM_HEADER_INIT;

public:
    RimWorkflowEnumBinding();

    void       applyConfigField( const RimWorkflowConfigField& field ) override;
    QJsonValue toJsonValue() const override;
    bool       isExplicitNull() const override;
    QString    displayValue() const override;

    caf::PdmFieldHandle* valueField() override;

    QJsonArray choices() const;

    static QString choiceLabel( const QJsonValue& choice, const QJsonArray& shownValues );

protected:
    QList<caf::PdmOptionItemInfo> calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions ) override;

private:
    caf::PdmField<QString> m_choices;
    caf::PdmField<bool>    m_nullable;
    caf::PdmField<QString> m_value;
};
