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

#include "RimWorkflowEnumListBinding.h"

#include "RimWorkflowEnumBinding.h"
#include "RimWorkflowSchemaTools.h"

#include "cafPdmUiTreeSelectionEditor.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

CAF_PDM_SOURCE_INIT( RimWorkflowEnumListBinding, "WorkflowEnumListBinding" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowEnumListBinding::RimWorkflowEnumListBinding()
{
    CAF_PDM_InitFieldNoDefault( &m_choices, "Choices", "Choices" );
    m_choices.uiCapability()->setUiHidden( true );

    // The value as JSON text
    CAF_PDM_InitFieldNoDefault( &m_value, "Value", "Value" );
    m_value.uiCapability()->setUiHidden( true );

    // The literal texts of the selected values. The project file format of a list of strings
    // separates the strings by whitespace, so the selection is restored from the JSON text.
    CAF_PDM_InitFieldNoDefault( &m_selection, "Selection", "Values" );
    m_selection.xmlCapability()->disableIO();
    m_selection.uiCapability()->setUiEditorTypeName( caf::PdmUiTreeSelectionEditor::uiEditorTypeName() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowEnumListBinding::applySchema( const QJsonObject& fieldSchema )
{
    RimWorkflowFieldBinding::applySchema( fieldSchema );

    m_choices = QString::fromUtf8( QJsonDocument( fieldSchema.value( "item_enum" ).toArray() ).toJson( QJsonDocument::Compact ) );

    const QJsonValue value  = fieldSchema.value( "default" );
    const QJsonValue choice = matchingChoice( value );
    if ( value.isArray() )
    {
        setValues( value.toArray() );
    }
    else if ( value.isDouble() || value.isBool() || !choice.isUndefined() )
    {
        // A single value, e.g. `levels: 3` or `tags: a` in input.yaml, is a list of one value
        setValues( QJsonArray{ choice.isUndefined() ? value : choice } );
    }
    else
    {
        // Text that is not a JSON list is kept until a value is selected
        m_value     = value.isString() ? value.toString() : QString();
        m_selection = std::vector<QString>();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonValue RimWorkflowEnumListBinding::toJsonValue() const
{
    if ( !hasValue() ) return QJsonValue::Null;

    const QJsonDocument document = QJsonDocument::fromJson( m_value().toUtf8() );
    return document.isArray() ? QJsonValue( document.array() ) : QJsonValue( m_value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowEnumListBinding::displayValue() const
{
    const QJsonValue value = toJsonValue();
    if ( !value.isArray() ) return RimWorkflowFieldBinding::displayValue();

    QJsonArray shownValues = choices();
    for ( const QJsonValue& item : value.toArray() )
        shownValues.append( item );

    QStringList labels;
    for ( const QJsonValue& item : value.toArray() )
        labels.append( RimWorkflowEnumBinding::choiceLabel( item, shownValues ) );
    return labels.join( ", " );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* RimWorkflowEnumListBinding::valueField()
{
    return &m_selection;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonArray RimWorkflowEnumListBinding::choices() const
{
    return QJsonDocument::fromJson( m_choices().toUtf8() ).array();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowEnumListBinding::initAfterRead()
{
    const QJsonDocument document = QJsonDocument::fromJson( m_value().toUtf8() );
    if ( document.isArray() ) setValues( document.array() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowEnumListBinding::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == &m_selection )
    {
        m_value = QString::fromUtf8( QJsonDocument( selectedValues() ).toJson( QJsonDocument::Compact ) );
    }
    RimWorkflowFieldBinding::fieldChangedByUi( changedField, oldValue, newValue );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimWorkflowEnumListBinding::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;
    if ( fieldNeedingOptions != &m_selection ) return options;

    // Selected values that are not choices, e.g. from input.yaml, are kept until deselected
    const QJsonArray choices     = this->choices();
    QJsonArray       shownValues = choices;
    for ( const QString& text : m_selection() )
        shownValues.append( RimWorkflowSchemaTools::literalFromText( text ) );

    QJsonArray seenNonChoices;
    for ( const QString& text : m_selection() )
    {
        const QJsonValue value = RimWorkflowSchemaTools::literalFromText( text );
        if ( !choices.contains( value ) && !seenNonChoices.contains( value ) )
        {
            seenNonChoices.append( value );
            options.push_back( caf::PdmOptionItemInfo( RimWorkflowEnumBinding::choiceLabel( value, shownValues ) + " (not a choice)", text ) );
        }
    }

    for ( const QJsonValue& choice : choices )
        options.push_back( caf::PdmOptionItemInfo( RimWorkflowEnumBinding::choiceLabel( choice, shownValues ),
                                                   RimWorkflowSchemaTools::textFromLiteral( choice ) ) );
    return options;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowEnumListBinding::setValues( const QJsonArray& values )
{
    m_value = QString::fromUtf8( QJsonDocument( values ).toJson( QJsonDocument::Compact ) );

    std::vector<QString> selection;
    for ( const QJsonValue& value : values )
        selection.push_back( RimWorkflowSchemaTools::textFromLiteral( value ) );
    m_selection = selection;
}

//--------------------------------------------------------------------------------------------------
/// The choice a text is, or the literal text of, e.g. the integer choice 1 for the text "1".
/// Undefined when the value is not a text or no choice matches.
//--------------------------------------------------------------------------------------------------
QJsonValue RimWorkflowEnumListBinding::matchingChoice( const QJsonValue& value ) const
{
    if ( !value.isString() ) return QJsonValue::Undefined;

    const QJsonArray choices = this->choices();
    if ( choices.contains( value ) ) return value;

    const auto it = std::find_if( choices.begin(),
                                  choices.end(),
                                  [&value]( const QJsonValue& choice )
                                  { return RimWorkflowSchemaTools::textFromLiteral( choice ) == value.toString(); } );
    return it != choices.end() ? QJsonValue( *it ) : QJsonValue( QJsonValue::Undefined );
}

//--------------------------------------------------------------------------------------------------
/// The selected values that are not choices first, then the selected choices in the order of the choices
//--------------------------------------------------------------------------------------------------
QJsonArray RimWorkflowEnumListBinding::selectedValues() const
{
    const QJsonArray choices = this->choices();
    QJsonArray       selected;
    QJsonArray       selectedChoices;
    for ( const QString& text : m_selection() )
    {
        const QJsonValue value = RimWorkflowSchemaTools::literalFromText( text );
        if ( selected.contains( value ) || selectedChoices.contains( value ) ) continue;
        ( choices.contains( value ) ? selectedChoices : selected ).append( value );
    }

    for ( const QJsonValue& choice : choices )
    {
        if ( selectedChoices.contains( choice ) ) selected.append( choice );
    }
    return selected;
}
