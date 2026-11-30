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

#include "RimWorkflowEnumBinding.h"

#include "RimWorkflowSchemaTools.h"

#include <QJsonDocument>
#include <QJsonObject>

CAF_PDM_SOURCE_INIT( RimWorkflowEnumBinding, "WorkflowEnumBinding" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowEnumBinding::RimWorkflowEnumBinding()
{
    // The choices as a JSON list, so the combo box can be filled before the schema is applied
    CAF_PDM_InitFieldNoDefault( &m_choices, "Choices", "Choices" );
    m_choices.uiCapability()->setUiHidden( true );

    CAF_PDM_InitFieldNoDefault( &m_value, "Value", "Value" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowEnumBinding::applySchema( const QJsonObject& fieldSchema )
{
    RimWorkflowFieldBinding::applySchema( fieldSchema );

    m_choices = QString::fromUtf8( QJsonDocument( fieldSchema.value( "enum" ).toArray() ).toJson( QJsonDocument::Compact ) );

    const QJsonValue value = fieldSchema.value( "default" );
    m_value                = hasValue() ? RimWorkflowSchemaTools::textFromLiteral( value ) : QString();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonValue RimWorkflowEnumBinding::toJsonValue() const
{
    if ( !hasValue() || m_value().isEmpty() ) return QJsonValue::Null;
    return RimWorkflowSchemaTools::literalFromText( m_value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowEnumBinding::displayValue() const
{
    const QJsonValue value = toJsonValue();
    return value.isNull() ? "(not set)" : choiceLabel( value );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* RimWorkflowEnumBinding::valueField()
{
    return &m_value;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonArray RimWorkflowEnumBinding::choices() const
{
    return QJsonDocument::fromJson( m_choices().toUtf8() ).array();
}

//--------------------------------------------------------------------------------------------------
/// Strings are shown without quotes
//--------------------------------------------------------------------------------------------------
QString RimWorkflowEnumBinding::choiceLabel( const QJsonValue& choice )
{
    return choice.isString() ? choice.toString() : RimWorkflowSchemaTools::textFromLiteral( choice );
}

//--------------------------------------------------------------------------------------------------
/// A value that is not a choice, e.g. from input.yaml, is kept as an option so it is not changed silently
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimWorkflowEnumBinding::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;
    if ( fieldNeedingOptions != &m_value ) return options;

    const QJsonValue value = toJsonValue();
    if ( value.isNull() ) options.push_back( caf::PdmOptionItemInfo( "(not set)", QString() ) );

    const QJsonArray choices = this->choices();
    if ( !value.isNull() && !choices.contains( value ) )
        options.push_back( caf::PdmOptionItemInfo( choiceLabel( value ) + " (not a choice)", m_value() ) );

    for ( const QJsonValue& choice : choices )
        options.push_back( caf::PdmOptionItemInfo( choiceLabel( choice ), RimWorkflowSchemaTools::textFromLiteral( choice ) ) );
    return options;
}
