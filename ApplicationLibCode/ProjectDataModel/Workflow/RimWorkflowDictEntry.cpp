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

#include "RimWorkflowDictEntry.h"

#include "RiaLogging.h"
#include "RiaQStringFormatter.h"

#include "RimWorkflowDictBinding.h"
#include "RimWorkflowSchemaTools.h"

#include "cafPdmPointer.h"
#include "cafPdmUiFilePathEditor.h"
#include "cafPdmUiOrdering.h"
#include "cafPdmUiPushButtonEditor.h"
#include "cafPdmUiTableViewEditor.h"

#include <QColor>
#include <QTimer>

#include <cmath>
#include <format>
#include <limits>

CAF_PDM_SOURCE_INIT( RimWorkflowDictEntry, "WorkflowDictEntry" );

namespace
{
//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void warnInvalidValue( const QJsonValue& value, const QString& expected, const QString& fallback )
{
    RiaLogging::warning(
        std::format( "Workflow: {} is not {}, using {}", RimWorkflowSchemaTools::textFromLiteral( value ), expected, fallback ) );
}

//--------------------------------------------------------------------------------------------------
/// Integral numbers and number texts within the range of a 64-bit integer, the range of integers
/// in JSON values. Other values give 0 and a warning.
//--------------------------------------------------------------------------------------------------
qint64 intFromJson( const QJsonValue& value )
{
    if ( value.isNull() || value.isUndefined() ) return 0;

    // Integers are exact, also beyond the integers a double can represent
    constexpr qint64 noInteger = std::numeric_limits<qint64>::min();
    if ( value.isDouble() && value.toInteger( noInteger ) != noInteger ) return value.toInteger();

    bool   ok     = value.isDouble();
    double number = value.toDouble();
    if ( value.isString() )
    {
        const qint64 integer = value.toString().trimmed().toLongLong( &ok );
        if ( ok ) return integer;
        number = value.toString().trimmed().toDouble( &ok );
    }

    // 2^63 is the first double above the range; the minimum is a power of two and exact
    constexpr double limit = 9223372036854775808.0;
    if ( ok && std::trunc( number ) == number && number >= -limit && number < limit ) return static_cast<qint64>( number );

    warnInvalidValue( value, "an integer", "0" );
    return 0;
}

//--------------------------------------------------------------------------------------------------
/// Numbers and number texts. Other values give 0 and a warning.
//--------------------------------------------------------------------------------------------------
double doubleFromJson( const QJsonValue& value )
{
    if ( value.isNull() || value.isUndefined() ) return 0.0;
    if ( value.isDouble() ) return value.toDouble();

    bool         ok     = false;
    const double number = value.isString() ? value.toString().trimmed().toDouble( &ok ) : 0.0;
    if ( ok && std::isfinite( number ) ) return number;

    warnInvalidValue( value, "a number", "0" );
    return 0.0;
}

//--------------------------------------------------------------------------------------------------
/// Booleans, the numbers 0 and 1 and the texts true and false. Other values give false and a warning.
//--------------------------------------------------------------------------------------------------
bool boolFromJson( const QJsonValue& value )
{
    if ( value.isNull() || value.isUndefined() ) return false;
    if ( value.isBool() ) return value.toBool();
    if ( value.isDouble() && ( value.toDouble() == 0.0 || value.toDouble() == 1.0 ) ) return value.toDouble() == 1.0;

    const QString text = value.toString().trimmed().toLower();
    if ( text == "true" || text == "false" ) return text == "true";

    warnInvalidValue( value, "a boolean", "false" );
    return false;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDictEntry::RimWorkflowDictEntry()
{
    CAF_PDM_InitObject( "Entry" );

    CAF_PDM_InitFieldNoDefault( &m_key, "Key", "Key" );

    CAF_PDM_InitField( &m_isKeyEntered, "IsKeyEntered", true, "Is Key Entered" );
    m_isKeyEntered.uiCapability()->setUiHidden( true );

    CAF_PDM_InitField( &m_valueType, "ValueType", QString( "string" ), "Value Type" );
    m_valueType.uiCapability()->setUiHidden( true );

    CAF_PDM_InitFieldNoDefault( &m_stringValue, "StringValue", "Value" );
    CAF_PDM_InitFieldNoDefault( &m_pathValue, "PathValue", "Value" );
    m_pathValue.uiCapability()->setUiEditorTypeName( caf::PdmUiFilePathEditor::uiEditorTypeName() );
    CAF_PDM_InitField( &m_intValue, "IntValue", qint64( 0 ), "Value" );
    CAF_PDM_InitField( &m_doubleValue, "DoubleValue", 0.0, "Value" );
    CAF_PDM_InitField( &m_boolValue, "BoolValue", false, "Value" );

    CAF_PDM_InitField( &m_remove, "Remove", false, "" );
    m_remove.xmlCapability()->disableIO();
    caf::PdmUiPushButtonEditor::configureEditorLabelHidden( &m_remove );
    m_remove.uiCapability()->setAttribute( caf::PdmUiTableViewEditor::CellKeys::PUSH_BUTTON_TEXT, "Remove" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDictEntry::key() const
{
    return m_key();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::setKey( const QString& key )
{
    m_key = key;
}

//--------------------------------------------------------------------------------------------------
/// Whether the key is part of the value. An empty key is a key when it is entered.
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDictEntry::isKeyEntered() const
{
    return m_isKeyEntered();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::setKeyEntered( bool isEntered )
{
    m_isKeyEntered = isEntered;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDictEntry::valueType() const
{
    return m_valueType();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::setValueType( const QString& valueType )
{
    m_valueType = valueType;
    m_pathValue.uiCapability()->setAttribute( caf::PdmUiFilePathEditor::Keys::SELECT_DIRECTORY, valueType == "directory-path" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonValue RimWorkflowDictEntry::value() const
{
    const QString type = m_valueType();
    if ( type == "path" || type == "directory-path" ) return m_pathValue().path();
    if ( type == "integer" ) return m_intValue();
    if ( type == "number" ) return m_doubleValue();
    if ( type == "boolean" ) return m_boolValue();
    return m_stringValue();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::setValue( const QJsonValue& value )
{
    const QString type = m_valueType();
    if ( type == "path" || type == "directory-path" )
    {
        if ( value.isNull() || value.isUndefined() )
            m_pathValue = QString();
        else if ( value.isString() )
            m_pathValue = value.toString();
        else
        {
            warnInvalidValue( value, "a path", "an empty path" );
            m_pathValue = QString();
        }
    }
    else if ( type == "integer" )
        m_intValue = intFromJson( value );
    else if ( type == "number" )
        m_doubleValue = doubleFromJson( value );
    else if ( type == "boolean" )
        m_boolValue = boolFromJson( value );
    else if ( value.isString() )
        m_stringValue = value.toString();
    else if ( value.isNull() || value.isUndefined() )
        m_stringValue = QString();
    else if ( value.isBool() || value.isDouble() )
        m_stringValue = RimWorkflowSchemaTools::textFromLiteral( value );
    else
    {
        // Lists and dicts are kept as their JSON text
        warnInvalidValue( value, "a string", "its JSON text" );
        m_stringValue = RimWorkflowSchemaTools::textFromLiteral( value );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDictEntry::isDuplicateKey() const
{
    return m_isDuplicateKey;
}

//--------------------------------------------------------------------------------------------------
/// A duplicate key is shown in red, as only the last row with the key is part of the value
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::setDuplicateKey( bool isDuplicate )
{
    m_isDuplicateKey = isDuplicate;
    m_key.uiCapability()->setUiContentTextColor( isDuplicate ? QColor( Qt::red ) : QColor() );
    m_key.uiCapability()->setUiToolTip( isDuplicate ? "Duplicate key, the last row with this key is used" : QString() );
}

//--------------------------------------------------------------------------------------------------
/// Whether the Remove button of the row was pressed, and the row is about to be removed
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDictEntry::isRemoveRequested() const
{
    return m_removeRequested;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* RimWorkflowDictEntry::valueField()
{
    const QString type = m_valueType();
    if ( type == "path" || type == "directory-path" ) return &m_pathValue;
    if ( type == "integer" ) return &m_intValue;
    if ( type == "number" ) return &m_doubleValue;
    if ( type == "boolean" ) return &m_boolValue;
    return &m_stringValue;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    uiOrdering.add( &m_key );
    uiOrdering.add( valueField() );
    uiOrdering.add( &m_remove );
    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == &m_key ) m_isKeyEntered = true;
    if ( changedField != &m_remove ) return;

    m_remove = false;

    // The binding skips the change notification of the button, as removing the row notifies
    m_removeRequested = true;

    // The push button of this row is the sender, so the row is deleted after the button is done
    caf::PdmPointer<RimWorkflowDictEntry> entry( this );
    QTimer::singleShot( 0,
                        [entry]()
                        {
                            if ( !entry ) return;
                            entry->m_removeRequested = false;
                            if ( auto* binding = entry->firstAncestorOrThisOfType<RimWorkflowDictBinding>() )
                                binding->removeEntryByUi( entry.p() );
                        } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictEntry::initAfterRead()
{
    setValueType( m_valueType() );
}
