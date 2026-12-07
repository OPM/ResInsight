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

#include "RimWorkflowDictBinding.h"

#include "RimWorkflowDictEntry.h"

#include "cafPdmUiOrdering.h"
#include "cafPdmUiTableViewEditor.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>

CAF_PDM_SOURCE_INIT( RimWorkflowDictBinding, "WorkflowDictBinding" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDictBinding::RimWorkflowDictBinding()
{
    CAF_PDM_InitField( &m_valueType, "ValueType", QString( "string" ), "Value Type" );
    m_valueType.uiCapability()->setUiHidden( true );

    CAF_PDM_InitFieldNoDefault( &m_entries, "Entries", "Entries" );
    m_entries.uiCapability()->setUiEditorTypeName( caf::PdmUiTableViewEditor::uiEditorTypeName() );
    m_entries.uiCapability()->setUiTreeChildrenHidden( true );
}

//--------------------------------------------------------------------------------------------------
/// The default is the current value of the binding, the value in input.yaml or the model default
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::applySchema( const QJsonObject& fieldSchema )
{
    const QString    valueType = fieldSchema.value( "dict_value_type" ).toString( "string" );
    const QJsonValue value     = fieldSchema.value( "default" );

    // Keep the rows, including rows without a key, when the value is unchanged
    const bool keepEntries = valueType == m_valueType() && value == toJsonValue();

    RimWorkflowFieldBinding::applySchema( fieldSchema );
    m_valueType = valueType;

    if ( keepEntries ) return;

    m_entries.deleteChildren();
    const QJsonObject values = value.toObject();
    for ( auto it = values.begin(); it != values.end(); ++it )
        addEntry( it.key(), it.value() );
    updateDuplicateKeys();
}

//--------------------------------------------------------------------------------------------------
/// Rows without a key are not part of the value, and the last row of a duplicate key is used
//--------------------------------------------------------------------------------------------------
QJsonValue RimWorkflowDictBinding::toJsonValue() const
{
    if ( !hasValue() ) return QJsonValue::Null;

    QJsonObject values;
    for ( const RimWorkflowDictEntry* entry : m_entries.childrenByType() )
    {
        if ( !entry->key().isEmpty() ) values.insert( entry->key(), entry->value() );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDictBinding::displayValue() const
{
    const QJsonValue value = toJsonValue();
    if ( !value.isObject() ) return "(not set)";
    return QString::fromUtf8( QJsonDocument( value.toObject() ).toJson( QJsonDocument::Compact ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmFieldHandle* RimWorkflowDictBinding::valueField()
{
    return &m_entries;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::appendUiItems( caf::PdmUiOrdering& uiOrdering )
{
    RimWorkflowFieldBinding::appendUiItems( uiOrdering );
    uiOrdering.addNewButton( QString( "Add Entry to %1" ).arg( fieldName() ), [this]() { addEntryByUi(); } );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflowDictEntry*> RimWorkflowDictBinding::entries() const
{
    return m_entries.childrenByType();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDictEntry* RimWorkflowDictBinding::addEntry( const QString& key, const QJsonValue& value )
{
    auto* entry = new RimWorkflowDictEntry;
    entry->setValueType( m_valueType() );
    entry->setKey( key );
    entry->setValue( value );
    m_entries.push_back( entry );
    return entry;
}

//--------------------------------------------------------------------------------------------------
/// Removing the last row of a field that is not required leaves the field unset
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::removeEntryByUi( RimWorkflowDictEntry* entry )
{
    m_entries.removeChild( entry );
    delete entry;
    updateDuplicateKeys();
    notifyValueChangedByUi( m_required() || !m_entries.empty() );
    m_entries.uiCapability()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::addEntryByUi()
{
    addEntry( QString(), QJsonValue() );
    notifyValueChangedByUi();
    m_entries.uiCapability()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::childFieldChangedByUi( const caf::PdmFieldHandle* changedChildField )
{
    if ( changedChildField != &m_entries ) return;

    updateDuplicateKeys();
    notifyValueChangedByUi();
    m_entries.uiCapability()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::initAfterRead()
{
    updateDuplicateKeys();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::updateDuplicateKeys()
{
    QMap<QString, int> keyCounts;
    for ( const RimWorkflowDictEntry* entry : m_entries.childrenByType() )
        keyCounts[entry->key()]++;

    for ( RimWorkflowDictEntry* entry : m_entries.childrenByType() )
        entry->setDuplicateKey( !entry->key().isEmpty() && keyCounts.value( entry->key() ) > 1 );
}
