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

#include "RiaLogging.h"

#include "RimWorkflowDictEntry.h"
#include "RimWorkflowSchemaTools.h"

#include "cafPdmPointer.h"
#include "cafPdmUiOrdering.h"
#include "cafPdmUiTableViewEditor.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>

#include <algorithm>

CAF_PDM_SOURCE_INIT( RimWorkflowDictBinding, "WorkflowDictBinding" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowDictBinding::RimWorkflowDictBinding()
{
    CAF_PDM_InitField( &m_valueType, "ValueType", QString( "string" ), "Value Type" );
    m_valueType.uiCapability()->setUiHidden( true );

    CAF_PDM_InitField( &m_defaultHasEntries, "DefaultHasEntries", false, "Default Has Entries" );
    m_defaultHasEntries.uiCapability()->setUiHidden( true );

    CAF_PDM_InitField( &m_nullable, "Nullable", false, "Nullable" );
    m_nullable.uiCapability()->setUiHidden( true );

    CAF_PDM_InitField( &m_isNone, "IsNone", false, "None" );

    // The literal text of a value that is not a dict (see RimWorkflowSchemaTools::textFromLiteral)
    CAF_PDM_InitFieldNoDefault( &m_notDictValue, "NotDictValue", "Not a Dict" );
    m_notDictValue.uiCapability()->setUiReadOnly( true );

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

    // Only an entered None is a value; a model default of None leaves the field unset
    const bool isNone = value.isNull() && fieldSchema.value( RimWorkflowSchemaTools::explicitNullKey() ).toBool();

    // Keep the rows, including rows without a key and the rows of a None, when the value is unchanged
    const bool valueUnchanged = isNone ? isExplicitNull()
                                       : ( ( value.isUndefined() && !hasValue() ) || ( value == toJsonValue() && !isExplicitNull() ) );
    const bool keepEntries    = valueType == m_valueType() && valueUnchanged;

    RimWorkflowFieldBinding::applySchema( fieldSchema );
    m_valueType         = valueType;
    m_defaultHasEntries = fieldSchema.value( "dict_default_has_entries" ).toBool();
    m_nullable          = fieldSchema.value( "nullable" ).toBool();
    m_isNone            = isNone;
    if ( isNone ) setHasValue( true );

    if ( keepEntries ) return;

    m_entries.deleteChildren();

    // A value that is not a dict is kept instead of being replaced by an empty dict
    m_notDictValue = QString();
    if ( !value.isObject() && !value.isNull() && !value.isUndefined() )
    {
        m_notDictValue = RimWorkflowSchemaTools::textFromLiteral( value );
        RiaLogging::warning( QString( "Workflow: the value %1 of %2 is not a dict, it is kept until the dict is edited" )
                                 .arg( m_notDictValue(), fieldName() )
                                 .toStdString() );
    }

    const QJsonObject values = value.toObject();
    for ( auto it = values.begin(); it != values.end(); ++it )
        addEntry( it.key(), it.value() );
    updateDuplicateKeys();
}

//--------------------------------------------------------------------------------------------------
/// Rows added in the table without an entered key are not part of the value, and the last row of a
/// duplicate key is used
//--------------------------------------------------------------------------------------------------
QJsonValue RimWorkflowDictBinding::toJsonValue() const
{
    if ( !hasValue() || m_isNone() ) return QJsonValue::Null;
    if ( !m_notDictValue().isEmpty() ) return RimWorkflowSchemaTools::literalFromText( m_notDictValue() );

    QJsonObject values;
    for ( const RimWorkflowDictEntry* entry : m_entries.childrenByType() )
    {
        if ( entry->isKeyEntered() ) values.insert( entry->key(), entry->value() );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDictBinding::isExplicitNull() const
{
    return hasValue() && m_isNone();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDictBinding::isObjectReference() const
{
    return m_valueType() == "EclipseCase" || m_valueType() == "WellPath" || m_valueType() == "View";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowDictBinding::displayValue() const
{
    if ( isExplicitNull() ) return "None";
    const QJsonValue value = toJsonValue();
    if ( value.isNull() ) return "(not set)";
    if ( !value.isObject() ) return QString( "%1 (not a dict)" ).arg( m_notDictValue() );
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
    if ( m_nullable() || m_isNone() )
    {
        m_isNone.uiCapability()->setUiName( QString( "%1 is None" ).arg( fieldName() ) );
        uiOrdering.add( &m_isNone );
    }
    if ( !m_notDictValue().isEmpty() )
    {
        m_notDictValue.uiCapability()->setUiName( QString( "%1 (not a dict)" ).arg( fieldName() ) );
        uiOrdering.add( &m_notDictValue );
    }
    RimWorkflowFieldBinding::appendUiItems( uiOrdering );
    caf::PdmPointer<RimWorkflowDictBinding> self( this );
    uiOrdering.addNewButton( QString( "Add Entry to %1" ).arg( fieldName() ),
                             [self]()
                             {
                                 if ( self ) self->addEntryByUi();
                             } );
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
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::removeEntryByUi( RimWorkflowDictEntry* entry )
{
    m_entries.removeChild( entry );
    delete entry;
    notifyEntriesChangedByUi();
}

//--------------------------------------------------------------------------------------------------
/// The row is not part of the value until a key is entered
//--------------------------------------------------------------------------------------------------
RimWorkflowDictEntry* RimWorkflowDictBinding::addEntryByUi()
{
    auto* entry = addEntry( QString(), QJsonValue() );
    entry->setKeyEntered( false );
    notifyEntriesChangedByUi();
    return entry;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    // Clearing a None restores a value that is not a dict
    if ( changedField == &m_isNone ) notifyValueChangedByUi( m_isNone() || entriesAreValue() || !m_notDictValue().isEmpty() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::childFieldChangedByUi( const caf::PdmFieldHandle* changedChildField )
{
    if ( changedChildField != &m_entries ) return;

    // A pressed Remove button is handled when the row is removed (see removeEntryByUi)
    const auto entries = m_entries.childrenByType();
    if ( std::any_of( entries.begin(), entries.end(), []( const RimWorkflowDictEntry* e ) { return e->isRemoveRequested(); } ) ) return;

    notifyEntriesChangedByUi();
}

//--------------------------------------------------------------------------------------------------
/// A field that is not required is unset while no row has an entered key, so the model default is
/// used. When the model default has entries, an empty table is an empty dict instead.
//--------------------------------------------------------------------------------------------------
bool RimWorkflowDictBinding::entriesAreValue() const
{
    const auto entries = m_entries.childrenByType();
    return m_required() || m_defaultHasEntries() ||
           std::any_of( entries.begin(), entries.end(), []( const RimWorkflowDictEntry* e ) { return e->isKeyEntered(); } );
}

//--------------------------------------------------------------------------------------------------
/// Editing the rows clears a None and a value that is not a dict
//--------------------------------------------------------------------------------------------------
void RimWorkflowDictBinding::notifyEntriesChangedByUi()
{
    updateDuplicateKeys();

    const bool hadNotDictValue = !m_notDictValue().isEmpty();
    m_isNone                   = false;
    m_notDictValue             = QString();
    notifyValueChangedByUi( entriesAreValue() );
    if ( hadNotDictValue )
    {
        // The value that is not a dict is no longer shown in the property editor of the task or job
        for ( caf::PdmFieldHandle* field = parentField(); field && field->ownerObject(); field = field->ownerObject()->parentField() )
        {
            if ( auto* uiObject = caf::uiObj( field->ownerObject() ) ) uiObject->updateConnectedEditors();
        }
    }
    m_entries.uiCapability()->updateConnectedEditors();
    m_isNone.uiCapability()->updateConnectedEditors();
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
    {
        if ( entry->isKeyEntered() ) keyCounts[entry->key()]++;
    }

    for ( RimWorkflowDictEntry* entry : m_entries.childrenByType() )
        entry->setDuplicateKey( entry->isKeyEntered() && keyCounts.value( entry->key() ) > 1 );
}
