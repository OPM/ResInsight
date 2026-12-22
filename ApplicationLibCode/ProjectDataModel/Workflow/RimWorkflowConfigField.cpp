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

#include "RimWorkflowConfigField.h"

#include "RimWorkflowSchemaTools.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflowConfigField> RimWorkflowConfigField::fromJsonArray( const QJsonArray& fields )
{
    std::vector<RimWorkflowConfigField> result;
    result.reserve( fields.size() );
    for ( const QJsonValue& field : fields )
        result.push_back( fromJson( field.toObject() ) );
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowConfigField RimWorkflowConfigField::fromJson( const QJsonObject& json )
{
    RimWorkflowConfigField field;
    field.name             = json.value( "name" ).toString();
    field.type             = json.value( "type" ).toString( "string" );
    field.format           = json.value( "format" ).toString();
    field.resinsightType   = json.value( "resinsight_type" ).toString();
    field.description      = json.value( "description" ).toString();
    field.error            = json.value( "error" ).toString();
    field.required         = json.value( "required" ).toBool();
    field.nullable         = json.value( "nullable" ).toBool();
    field.defaultValue     = json.value( "default" );
    field.explicitNull     = json.value( RimWorkflowSchemaTools::explicitNullKey() ).toBool();
    field.inheritedDefault = json.value( "inherited_default" );
    field.itemType         = json.value( "item_type" ).toString();
    if ( json.contains( "enum" ) ) field.choices = json.value( "enum" ).toArray();
    if ( json.contains( "item_enum" ) ) field.itemChoices = json.value( "item_enum" ).toArray();
    if ( json.contains( "dict_value_type" ) ) field.dictValueType = json.value( "dict_value_type" ).toString( "string" );
    field.dictDefaultHasEntries = json.value( "dict_default_has_entries" ).toBool();
    field.mapOver               = json.value( "map_over" ).toBool();
    field.valueType             = json.value( "value_type" ).toString();
    field.valueResinsightType   = json.value( "value_resinsight_type" ).toString();
    field.valueFormat           = json.value( "value_format" ).toString();
    field.typeName              = json.value( "type_name" ).toString();
    field.icon                  = json.value( "icon" ).toString();
    return field;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowConfigField::toJson() const
{
    QJsonObject json{ { "name", name }, { "type", type }, { "required", required } };
    if ( !format.isEmpty() ) json["format"] = format;
    if ( !resinsightType.isEmpty() ) json["resinsight_type"] = resinsightType;
    if ( !description.isEmpty() ) json["description"] = description;
    if ( !error.isEmpty() ) json["error"] = error;
    if ( nullable ) json["nullable"] = true;
    if ( !defaultValue.isUndefined() ) json["default"] = defaultValue;
    if ( explicitNull ) json[RimWorkflowSchemaTools::explicitNullKey()] = true;
    if ( !inheritedDefault.isUndefined() ) json["inherited_default"] = inheritedDefault;
    if ( !itemType.isEmpty() ) json["item_type"] = itemType;
    if ( choices ) json["enum"] = *choices;
    if ( itemChoices ) json["item_enum"] = *itemChoices;
    if ( dictValueType ) json["dict_value_type"] = *dictValueType;
    if ( dictDefaultHasEntries ) json["dict_default_has_entries"] = true;
    if ( mapOver ) json["map_over"] = true;
    if ( !valueType.isEmpty() ) json["value_type"] = valueType;
    if ( !valueResinsightType.isEmpty() ) json["value_resinsight_type"] = valueResinsightType;
    if ( !valueFormat.isEmpty() ) json["value_format"] = valueFormat;
    if ( !typeName.isEmpty() ) json["type_name"] = typeName;
    if ( !icon.isEmpty() ) json["icon"] = icon;
    return json;
}
