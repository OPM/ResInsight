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

#include <memory>

CAF_PDM_SOURCE_INIT( RimWorkflowTaskInput, "WorkflowTaskInput" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowTaskInput::RimWorkflowTaskInput()
{
    CAF_PDM_InitObject( "Task", ":/codicons/symbol-method.svg" );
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

namespace
{
struct BindingChoice
{
    QString keyword;
    RimWorkflowFieldBinding* ( *create )();
};

template <typename Binding>
BindingChoice choice()
{
    return { Binding::classKeywordStatic(), []() -> RimWorkflowFieldBinding* { return new Binding; } };
}

BindingChoice bindingChoice( const RimWorkflowConfigField& field )
{
    if ( field.mapOver ) return choice<RimWorkflowMappingBinding>();
    if ( field.resinsightType == "EclipseCase" ) return choice<RimWorkflowCaseBinding>();
    if ( field.resinsightType == "WellPath" ) return choice<RimWorkflowWellPathBinding>();
    if ( field.resinsightType == "View" ) return choice<RimWorkflowViewBinding>();
    if ( field.resinsightType == "Vec3" ) return choice<RimWorkflowVec3Binding>();
    if ( field.dictValueType ) return choice<RimWorkflowDictBinding>();
    if ( field.choices ) return choice<RimWorkflowEnumBinding>();
    if ( field.itemChoices ) return choice<RimWorkflowEnumListBinding>();
    if ( field.type == "string" && field.format == "date" ) return choice<RimWorkflowDateBinding>();
    if ( field.type == "string" && ( field.format == "path" || field.format == "file-path" || field.format == "directory-path" ) )
        return choice<RimWorkflowFilePathBinding>();
    if ( field.type == "boolean" ) return choice<RimWorkflowBoolBinding>();
    if ( field.type == "integer" ) return choice<RimWorkflowIntBinding>();
    if ( field.type == "number" ) return choice<RimWorkflowFloatBinding>();
    if ( field.type == "array" ) return choice<RimWorkflowArrayBinding>();
    return choice<RimWorkflowStringBinding>();
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowTaskInput::bindingClassKeyword( const QJsonObject& fieldSchema )
{
    return bindingChoice( RimWorkflowConfigField::fromJson( fieldSchema ) ).keyword;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowFieldBinding* RimWorkflowTaskInput::createBinding( const QJsonObject& fieldSchema )
{
    return bindingChoice( RimWorkflowConfigField::fromJson( fieldSchema ) ).create();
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
QJsonValue convertedLegacyValue( const QJsonValue& value, const RimWorkflowConfigField& field )
{
    if ( field.choices ) return matchingChoice( value, *field.choices );
    if ( !field.itemChoices || !value.isArray() ) return value;

    QJsonArray values;
    for ( const QJsonValue& item : value.toArray() )
        values.append( matchingChoice( item, *field.itemChoices ) );
    return values;
}

//--------------------------------------------------------------------------------------------------
/// The value of a nested workflow as the binding gives it back, so the two can be compared
//--------------------------------------------------------------------------------------------------
QJsonValue inheritedBindingValue( const BindingChoice& selected, RimWorkflowConfigField field )
{
    if ( field.inheritedDefault.isUndefined() ) return field.inheritedDefault;

    field.defaultValue = field.inheritedDefault;
    field.explicitNull = false;
    const std::unique_ptr<RimWorkflowFieldBinding> binding( selected.create() );
    binding->applyConfigField( field );
    return binding->toJsonValue();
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
    syncFromFields( RimWorkflowConfigField::fromJsonArray( configFields ), detachedValues );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowTaskInput::syncFromFields( const std::vector<RimWorkflowConfigField>& configFields, QMap<QString, QJsonValue>& detachedValues )
{
    std::vector<RimWorkflowFieldBinding*> existing = items();
    m_items.clearWithoutDelete();

    for ( auto schema : configFields )
    {
        const auto     selected = bindingChoice( schema );
        const QString& field    = schema.name;
        const QString& keyword  = selected.keyword;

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
            const bool       cleared = current.isNull() && !binding->isExplicitNull();
            // The value of a nested workflow is used until another value is entered. Keep any other
            // cleared value cleared instead of restoring the default.
            if ( cleared || binding->hasInheritedValue() )
                schema.defaultValue = schema.inheritedDefault;
            else
                schema.defaultValue = current;
            schema.explicitNull = binding->isExplicitNull();
        }
        else
        {
            binding           = selected.create();
            const QString key = detachedKey( field, keyword );
            if ( detachedValues.contains( key ) )
            {
                // Only values that were set are detached, so a null is an entered None
                schema.defaultValue = detachedValues.take( key );
                schema.explicitNull = schema.defaultValue.isNull();
            }
            else if ( const LegacyValue legacy = takeLegacyValue( field, keyword, existing, detachedValues ); legacy.isSet )
            {
                schema.defaultValue = convertedLegacyValue( legacy.value, schema );
                schema.explicitNull = legacy.value.isNull();
            }
            else if ( legacy.found )
            {
                // Keep a cleared legacy value cleared instead of restoring the default
                schema.defaultValue = QJsonValue::Undefined;
            }
        }
        binding->applyConfigField( schema );
        binding->setInheritedDefault( inheritedBindingValue( selected, schema ) );
        addItem( binding );
    }

    for ( RimWorkflowFieldBinding* removed : existing )
    {
        if ( !removed ) continue;
        if ( removed->hasOwnValue() )
            detachedValues.insert( detachedKey( removed->fieldName(), removed->classKeyword() ), removed->toJsonValue() );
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
        if ( binding->hasOwnValue() ) values.insert( binding->fieldName(), binding->toJsonValue() );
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
            // Same order as when a project file is read, so initAfterRead() sees the resolved references
            binding->resolveReferencesRecursively();
            binding->initAfterReadRecursively();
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
        if ( binding->hasOwnValue() ) values.insert( binding->fieldName(), binding->toJsonValue() );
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
