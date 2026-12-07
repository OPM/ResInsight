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

#include <algorithm>

CAF_PDM_SOURCE_INIT( RimWorkflowEnumBinding, "WorkflowEnumBinding" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowEnumBinding::RimWorkflowEnumBinding()
{
    // The choices as a JSON list, so the combo box can be filled before the schema is applied
    CAF_PDM_InitFieldNoDefault( &m_choices, "Choices", "Choices" );
    m_choices.uiCapability()->setUiHidden( true );

    CAF_PDM_InitField( &m_nullable, "Nullable", false, "Nullable" );
    m_nullable.uiCapability()->setUiHidden( true );

    CAF_PDM_InitFieldNoDefault( &m_value, "Value", "Value" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowEnumBinding::applySchema( const QJsonObject& fieldSchema )
{
    RimWorkflowFieldBinding::applySchema( fieldSchema );

    m_choices = QString::fromUtf8( QJsonDocument( fieldSchema.value( "enum" ).toArray() ).toJson( QJsonDocument::Compact ) );

    m_nullable = fieldSchema.value( "nullable" ).toBool();

    const QJsonValue value = fieldSchema.value( "default" );
    m_value                = hasValue() ? RimWorkflowSchemaTools::textFromLiteral( value ) : QString();

    // Only an entered None is a value; a model default of None leaves the field unset
    if ( value.isNull() && fieldSchema.value( RimWorkflowSchemaTools::explicitNullKey() ).toBool() )
    {
        m_value = RimWorkflowSchemaTools::textFromLiteral( QJsonValue::Null );
        setHasValue( true );
    }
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
bool RimWorkflowEnumBinding::isExplicitNull() const
{
    return hasValue() && !m_value().isEmpty() && toJsonValue().isNull();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowEnumBinding::displayValue() const
{
    if ( isExplicitNull() ) return "None";
    const QJsonValue value = toJsonValue();
    if ( value.isNull() ) return "(not set)";

    QJsonArray shownValues = choices();
    shownValues.append( value );
    return choiceLabel( value, shownValues );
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
/// Strings are shown without quotes, unless the values shown together mix strings and other values.
/// Then the literal text is shown, so the string "1" is shown as "1" in quotes and the integer 1 as 1.
//--------------------------------------------------------------------------------------------------
QString RimWorkflowEnumBinding::choiceLabel( const QJsonValue& choice, const QJsonArray& shownValues )
{
    const bool hasStrings = std::any_of( shownValues.begin(), shownValues.end(), []( const QJsonValue& v ) { return v.isString(); } );
    const bool hasOthers  = std::any_of( shownValues.begin(), shownValues.end(), []( const QJsonValue& v ) { return !v.isString(); } );
    if ( choice.isString() && !( hasStrings && hasOthers ) ) return choice.toString();
    return RimWorkflowSchemaTools::textFromLiteral( choice );
}

//--------------------------------------------------------------------------------------------------
/// A value that is not a choice, e.g. from input.yaml, is kept as an option so it is not changed
/// silently. A field that is not required can be cleared, and an Optional field can be set to None.
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimWorkflowEnumBinding::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;
    if ( fieldNeedingOptions != &m_value ) return options;

    const QJsonValue value = toJsonValue();
    if ( !m_required() || ( value.isNull() && !isExplicitNull() ) ) options.push_back( caf::PdmOptionItemInfo( "(not set)", QString() ) );
    if ( m_nullable() || isExplicitNull() )
        options.push_back( caf::PdmOptionItemInfo( "None", RimWorkflowSchemaTools::textFromLiteral( QJsonValue::Null ) ) );

    const QJsonArray choices     = this->choices();
    QJsonArray       shownValues = choices;
    if ( !value.isNull() && !choices.contains( value ) )
    {
        shownValues.append( value );
        options.push_back( caf::PdmOptionItemInfo( choiceLabel( value, shownValues ) + " (not a choice)", m_value() ) );
    }

    for ( const QJsonValue& choice : choices )
        options.push_back( caf::PdmOptionItemInfo( choiceLabel( choice, shownValues ), RimWorkflowSchemaTools::textFromLiteral( choice ) ) );
    return options;
}
