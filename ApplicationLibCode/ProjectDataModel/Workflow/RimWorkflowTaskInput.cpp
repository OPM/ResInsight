/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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
#include "RimWorkflowTaskInput.h"

#include "RimWorkflowArrayBinding.h"
#include "RimWorkflowBoolBinding.h"
#include "RimWorkflowCaseBinding.h"
#include "RimWorkflowDateBinding.h"
#include "RimWorkflowDictBinding.h"
#include "RimWorkflowEnumBinding.h"
#include "RimWorkflowEnumListBinding.h"
#include "RimWorkflowFilePathBinding.h"
#include "RimWorkflowFloatBinding.h"
#include "RimWorkflowIntBinding.h"
#include "RimWorkflowMappingBinding.h"
#include "RimWorkflowSchemaTools.h"
#include "RimWorkflowStringBinding.h"
#include "RimWorkflowVec3Binding.h"
#include "RimWorkflowViewBinding.h"
#include "RimWorkflowWellPathBinding.h"

#include "cafPdmDefaultObjectFactory.h"
#include "cafPdmUiOrdering.h"
#include "cafPdmUiTextEditor.h"
#include "cafPdmUiTreeOrdering.h"

#include <QJsonArray>

CAF_PDM_SOURCE_INIT( RimWorkflowTaskInput, "WorkflowTaskInput" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowTaskInput::RimWorkflowTaskInput()
{
    CAF_PDM_InitObject( "Task", ":/Bullet.png" );
    CAF_PDM_InitFieldNoDefault( &m_items, "Bindings", "" );

    CAF_PDM_InitFieldNoDefault( &m_taskName, "TaskName", "Task" );
    m_taskName.uiCapability()->setUiReadOnly( true );

    CAF_PDM_InitFieldNoDefault( &m_taskType, "TaskType", "Task Type" );
    m_taskType.uiCapability()->setUiReadOnly( true );

    CAF_PDM_InitFieldNoDefault( &m_taskDescription, "TaskDescription", "Description" );
    m_taskDescription.uiCapability()->setUiReadOnly( true );
    m_taskDescription.uiCapability()->setUiEditorTypeName( caf::PdmUiTextEditor::uiEditorTypeName() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskInput::taskName() const
{
    return m_taskName();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::setTaskName( const QString& name )
{
    m_taskName = name;
    setUiName( name );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskInput::taskType() const
{
    return m_taskType();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::setTaskInfo( const QString& taskType, const QString& description )
{
    m_taskType        = taskType;
    m_taskDescription = description;
}

//--------------------------------------------------------------------------------------------------
/// The class keyword of the binding used for a config field schema
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskInput::bindingClassKeyword( const QJsonObject& fieldSchema )
{
    if ( fieldSchema.value( "map_over" ).toBool() ) return RimWorkflowMappingBinding::classKeywordStatic();

    const QString resinsightType = fieldSchema.value( "resinsight_type" ).toString();
    if ( resinsightType == "EclipseCase" ) return RimWorkflowCaseBinding::classKeywordStatic();
    if ( resinsightType == "WellPath" ) return RimWorkflowWellPathBinding::classKeywordStatic();
    if ( resinsightType == "View" ) return RimWorkflowViewBinding::classKeywordStatic();
    if ( resinsightType == "Vec3" ) return RimWorkflowVec3Binding::classKeywordStatic();
    if ( fieldSchema.contains( "dict_value_type" ) ) return RimWorkflowDictBinding::classKeywordStatic();
    if ( fieldSchema.contains( "enum" ) ) return RimWorkflowEnumBinding::classKeywordStatic();
    if ( fieldSchema.contains( "item_enum" ) ) return RimWorkflowEnumListBinding::classKeywordStatic();

    const QString type   = fieldSchema.value( "type" ).toString( "string" );
    const QString format = fieldSchema.value( "format" ).toString();
    if ( type == "string" && format == "date" ) return RimWorkflowDateBinding::classKeywordStatic();
    if ( type == "string" && ( format == "path" || format == "file-path" || format == "directory-path" ) )
        return RimWorkflowFilePathBinding::classKeywordStatic();
    if ( type == "boolean" ) return RimWorkflowBoolBinding::classKeywordStatic();
    if ( type == "integer" ) return RimWorkflowIntBinding::classKeywordStatic();
    if ( type == "number" ) return RimWorkflowFloatBinding::classKeywordStatic();
    if ( type == "array" ) return RimWorkflowArrayBinding::classKeywordStatic();
    return RimWorkflowStringBinding::classKeywordStatic();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowFieldBinding* RimWorkflowTaskInput::createBinding( const QJsonObject& fieldSchema )
{
    const QString keyword = bindingClassKeyword( fieldSchema );
    if ( keyword == RimWorkflowCaseBinding::classKeywordStatic() ) return new RimWorkflowCaseBinding;
    if ( keyword == RimWorkflowWellPathBinding::classKeywordStatic() ) return new RimWorkflowWellPathBinding;
    if ( keyword == RimWorkflowViewBinding::classKeywordStatic() ) return new RimWorkflowViewBinding;
    if ( keyword == RimWorkflowVec3Binding::classKeywordStatic() ) return new RimWorkflowVec3Binding;
    if ( keyword == RimWorkflowDateBinding::classKeywordStatic() ) return new RimWorkflowDateBinding;
    if ( keyword == RimWorkflowFilePathBinding::classKeywordStatic() ) return new RimWorkflowFilePathBinding;
    if ( keyword == RimWorkflowBoolBinding::classKeywordStatic() ) return new RimWorkflowBoolBinding;
    if ( keyword == RimWorkflowIntBinding::classKeywordStatic() ) return new RimWorkflowIntBinding;
    if ( keyword == RimWorkflowFloatBinding::classKeywordStatic() ) return new RimWorkflowFloatBinding;
    if ( keyword == RimWorkflowArrayBinding::classKeywordStatic() ) return new RimWorkflowArrayBinding;
    if ( keyword == RimWorkflowMappingBinding::classKeywordStatic() ) return new RimWorkflowMappingBinding;
    if ( keyword == RimWorkflowDictBinding::classKeywordStatic() ) return new RimWorkflowDictBinding;
    if ( keyword == RimWorkflowEnumBinding::classKeywordStatic() ) return new RimWorkflowEnumBinding;
    if ( keyword == RimWorkflowEnumListBinding::classKeywordStatic() ) return new RimWorkflowEnumListBinding;
    return new RimWorkflowStringBinding;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskInput::detachedKey( const QString& fieldName, const QString& classKeyword )
{
    return fieldName + "/" + classKeyword;
}

//--------------------------------------------------------------------------------------------------
/// The class keywords of the bindings used for a field before it got its own binding type. Their
/// values are moved to the new binding, so values in existing projects are kept.
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowTaskInput::legacyClassKeywords( const QString& classKeyword )
{
    if ( classKeyword == RimWorkflowEnumBinding::classKeywordStatic() )
        return { RimWorkflowStringBinding::classKeywordStatic(),
                 RimWorkflowIntBinding::classKeywordStatic(),
                 RimWorkflowFloatBinding::classKeywordStatic() };
    if ( classKeyword == RimWorkflowEnumListBinding::classKeywordStatic() ) return { RimWorkflowArrayBinding::classKeywordStatic() };
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::buildFromSchema( const QJsonArray& configFields )
{
    QMap<QString, QJsonValue> noDetachedValues;
    deleteAllItems();
    syncFromSchema( configFields, noDetachedValues );
}

namespace
{
//--------------------------------------------------------------------------------------------------
/// The value of a legacy binding of the field (see takeLegacyValue)
//--------------------------------------------------------------------------------------------------
struct LegacyValue
{
    bool       found = false; // A legacy binding or detached legacy value of the field was found
    bool       isSet = false; // The legacy value is set; a null is an entered None
    QJsonValue value;
};

//--------------------------------------------------------------------------------------------------
/// The value of a legacy binding of the field, taken from the unmatched bindings or the detached values
//--------------------------------------------------------------------------------------------------
LegacyValue takeLegacyValue( const QString&                         field,
                             const QString&                         classKeyword,
                             std::vector<RimWorkflowFieldBinding*>& existing,
                             QMap<QString, QJsonValue>&             detachedValues )
{
    for ( const QString& legacyKeyword : RimWorkflowTaskInput::legacyClassKeywords( classKeyword ) )
    {
        for ( auto it = existing.begin(); it != existing.end(); ++it )
        {
            if ( !*it || ( *it )->fieldName() != field || ( *it )->classKeyword() != legacyKeyword ) continue;

            const QJsonValue value          = ( *it )->toJsonValue();
            const bool       isExplicitNull = ( *it )->isExplicitNull();
            delete *it;
            existing.erase( it );
            return { true, !value.isNull() || isExplicitNull, value };
        }

        // Only values that were set are detached, so a null is an entered None
        const QString key = RimWorkflowTaskInput::detachedKey( field, legacyKeyword );
        if ( detachedValues.contains( key ) ) return { true, true, detachedValues.take( key ) };
    }
    return {};
}

//--------------------------------------------------------------------------------------------------
/// The choice a text is the literal text of, e.g. the integer choice 1 for the text "1" of a
/// legacy string binding. Other values are returned unchanged.
//--------------------------------------------------------------------------------------------------
QJsonValue matchingChoice( const QJsonValue& value, const QJsonArray& choices )
{
    if ( !value.isString() || choices.contains( value ) ) return value;

    for ( const QJsonValue& choice : choices )
    {
        if ( RimWorkflowSchemaTools::textFromLiteral( choice ) == value.toString() ) return choice;
    }
    return value;
}

//--------------------------------------------------------------------------------------------------
/// The value of a legacy binding as a value of the new binding
//--------------------------------------------------------------------------------------------------
QJsonValue convertedLegacyValue( const QJsonValue& value, const QJsonObject& fieldSchema )
{
    if ( fieldSchema.contains( "enum" ) ) return matchingChoice( value, fieldSchema.value( "enum" ).toArray() );
    if ( !fieldSchema.contains( "item_enum" ) || !value.isArray() ) return value;

    QJsonArray values;
    for ( const QJsonValue& item : value.toArray() )
        values.append( matchingChoice( item, fieldSchema.value( "item_enum" ).toArray() ) );
    return values;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// Update the bindings to a new list of config fields. A binding is kept with its value when the
/// field still has the same kind of binding. Values of removed bindings are moved to
/// `detachedValues`, and restored from there when the field comes back. The value of a legacy
/// binding of the field (see legacyClassKeywords) is moved to the new binding.
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::syncFromSchema( const QJsonArray& configFields, QMap<QString, QJsonValue>& detachedValues )
{
    std::vector<RimWorkflowFieldBinding*> existing = items();
    m_items.clearWithoutDelete();

    for ( const QJsonValue& value : configFields )
    {
        QJsonObject   schema  = value.toObject();
        const QString field   = schema.value( "name" ).toString();
        const QString keyword = bindingClassKeyword( schema );

        RimWorkflowFieldBinding* binding = nullptr;
        for ( auto it = existing.begin(); it != existing.end(); ++it )
        {
            if ( *it && ( *it )->fieldName() == field && ( *it )->classKeyword() == keyword )
            {
                binding = *it;
                existing.erase( it );
                break;
            }
        }

        if ( binding )
        {
            const QJsonValue current = binding->toJsonValue();
            // Keep a cleared value cleared instead of restoring the default
            if ( current.isNull() && !binding->isExplicitNull() )
                schema.remove( "default" );
            else
                schema["default"] = current;
            schema[RimWorkflowSchemaTools::explicitNullKey()] = binding->isExplicitNull();
        }
        else
        {
            binding           = createBinding( schema );
            const QString key = detachedKey( field, keyword );
            if ( detachedValues.contains( key ) )
            {
                // Only values that were set are detached, so a null is an entered None
                schema["default"]                                 = detachedValues.take( key );
                schema[RimWorkflowSchemaTools::explicitNullKey()] = schema["default"].isNull();
            }
            else if ( const LegacyValue legacy = takeLegacyValue( field, keyword, existing, detachedValues ); legacy.isSet )
            {
                schema["default"]                                 = convertedLegacyValue( legacy.value, schema );
                schema[RimWorkflowSchemaTools::explicitNullKey()] = legacy.value.isNull();
            }
            else if ( legacy.found )
            {
                // Keep a cleared legacy value cleared instead of restoring the default
                schema.remove( "default" );
            }
        }
        binding->applySchema( schema );
        addItem( binding );
    }

    for ( RimWorkflowFieldBinding* removed : existing )
    {
        if ( !removed ) continue;
        const QJsonValue value = removed->toJsonValue();
        if ( !value.isNull() || removed->isExplicitNull() )
            detachedValues.insert( detachedKey( removed->fieldName(), removed->classKeyword() ), value );
        delete removed;
    }
}

//--------------------------------------------------------------------------------------------------
/// All values that are set, including references to ResInsight objects
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowTaskInput::jsonValues() const
{
    QJsonObject values;
    for ( const RimWorkflowFieldBinding* binding : items() )
    {
        const QJsonValue value = binding->toJsonValue();
        if ( !value.isNull() || binding->isExplicitNull() ) values.insert( binding->fieldName(), value );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
/// Copy the values of the bindings of the same field and type, including references to ResInsight
/// objects. The tasks must be at the same depth in the project tree, as references are relative.
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::copyValuesFrom( const RimWorkflowTaskInput& other )
{
    for ( RimWorkflowFieldBinding* binding : items() )
    {
        for ( const RimWorkflowFieldBinding* source : other.items() )
        {
            if ( source->fieldName() != binding->fieldName() || source->classKeyword() != binding->classKeyword() ) continue;

            binding->readObjectFromXmlString( source->writeObjectToXmlString(), caf::PdmDefaultObjectFactory::instance() );
            binding->initAfterReadRecursively();
            binding->resolveReferencesRecursively();
            break;
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// Values that can be stored in input.yaml, without references to objects in the project
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowTaskInput::literalValues() const
{
    QJsonObject values;
    for ( const RimWorkflowFieldBinding* binding : items() )
    {
        if ( binding->isObjectReference() ) continue;
        const QJsonValue value = binding->toJsonValue();
        if ( !value.isNull() || binding->isExplicitNull() ) values.insert( binding->fieldName(), value );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    if ( !m_taskType().isEmpty() ) uiOrdering.add( &m_taskType );
    if ( !m_taskDescription().isEmpty() ) uiOrdering.add( &m_taskDescription );

    for ( RimWorkflowFieldBinding* binding : items() )
    {
        if ( binding ) binding->appendUiItems( uiOrdering );
    }
    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName )
{
    uiTreeOrdering.skipRemainingChildren( true );
}
