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

#include "gtest/gtest.h"

#include "RiaApplication.h"
#include "RiaTestDataDirectory.h"
#include "RimProject.h"
#include "RimWellPath.h"
#include "RimWellPathCollection.h"
#include "RimWorkflow.h"
#include "RimWorkflowCaseBinding.h"
#include "RimWorkflowCollection.h"
#include "RimWorkflowConfigField.h"
#include "RimWorkflowDefinitionTools.h"
#include "RimWorkflowDictBinding.h"
#include "RimWorkflowDictEntry.h"
#include "RimWorkflowEnumBinding.h"
#include "RimWorkflowEnumListBinding.h"
#include "RimWorkflowFieldBinding.h"
#include "RimWorkflowFiles.h"
#include "RimWorkflowHelperProcess.h"
#include "RimWorkflowJob.h"
#include "RimWorkflowMappingBinding.h"
#include "RimWorkflowSchemaTools.h"
#include "RimWorkflowStringBinding.h"
#include "RimWorkflowTaskInput.h"
#include "RimWorkflowValidationTools.h"

#include "cafPdmDefaultObjectFactory.h"
#include "cafPdmUiCommandSystemProxy.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <memory>

namespace
{
RimWorkflowDefinition loadDataDefinition()
{
    QFile file( QString( "%1/RimWorkflowDefinition/load_data.json" ).arg( TEST_DATA_DIR ) );
    EXPECT_TRUE( file.open( QIODevice::ReadOnly ) );
    auto definition = RimWorkflowDefinitionTools::fromJson( RimWorkflowSchemaTools::parseWithPropertyOrder( file.readAll() ).object() );
    EXPECT_TRUE( definition.has_value() );
    return definition.value_or( RimWorkflowDefinition() );
}

QJsonArray graphTasks( const RimWorkflowDefinition& definition )
{
    return RimWorkflowDefinitionTools::graphFromDefinition( definition, true ).value( "tasks" ).toArray();
}

QString pathValue( const RimWorkflowJob& job, const QString& taskName )
{
    return job.inputValues().value( taskName ).toObject().value( "path" ).toString();
}

void readThroughProjectFile( const RimWorkflowTaskInput& source, RimWorkflowTaskInput& target )
{
    for ( size_t i = 0; i < source.items().size(); ++i )
    {
        target.items()[i]->readObjectFromXmlString( source.items()[i]->writeObjectToXmlString(), caf::PdmDefaultObjectFactory::instance() );
        target.items()[i]->initAfterReadRecursively();
    }
}
} // namespace

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, oneTaskInputPerTask )
{
    const auto     definition = loadDataDefinition();
    RimWorkflowJob job;
    job.syncTaskInputs( graphTasks( definition ) );

    ASSERT_EQ( 4u, job.taskInputs().size() );
    EXPECT_EQ( "connect_to_resinsight", job.taskInputs()[0]->taskName() );
    EXPECT_EQ( 0u, job.taskInputs()[0]->count() );
    EXPECT_EQ( "resinsight.load_model", job.taskInput( "load_model" )->taskType() );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( job, "load_model" ) );

    // Tasks without config fields are not written
    EXPECT_FALSE( job.inputValues().contains( "connect_to_resinsight" ) );
    EXPECT_EQ( QJsonArray( { "/path/to/property.roffasc" } ),
               job.literalInputValues().value( "import_grid_property" ).value( "paths" ).toArray() );

    QTemporaryDir directory;
    const QString path = job.writeInputYaml( directory.filePath( "input.yaml" ) );
    QFile         file( path );
    ASSERT_TRUE( file.open( QIODevice::ReadOnly ) );
    EXPECT_EQ( job.inputValues(), QJsonDocument::fromJson( file.readAll() ).object() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, valuesFollowRenamesAndRemovals )
{
    auto           definition = loadDataDefinition();
    RimWorkflowJob job;
    job.syncTaskInputs( graphTasks( definition ) );
    RimWorkflowTaskInput* loadModel = job.taskInput( "load_model" );

    // The binding object and its value are kept when the task is renamed
    auto renamed = RimWorkflowDefinitionTools::renameTask( definition, "load_model", "load_grid" );
    ASSERT_TRUE( renamed.has_value() );
    renamed->inputs["load_grid"] = QJsonObject();
    job.syncTaskInputs( graphTasks( renamed.value() ), { { "load_model", "load_grid" } } );
    EXPECT_EQ( loadModel, job.taskInput( "load_grid" ) );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( job, "load_grid" ) );

    // Removing the task keeps its values aside, so undo brings them back
    auto removed = RimWorkflowDefinitionTools::removeTask( renamed.value(), "load_grid" );
    ASSERT_TRUE( removed.has_value() );
    job.syncTaskInputs( graphTasks( removed.value() ) );
    EXPECT_EQ( nullptr, job.taskInput( "load_grid" ) );

    job.syncTaskInputs( graphTasks( renamed.value() ) );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( job, "load_grid" ) );

    // And through a rename back
    job.syncTaskInputs( graphTasks( removed.value() ) );
    auto restored = renamed.value();
    ASSERT_TRUE( restored.findNode( "load_grid" ) );
    restored.findNode( "load_grid" )->name = "load_model";
    restored.inputs.remove( "load_grid" );
    for ( auto& edge : restored.edges )
    {
        if ( edge.from == "load_grid" ) edge.from = "load_model";
    }
    job.syncTaskInputs( graphTasks( removed.value() ), { { "load_grid", "load_model" } } );
    job.syncTaskInputs( graphTasks( restored ) );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( job, "load_model" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, duplicatedTaskGetsJobValues )
{
    const auto     definition = loadDataDefinition();
    RimWorkflowJob job;
    job.syncTaskInputs( graphTasks( definition ) );

    // A job value that differs from input.yaml
    QMap<QString, QJsonValue> detached;
    RimWorkflowTaskInput*     loadModel = job.taskInput( "load_model" );
    QJsonArray                fields    = graphTasks( definition )[1].toObject().value( "config_fields" ).toArray();
    ASSERT_EQ( "load_model", graphTasks( definition )[1].toObject().value( "name" ).toString() );
    for ( qsizetype i = 0; i < fields.size(); ++i )
    {
        QJsonObject field = fields[i].toObject();
        if ( field.value( "name" ).toString() == "path" ) field["default"] = "/edited/grid.roff";
        fields[i] = field;
    }
    loadModel->syncFromSchema( QJsonArray{}, detached );
    detached.clear();
    loadModel->syncFromSchema( fields, detached );
    ASSERT_EQ( "/edited/grid.roff", pathValue( job, "load_model" ) );

    QString    name;
    const auto duplicated = RimWorkflowDefinitionTools::duplicateTask( definition, "load_model", &name );
    ASSERT_TRUE( duplicated.has_value() );
    job.syncTaskInputs( graphTasks( duplicated.value() ) );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( job, name ) );

    job.copyTaskInputValues( "load_model", name );
    EXPECT_EQ( "/edited/grid.roff", pathValue( job, name ) );
    EXPECT_EQ( job.inputValues().value( "load_model" ), job.inputValues().value( name ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, untypedFieldValuesAreLiterals )
{
    const QString explicitNull = RimWorkflowSchemaTools::explicitNullKey();

    // Text entered before the fields were untyped is read as a literal
    RimWorkflowTaskInput input;
    input.buildFromSchema( QJsonArray{ QJsonObject{ { "name", "flag" }, { "type", "string" }, { "default", "False" } },
                                       QJsonObject{ { "name", "nothing" }, { "type", "string" }, { "default", "None" } },
                                       QJsonObject{ { "name", "text" }, { "type", "string" }, { "default", "False" } } } );
    const QJsonArray          untyped{ QJsonObject{ { "name", "flag" }, { "type", "any" } },
                              QJsonObject{ { "name", "nothing" }, { "type", "any" } },
                              QJsonObject{ { "name", "text" }, { "type", "string" } } };
    QMap<QString, QJsonValue> detached;
    input.syncFromSchema( untyped, detached );

    const QJsonObject expected{ { "flag", false }, { "nothing", QJsonValue::Null }, { "text", "False" } };
    EXPECT_EQ( expected, input.jsonValues() );

    // Values, including an entered None, survive a sync
    input.syncFromSchema( untyped, detached );
    EXPECT_EQ( expected, input.jsonValues() );

    // ... and a removal and return of the fields
    input.syncFromSchema( QJsonArray{}, detached );
    EXPECT_TRUE( input.jsonValues().isEmpty() );
    input.syncFromSchema( untyped, detached );
    EXPECT_EQ( expected, input.jsonValues() );

    // New bindings keep the type of typed values; a model default of None is not a value
    RimWorkflowTaskInput typed;
    typed.buildFromSchema(
        QJsonArray{ QJsonObject{ { "name", "quoted" }, { "type", "any" }, { "default", "true" } },
                    QJsonObject{ { "name", "number" }, { "type", "any" }, { "default", "1" } },
                    QJsonObject{ { "name", "flag" }, { "type", "any" }, { "default", true } },
                    QJsonObject{ { "name", "model_none" }, { "type", "any" }, { "default", QJsonValue::Null } },
                    QJsonObject{ { "name", "entered_none" }, { "type", "any" }, { "default", QJsonValue::Null }, { explicitNull, true } } } );
    const QJsonObject expectedTyped{ { "quoted", "true" }, { "number", "1" }, { "flag", true }, { "entered_none", QJsonValue::Null } };
    EXPECT_EQ( expectedTyped, typed.jsonValues() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, inputYamlNullIsExplicit )
{
    const QJsonObject inputSchema{ { "properties", QJsonObject{ { "value", QJsonObject{ { "default", QJsonValue::Null } } } } } };
    const QString     explicitNull = RimWorkflowSchemaTools::explicitNullKey();

    EXPECT_FALSE( RimWorkflowSchemaTools::configFieldSchema( "value", inputSchema, {}, {} ).value( explicitNull ).toBool() );
    EXPECT_TRUE( RimWorkflowSchemaTools::configFieldSchema( "value", inputSchema, {}, QJsonObject{ { "value", QJsonValue::Null } } )
                     .value( explicitNull )
                     .toBool() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, typedFieldsDistinguishUnsetModelAndEnteredDefaults )
{
    const QJsonObject     properties{ { "unset", QJsonObject{} },
                                      { "model", QJsonObject{ { "default", QJsonValue::Null } } },
                                      { "entered", QJsonObject{ { "default", 1 } } },
                                      { "empty", QJsonObject{ { "default", QJsonArray{ 1 } } } },
                                      { "populated", QJsonObject{ { "default", QJsonObject{ { "item", 2 } } } } } };
    const QJsonObject     schema{ { "properties", properties } };
    const QJsonObject     values{ { "entered", QJsonValue::Null }, { "empty", QJsonArray{} } };
    RimWorkflowTaskConfig task{ "run", "test", {}, {} };
    for ( const QString& name : QStringList{ "unset", "model", "entered", "empty", "populated" } )
        task.fields.push_back( RimWorkflowSchemaTools::configField( name, schema, {}, values ) );

    EXPECT_FALSE( task.fields[0].toJson().contains( "default" ) );
    EXPECT_TRUE( task.fields[1].toJson().value( "default" ).isNull() );
    EXPECT_FALSE( task.fields[1].toJson().contains( "explicit_null" ) );
    EXPECT_TRUE( task.fields[2].toJson().value( "explicit_null" ).toBool() );

    RimWorkflowJob job;
    job.syncTaskConfigs( { task } );
    const QJsonObject expected{ { "entered", QJsonValue::Null }, { "empty", QJsonArray{} }, { "populated", QJsonObject{ { "item", 2 } } } };
    EXPECT_EQ( expected, job.inputValues().value( "run" ).toObject() );

    job.syncTaskConfigs( {} );
    task.fields[2].defaultValue = 1;
    task.fields[2].explicitNull = false;
    job.syncTaskConfigs( { task } );
    EXPECT_EQ( expected, job.inputValues().value( "run" ).toObject() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, bindingPrecedenceAndFallback )
{
    QJsonObject schema{ { "type", "unknown" },
                        { "map_over", true },
                        { "resinsight_type", "EclipseCase" },
                        { "dict_value_type", "number" },
                        { "enum", QJsonArray{} },
                        { "item_enum", QJsonArray{} } };
    auto        check = [&]( const QString& keyword )
    {
        EXPECT_EQ( keyword, RimWorkflowTaskInput::bindingClassKeyword( schema ) );
        std::unique_ptr<RimWorkflowFieldBinding> binding( RimWorkflowTaskInput::createBinding( schema ) );
        ASSERT_NE( nullptr, binding );
        EXPECT_EQ( keyword, binding->classKeyword() );
    };
    check( RimWorkflowMappingBinding::classKeywordStatic() );
    schema.remove( "map_over" );
    check( RimWorkflowCaseBinding::classKeywordStatic() );
    schema.remove( "resinsight_type" );
    check( RimWorkflowDictBinding::classKeywordStatic() );
    schema.remove( "dict_value_type" );
    check( RimWorkflowEnumBinding::classKeywordStatic() );
    schema.remove( "enum" );
    check( RimWorkflowEnumListBinding::classKeywordStatic() );
    schema.remove( "item_enum" );
    check( RimWorkflowStringBinding::classKeywordStatic() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, listFieldsAreEditedAsLists )
{
    const QJsonObject
        inputSchema{ { "$defs", QJsonObject{ { "Item", QJsonObject{ { "type", "object" } } } } },
                     { "properties",
                       QJsonObject{ { "ints", QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "type", "integer" } } } } },
                                    { "numbers",
                                      QJsonObject{
                                          { "anyOf",
                                            QJsonArray{ QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "type", "number" } } } },
                                                        QJsonObject{ { "type", "null" } } } } } },
                                    { "names", QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "type", "string" } } } } },
                                    { "items", QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "$ref", "#/$defs/Item" } } } } } } } };

    auto fieldSchema = [&]( const QString& name ) { return RimWorkflowSchemaTools::configFieldSchema( name, inputSchema, {}, {} ); };
    EXPECT_EQ( "integer", fieldSchema( "ints" ).value( "item_type" ).toString() );
    EXPECT_EQ( "number", fieldSchema( "numbers" ).value( "item_type" ).toString() );
    EXPECT_EQ( "string", fieldSchema( "names" ).value( "item_type" ).toString() );
    EXPECT_FALSE( fieldSchema( "items" ).contains( "item_type" ) );

    // Values in the old JSON text field are moved to the list when the field becomes a typed list
    RimWorkflowTaskInput input;
    input.buildFromSchema(
        QJsonArray{ QJsonObject{ { "name", "ints" }, { "type", "array" }, { "default", QJsonArray{ 1, 2, 3 } } },
                    QJsonObject{ { "name", "items" }, { "type", "array" }, { "default", QJsonArray{ QJsonObject{ { "a", 1 } } } } } } );
    const QJsonObject expected{ { "ints", QJsonArray{ 1, 2, 3 } }, { "items", QJsonArray{ QJsonObject{ { "a", 1 } } } } };
    EXPECT_EQ( expected, input.jsonValues() );

    QJsonObject typedInts = fieldSchema( "ints" );
    typedInts.remove( "default" );
    QJsonObject untypedItems = fieldSchema( "items" );
    untypedItems.remove( "default" );
    QMap<QString, QJsonValue> detached;
    input.syncFromSchema( QJsonArray{ typedInts, untypedItems }, detached );
    EXPECT_EQ( expected, input.jsonValues() );
    ASSERT_EQ( 2u, input.items().size() );
    EXPECT_EQ( "IntValues", input.items()[0]->valueField()->keyword() );
    EXPECT_EQ( "Value", input.items()[1]->valueField()->keyword() );
    EXPECT_EQ( "[1,2,3]", input.items()[0]->displayValue() );

    // Number and string lists keep their values
    RimWorkflowTaskInput lists;
    QJsonObject          numbers = fieldSchema( "numbers" );
    numbers["default"]           = QJsonArray{ 1.5, -2.0 };
    QJsonObject names            = fieldSchema( "names" );
    names["default"]             = QJsonArray{ "a", "b c" };
    lists.buildFromSchema( QJsonArray{ numbers, names } );
    const QJsonObject expectedLists{ { "numbers", QJsonArray{ 1.5, -2.0 } }, { "names", QJsonArray{ "a", "b c" } } };
    EXPECT_EQ( expectedLists, lists.jsonValues() );
    lists.syncFromSchema( QJsonArray{ numbers, names }, detached );
    EXPECT_EQ( expectedLists, lists.jsonValues() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, listValuesAreKeptExactly )
{
    const QJsonObject inputSchema{
        { "properties",
          QJsonObject{ { "ints", QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "type", "integer" } } } } },
                       { "names", QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "type", "string" } } } } },
                       { "optional_ints",
                         QJsonObject{ { "type", "array" },
                                      { "items",
                                        QJsonObject{ { "anyOf",
                                                       QJsonArray{ QJsonObject{ { "type", "integer" } },
                                                                   QJsonObject{ { "type", "null" } } } } } } } } } } };
    auto fieldSchema = [&]( const QString& name, const QJsonArray& value )
    {
        QJsonObject schema = RimWorkflowSchemaTools::configFieldSchema( name, inputSchema, {}, {} );
        schema["default"]  = value;
        return schema;
    };

    // The list editors cannot hold null items
    EXPECT_FALSE( fieldSchema( "optional_ints", {} ).contains( "item_type" ) );

    // Values the list editors cannot hold exactly are edited as JSON text
    const QJsonArray exactFields{ fieldSchema( "ints", QJsonArray{ 1, 2 } ), fieldSchema( "names", QJsonArray{ "a", "b c" } ) };
    const QJsonArray textFields{ fieldSchema( "ints", QJsonArray{ 2147483648.0, 1.5 } ), fieldSchema( "names", QJsonArray{ "", " ", "a" } ) };
    for ( const QJsonArray& fields : { exactFields, textFields } )
    {
        RimWorkflowTaskInput input;
        input.buildFromSchema( fields );
        const QJsonObject expected{ { "ints", fields[0].toObject().value( "default" ) }, { "names", fields[1].toObject().value( "default" ) } };
        EXPECT_EQ( expected, input.jsonValues() );
        EXPECT_EQ( fields == exactFields ? "IntValues" : "Value", input.items()[0]->valueField()->keyword() );
        EXPECT_EQ( fields == exactFields ? "StringValues" : "Value", input.items()[1]->valueField()->keyword() );

        // The values survive the project file format
        RimWorkflowTaskInput read;
        read.buildFromSchema( fields );
        readThroughProjectFile( input, read );
        EXPECT_EQ( expected, read.jsonValues() );
    }

    // An edited list is stored
    RimWorkflowTaskInput input;
    input.buildFromSchema( exactFields );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[1]->valueField()->uiCapability(),
                                                                 QVariantList{ QString( "d e" ), QString( "f" ) } );
    RimWorkflowTaskInput read;
    read.buildFromSchema( exactFields );
    readThroughProjectFile( input, read );
    EXPECT_EQ( QJsonArray( { "d e", "f" } ), read.jsonValues().value( "names" ).toArray() );

    // ... and copied to a duplicated task
    RimWorkflowTaskInput copy;
    copy.buildFromSchema( exactFields );
    copy.copyValuesFrom( input );
    EXPECT_EQ( QJsonArray( { "d e", "f" } ), copy.jsonValues().value( "names" ).toArray() );

    // Text that is not a JSON list, e.g. a list being typed, is kept as JSON text when the task inputs are synced
    RimWorkflowTaskInput typing;
    typing.buildFromSchema( textFields );
    ASSERT_EQ( "Value", typing.items()[0]->valueField()->keyword() );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( typing.items()[0]->valueField()->uiCapability(), QString( "[1, 2" ) );
    ASSERT_EQ( QJsonValue( "[1, 2" ), typing.jsonValues().value( "ints" ) );

    QJsonArray fieldsWithoutDefaults;
    for ( const QJsonValue& field : textFields )
    {
        QJsonObject schema = field.toObject();
        schema.remove( "default" );
        fieldsWithoutDefaults.append( schema );
    }
    QMap<QString, QJsonValue> detached;
    typing.syncFromSchema( fieldsWithoutDefaults, detached );
    EXPECT_EQ( "Value", typing.items()[0]->valueField()->keyword() );
    EXPECT_EQ( QJsonValue( "[1, 2" ), typing.jsonValues().value( "ints" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, dictFieldsAreEditedAsTables )
{
    auto dictOf = []( const QJsonObject& valueSchema )
    { return QJsonObject{ { "type", "object" }, { "additionalProperties", valueSchema } }; };
    const QJsonObject inputSchema{ { "$defs", QJsonObject{ { "Item", QJsonObject{ { "type", "object" }, { "properties", QJsonObject{} } } } } },
                                   { "properties",
                                     QJsonObject{ { "paths", dictOf( QJsonObject{ { "type", "string" }, { "format", "path" } } ) },
                                                  { "counts", dictOf( QJsonObject{ { "type", "integer" } } ) },
                                                  { "optional_names",
                                                    QJsonObject{ { "anyOf",
                                                                   QJsonArray{ dictOf( QJsonObject{ { "type", "string" } } ),
                                                                               QJsonObject{ { "type", "null" } } } } } },
                                                  { "items", dictOf( QJsonObject{ { "$ref", "#/$defs/Item" } } ) },
                                                  { "optional_values",
                                                    dictOf( QJsonObject{ { "anyOf",
                                                                           QJsonArray{ QJsonObject{ { "type", "integer" } },
                                                                                       QJsonObject{ { "type", "null" } } } } } ) } } } };
    const QJsonObject properties = inputSchema.value( "properties" ).toObject();

    auto fieldSchema = [&]( const QString& name ) { return RimWorkflowSchemaTools::configFieldSchema( name, inputSchema, {}, {} ); };
    EXPECT_EQ( "path", fieldSchema( "paths" ).value( "dict_value_type" ).toString() );
    EXPECT_EQ( "object", fieldSchema( "paths" ).value( "type" ).toString() );
    EXPECT_EQ( "integer", fieldSchema( "counts" ).value( "dict_value_type" ).toString() );
    EXPECT_EQ( "string", fieldSchema( "optional_names" ).value( "dict_value_type" ).toString() );
    EXPECT_TRUE( RimWorkflowSchemaTools::isConfigurable( properties.value( "paths" ).toObject(), inputSchema ) );

    // Dicts of models and of optional values are connected, not entered
    EXPECT_FALSE( fieldSchema( "items" ).contains( "dict_value_type" ) );
    EXPECT_FALSE( fieldSchema( "optional_values" ).contains( "dict_value_type" ) );
    EXPECT_FALSE( RimWorkflowSchemaTools::isConfigurable( properties.value( "items" ).toObject(), inputSchema ) );

    QJsonObject paths  = fieldSchema( "paths" );
    paths["default"]   = QJsonObject{ { "grid", "/data/grid.roff" }, { "wells", "/data/wells" } };
    QJsonObject counts = fieldSchema( "counts" );
    counts["default"]  = QJsonObject{ { "a", 1 }, { "b", -2 } };

    RimWorkflowTaskInput input;
    input.buildFromSchema( QJsonArray{ paths, counts } );
    const QJsonObject expected{ { "paths", paths["default"] }, { "counts", counts["default"] } };
    EXPECT_EQ( expected, input.jsonValues() );
    EXPECT_EQ( "{\"a\":1,\"b\":-2}", input.items()[1]->displayValue() );

    // The values survive the project file format, a sync and a duplication
    RimWorkflowTaskInput read;
    read.buildFromSchema( QJsonArray{ fieldSchema( "paths" ), fieldSchema( "counts" ) } );
    readThroughProjectFile( input, read );
    EXPECT_EQ( expected, read.jsonValues() );

    QMap<QString, QJsonValue> detached;
    read.syncFromSchema( QJsonArray{ fieldSchema( "paths" ), fieldSchema( "counts" ) }, detached );
    EXPECT_EQ( expected, read.jsonValues() );

    RimWorkflowTaskInput copy;
    copy.buildFromSchema( QJsonArray{ fieldSchema( "paths" ), fieldSchema( "counts" ) } );
    copy.copyValuesFrom( input );
    EXPECT_EQ( expected, copy.jsonValues() );

    // Rows added without a key are kept, but not part of the value; a removed row is
    auto* binding = dynamic_cast<RimWorkflowDictBinding*>( input.items()[1] );
    ASSERT_TRUE( binding );
    binding->addEntryByUi()->setValue( 5 );
    input.syncFromSchema( QJsonArray{ fieldSchema( "paths" ), fieldSchema( "counts" ) }, detached );
    EXPECT_EQ( 3u, binding->entries().size() );
    EXPECT_EQ( expected, input.jsonValues() );

    binding->removeEntryByUi( binding->entries().front() );
    EXPECT_EQ( QJsonObject( { { "b", -2 } } ), input.jsonValues().value( "counts" ).toObject() );

    // Removing all rows leaves a field that is not required unset, and a required field empty
    while ( !binding->entries().empty() )
        binding->removeEntryByUi( binding->entries().front() );
    EXPECT_FALSE( input.jsonValues().contains( "counts" ) );
    EXPECT_EQ( "(not set)", binding->displayValue() );
    input.syncFromSchema( QJsonArray{ fieldSchema( "paths" ), fieldSchema( "counts" ) }, detached );
    EXPECT_FALSE( input.jsonValues().contains( "counts" ) );

    QJsonObject requiredCounts = counts;
    requiredCounts["required"] = true;
    RimWorkflowTaskInput requiredInput;
    requiredInput.buildFromSchema( QJsonArray{ requiredCounts } );
    auto* requiredBinding = dynamic_cast<RimWorkflowDictBinding*>( requiredInput.items()[0] );
    ASSERT_TRUE( requiredBinding );
    while ( !requiredBinding->entries().empty() )
        requiredBinding->removeEntryByUi( requiredBinding->entries().front() );
    EXPECT_EQ( QJsonValue( QJsonObject() ), requiredInput.jsonValues().value( "counts" ) );

    // Duplicate keys are flagged, and the last row is used
    RimWorkflowTaskInput duplicates;
    duplicates.buildFromSchema( QJsonArray{ counts } );
    auto* duplicateBinding = dynamic_cast<RimWorkflowDictBinding*>( duplicates.items()[0] );
    ASSERT_TRUE( duplicateBinding );
    duplicateBinding->addEntry( "a", 3 );
    duplicateBinding->removeEntryByUi( duplicateBinding->entries()[1] );
    ASSERT_EQ( 2u, duplicateBinding->entries().size() );
    EXPECT_TRUE( duplicateBinding->entries()[0]->isDuplicateKey() );
    EXPECT_TRUE( duplicateBinding->entries()[1]->isDuplicateKey() );
    EXPECT_EQ( QJsonObject( { { "a", 3 } } ), duplicates.jsonValues().value( "counts" ).toObject() );
    duplicateBinding->removeEntryByUi( duplicateBinding->entries()[0] );
    EXPECT_FALSE( duplicateBinding->entries()[0]->isDuplicateKey() );

    // Integer values are only read from integral numbers within the range of a 64-bit integer
    RimWorkflowDictEntry entry;
    entry.setValueType( "integer" );
    for ( const auto& [value, expectedInt] : std::vector<std::pair<QJsonValue, qint64>>{ { 2.0, 2 },
                                                                                         { " 7 ", 7 },
                                                                                         { 2.5, 0 },
                                                                                         { 1e12, 1000000000000 },
                                                                                         { " 9007199254740993 ", 9007199254740993 },
                                                                                         { 1e30, 0 },
                                                                                         { "a", 0 } } )
    {
        entry.setValue( value );
        EXPECT_EQ( QJsonValue( expectedInt ), entry.value() );
    }

    // Number and boolean values are also read from texts
    entry.setValueType( "number" );
    for ( const auto& [value, expectedNumber] : std::vector<std::pair<QJsonValue, double>>{ { 2.5, 2.5 }, { " 1.5 ", 1.5 }, { "a", 0.0 } } )
    {
        entry.setValue( value );
        EXPECT_EQ( QJsonValue( expectedNumber ), entry.value() );
    }

    entry.setValueType( "boolean" );
    for ( const auto& [value, expectedBool] :
          std::vector<std::pair<QJsonValue, bool>>{ { true, true }, { "True", true }, { "false", false }, { 1, true }, { 0, false }, { "yes", false } } )
    {
        entry.setValue( value );
        EXPECT_EQ( QJsonValue( expectedBool ), entry.value() );
    }
}

//--------------------------------------------------------------------------------------------------
/// Dicts of the ResInsight objects supported as single-value fields (EclipseCase, WellPath, View)
/// are configurable and edited as tables, with missing references kept for run time.
//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, dictOfResInsightObjectsAreEditedAsTables )
{
    auto dictOf = []( const QJsonObject& valueSchema )
    { return QJsonObject{ { "type", "object" }, { "additionalProperties", valueSchema } }; };

    // The shape taskmaestro generates for an ObjectModel[<rips class>] field, see
    // RimWorkflowDescribeTools-Test's describe.json fixture
    auto objectModelOf = []( const QString& pythonType )
    {
        return QJsonObject{ { "type", "object" },
                            { "properties",
                              QJsonObject{
                                  { "value", QJsonObject{ { "x-taskmaestro-opaque", true }, { "x-taskmaestro-python-type", pythonType } } } } },
                            { "required", QJsonArray{ "value" } } };
    };

    const QJsonObject inputSchema{
        { "properties",
          QJsonObject{ { "cases", dictOf( objectModelOf( "rips.generated.generated_classes.Reservoir" ) ) },
                       { "well_paths", dictOf( objectModelOf( "rips.generated.generated_classes.WellPath" ) ) },
                       { "views", dictOf( objectModelOf( "rips.generated.generated_classes.EclipseView" ) ) },
                       { "bare_wells",
                         dictOf( QJsonObject{ { "x-taskmaestro-opaque", true }, { "x-taskmaestro-python-type", "rips.WellPath" } } ) },
                       { "opaque_things", dictOf( objectModelOf( "rips.instance.Instance" ) ) } } } };
    const QJsonObject properties = inputSchema.value( "properties" ).toObject();

    auto configField = [&]( const QString& name ) { return RimWorkflowSchemaTools::configField( name, inputSchema, {}, {} ); };

    EXPECT_EQ( "EclipseCase", configField( "cases" ).dictValueType );
    EXPECT_EQ( "WellPath", configField( "well_paths" ).dictValueType );
    EXPECT_EQ( "View", configField( "views" ).dictValueType );

    EXPECT_FALSE( configField( "bare_wells" ).dictValueType );
    EXPECT_FALSE( RimWorkflowSchemaTools::isConfigurable( properties.value( "bare_wells" ).toObject(), inputSchema ) );

    // An object model with no mapped resinsight_type (here Instance) is still not configurable
    EXPECT_FALSE( configField( "opaque_things" ).dictValueType );
    EXPECT_FALSE( RimWorkflowSchemaTools::isConfigurable( properties.value( "opaque_things" ).toObject(), inputSchema ) );

    for ( const QString& name : { "cases", "well_paths", "views" } )
    {
        EXPECT_TRUE( RimWorkflowSchemaTools::isConfigurable( properties.value( name ).toObject(), inputSchema ) );
        EXPECT_EQ( RimWorkflowDictBinding::classKeywordStatic(), RimWorkflowTaskInput::bindingClassKeyword( configField( name ).toJson() ) );
    }

    QMap<QString, QJsonValue> noDetachedValues;
    RimWorkflowTaskInput      input;
    input.syncFromFields( { configField( "cases" ), configField( "well_paths" ), configField( "views" ) }, noDetachedValues );

    auto* wellPaths = dynamic_cast<RimWorkflowDictBinding*>( input.items()[1] );
    ASSERT_TRUE( wellPaths );

    // An unresolved name is distinct from an explicitly empty selection.
    RimWorkflowConfigField wellPathsField = configField( "well_paths" );
    wellPathsField.defaultValue =
        QJsonObject{ { "primary", QJsonValue::Null },
                     { "secondary", QJsonObject{ { "__resinsight_ref__", "WellPath" }, { "well_path_name", "Does not exist" } } } };
    wellPaths->applyConfigField( wellPathsField );
    EXPECT_FALSE( input.literalValues().contains( "well_paths" ) );

    ASSERT_EQ( 2u, wellPaths->entries().size() );
    EXPECT_EQ( wellPathsField.defaultValue, input.jsonValues().value( "well_paths" ) );

    // The rows, including their keys and value type, survive the project file format
    RimWorkflowTaskInput read;
    read.syncFromFields( { configField( "cases" ), wellPathsField, configField( "views" ) }, noDetachedValues );
    readThroughProjectFile( input, read );
    auto* readWellPaths = dynamic_cast<RimWorkflowDictBinding*>( read.items()[1] );
    ASSERT_TRUE( readWellPaths );
    ASSERT_EQ( 2u, readWellPaths->entries().size() );
    EXPECT_EQ( "WellPath", readWellPaths->entries().front()->valueType() );
    EXPECT_EQ( wellPathsField.defaultValue, read.jsonValues().value( "well_paths" ) );

    auto*      entry     = readWellPaths->entries().back();
    auto*      selection = entry->findField( "ObjectSelection" )->uiCapability();
    const auto options   = selection->valueOptions();
    ASSERT_EQ( 2, options.size() );
    EXPECT_EQ( "Unresolved: Does not exist", options.back().optionUiText() );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( selection, 0u );
    EXPECT_TRUE( entry->value().isNull() );

    entry->setValue( wellPathsField.defaultValue.toObject().value( "secondary" ) );
    auto* well = new RimWellPath;
    well->setName( "Replacement" );
    RimWellPathCollection::instance()->addWellPath( well );
    const auto liveOptions = selection->valueOptions();
    ASSERT_EQ( 3, liveOptions.size() );
    EXPECT_EQ( "Replacement", liveOptions[1].optionUiText() );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( selection, 1u );
    well->setName( "Renamed" );
    EXPECT_EQ( "Renamed", entry->value().toObject().value( "well_path_name" ).toString() );
    RimWellPathCollection::instance()->deleteWell( well );
    const QJsonObject renamed{ { "__resinsight_ref__", "WellPath" }, { "well_path_name", "Renamed" } };
    EXPECT_EQ( renamed, entry->value().toObject() );
    EXPECT_EQ( "Unresolved: Renamed", selection->valueOptions().back().optionUiText() );

    readThroughProjectFile( read, input );
    auto* restored = wellPaths->entries().back();
    EXPECT_EQ( QJsonValue( renamed ), restored->value() );
    restored->setValue( QJsonValue::Null );
    EXPECT_TRUE( restored->value().isNull() );
    RiaApplication::instance()->closeProject();
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, copiedObjectDictKeepsTheLastKnownWellName )
{
    RimWorkflowConfigField field;
    field.name          = "wells";
    field.type          = "object";
    field.dictValueType = "WellPath";

    // The job must be in the project for the well path references to be written and resolved
    auto* workflow = new RimWorkflow;
    RimProject::current()->workflowCollection()->addItem( workflow );
    auto* job = new RimWorkflowJob;
    workflow->addJob( job );
    job->syncTaskConfigs( { { "source", "", "", { field } }, { "target", "", "", { field } } } );

    auto* well = new RimWellPath;
    well->setName( "Original" );
    RimWellPathCollection::instance()->addWellPath( well );

    auto* source = dynamic_cast<RimWorkflowDictBinding*>( job->taskInput( "source" )->items()[0] );
    auto* target = dynamic_cast<RimWorkflowDictBinding*>( job->taskInput( "target" )->items()[0] );
    ASSERT_TRUE( source && target );
    source->addEntry( "primary", QJsonObject{ { "__resinsight_ref__", "WellPath" }, { "well_path_name", "Original" } } );

    job->copyTaskInputValues( "source", "target" );
    ASSERT_EQ( 1u, target->entries().size() );
    auto* copied = target->entries().front();

    well->setName( "Renamed" );
    RimWellPathCollection::instance()->deleteWell( well );
    EXPECT_EQ( QJsonValue( QJsonObject{ { "__resinsight_ref__", "WellPath" }, { "well_path_name", "Renamed" } } ), copied->value() );
    RiaApplication::instance()->closeProject();
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, objectDictRequiresASelectionForEachEffectiveKey )
{
    RimWorkflowConfigField field;
    field.name          = "wells";
    field.type          = "object";
    field.dictValueType = "WellPath";
    field.nullable      = true;
    field.explicitNull  = true;
    field.defaultValue  = QJsonValue::Null;

    RimWorkflowJob job;
    auto*          input = new RimWorkflowTaskInput;
    input->setTaskName( "load" );
    job.setTaskInputs( { input } );
    QMap<QString, QJsonValue> detached;
    input->syncFromFields( { field }, detached );
    auto* dict = dynamic_cast<RimWorkflowDictBinding*>( input->items().front() );
    ASSERT_TRUE( dict );
    EXPECT_TRUE( job.inputValidationError().isEmpty() );

    auto* draft = dict->addEntryByUi();
    EXPECT_TRUE( job.inputValidationError().isEmpty() );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( draft->findField( "Key" )->uiCapability(), QString( "primary" ) );
    EXPECT_EQ( "Select an object for load.wells at key 'primary' or remove the entry.", job.inputValidationError() );

    // An unresolved reference is valid for the runner, and the last row wins.
    dict->addEntry( "primary", QJsonObject{ { "__resinsight_ref__", "WellPath" }, { "well_path_name", "Unknown" } } );
    EXPECT_TRUE( job.inputValidationError().isEmpty() );
    dict->addEntry( "primary", QJsonValue::Null );
    EXPECT_FALSE( job.inputValidationError().isEmpty() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, emptyDictFieldsAndTheModelDefault )
{
    const QJsonObject valueSchema{ { "type", "integer" } };
    const QJsonObject inputSchema{
        { "properties",
          QJsonObject{ { "with_default",
                         QJsonObject{ { "type", "object" }, { "additionalProperties", valueSchema }, { "default", QJsonObject{ { "a", 1 } } } } },
                       { "no_default", QJsonObject{ { "type", "object" }, { "additionalProperties", valueSchema } } } } } };
    auto fieldSchema = [&]( const QString& name ) { return RimWorkflowSchemaTools::configFieldSchema( name, inputSchema, {}, {} ); };
    EXPECT_TRUE( fieldSchema( "with_default" ).value( "dict_default_has_entries" ).toBool() );
    EXPECT_FALSE( fieldSchema( "no_default" ).contains( "dict_default_has_entries" ) );

    RimWorkflowTaskInput input;
    input.buildFromSchema( QJsonArray{ fieldSchema( "with_default" ), fieldSchema( "no_default" ) } );
    auto* withDefault = dynamic_cast<RimWorkflowDictBinding*>( input.items()[0] );
    auto* noDefault   = dynamic_cast<RimWorkflowDictBinding*>( input.items()[1] );
    ASSERT_TRUE( withDefault && noDefault );

    // Removing the rows of the model default gives an empty dict, not the model default
    while ( !withDefault->entries().empty() )
        withDefault->removeEntryByUi( withDefault->entries().front() );
    EXPECT_EQ( QJsonValue( QJsonObject() ), input.jsonValues().value( "with_default" ) );

    // A row without a key leaves the field unset until a key is entered, and survives a sync
    noDefault->addEntryByUi()->setValue( 5 );
    noDefault->removeEntryByUi( noDefault->addEntry( "tmp", 1 ) );
    EXPECT_EQ( 1u, noDefault->entries().size() );
    EXPECT_FALSE( input.jsonValues().contains( "no_default" ) );
    QMap<QString, QJsonValue> detached;
    input.syncFromSchema( QJsonArray{ fieldSchema( "with_default" ), fieldSchema( "no_default" ) }, detached );
    EXPECT_EQ( 1u, noDefault->entries().size() );
    EXPECT_FALSE( input.jsonValues().contains( "no_default" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, dictValuesFromInputYamlAreKeptExactly )
{
    const QJsonObject inputSchema{
        { "properties",
          QJsonObject{ { "paths",
                         QJsonObject{ { "type", "object" },
                                      { "additionalProperties", QJsonObject{ { "type", "string" }, { "format", "path" } } } } },
                       { "counts", QJsonObject{ { "type", "object" }, { "additionalProperties", QJsonObject{ { "type", "integer" } } } } } } } };

    // An empty key is a key, and integers outside the range of int are kept
    const QJsonObject configValues = QJsonDocument::fromJson( R"({"paths": {"": "file.roff", "grid": "grid.roff"},
                                                                  "counts": {"big": 2147483648, "huge": 9007199254740993}})" )
                                         .object();
    ASSERT_EQ( QJsonValue( qint64( 9007199254740993 ) ), configValues.value( "counts" ).toObject().value( "huge" ) );
    auto fields = [&]()
    {
        return QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "paths", inputSchema, {}, configValues ),
                           RimWorkflowSchemaTools::configFieldSchema( "counts", inputSchema, {}, configValues ) };
    };

    RimWorkflowTaskInput input;
    input.buildFromSchema( fields() );
    EXPECT_EQ( configValues, input.jsonValues() );
    EXPECT_EQ( configValues, input.literalValues() );

    QMap<QString, QJsonValue> detached;
    input.syncFromSchema( fields(), detached );
    EXPECT_EQ( configValues, input.jsonValues() );

    RimWorkflowTaskInput read;
    read.buildFromSchema( fields() );
    readThroughProjectFile( input, read );
    EXPECT_EQ( configValues, read.jsonValues() );
    read.syncFromSchema( fields(), detached );
    EXPECT_EQ( configValues, read.jsonValues() );

    // A row added in the table is part of the value when a key is entered, also an empty key
    auto* binding = dynamic_cast<RimWorkflowDictBinding*>( input.items()[0] );
    ASSERT_TRUE( binding );
    auto* added = binding->addEntryByUi();
    added->setValue( "other.roff" );
    EXPECT_FALSE( added->isDuplicateKey() );
    EXPECT_EQ( configValues, input.jsonValues() );

    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( added->findField( "Key" )->uiCapability(), QString( "other" ) );
    EXPECT_TRUE( added->isKeyEntered() );
    EXPECT_EQ( QJsonValue( "other.roff" ), input.jsonValues().value( "paths" ).toObject().value( "other" ) );

    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( added->findField( "Key" )->uiCapability(), QString() );
    EXPECT_TRUE( added->isDuplicateKey() );
    EXPECT_EQ( QJsonValue( "other.roff" ), input.jsonValues().value( "paths" ).toObject().value( "" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, dictAndEnumListValuesOfOtherTypesAreKept )
{
    const QJsonObject inputSchema{
        { "properties",
          QJsonObject{ { "names", QJsonObject{ { "type", "object" }, { "additionalProperties", QJsonObject{ { "type", "string" } } } } },
                       { "tags",
                         QJsonObject{ { "type", "array" },
                                      { "items", QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "a", "b" } } } } } } } } };

    // Values of the wrong type in input.yaml are kept, also text that is JSON
    for ( const QJsonValue& wrong : { QJsonValue( "text" ), QJsonValue( QJsonArray{ 1, 2 } ), QJsonValue( 3 ), QJsonValue( "" ) } )
    {
        for ( const QJsonValue& tagsValue : { QJsonValue( QJsonObject{ { "x", 1 } } ), QJsonValue( "[\"a\"]" ), QJsonValue( "c" ) } )
        {
            const QJsonObject configValues{ { "names", wrong }, { "tags", tagsValue } };
            auto              fields = [&]()
            {
                return QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "names", inputSchema, {}, configValues ),
                                   RimWorkflowSchemaTools::configFieldSchema( "tags", inputSchema, {}, configValues ) };
            };

            RimWorkflowTaskInput input;
            input.buildFromSchema( fields() );
            EXPECT_EQ( configValues, input.jsonValues() );

            QMap<QString, QJsonValue> detached;
            input.syncFromSchema( fields(), detached );
            EXPECT_EQ( configValues, input.jsonValues() );

            RimWorkflowTaskInput read;
            read.buildFromSchema( QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "names", inputSchema, {}, {} ),
                                              RimWorkflowSchemaTools::configFieldSchema( "tags", inputSchema, {}, {} ) } );
            readThroughProjectFile( input, read );
            EXPECT_EQ( configValues, read.jsonValues() );
        }
    }

    const QJsonObject    configValues{ { "names", "text" }, { "tags", QJsonObject{ { "x", 1 } } } };
    RimWorkflowTaskInput input;
    input.buildFromSchema( QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "names", inputSchema, {}, configValues ),
                                       RimWorkflowSchemaTools::configFieldSchema( "tags", inputSchema, {}, configValues ) } );
    EXPECT_EQ( "text (not a dict)", input.items()[0]->displayValue() );
    EXPECT_EQ( R"({"x":1})", input.items()[1]->displayValue() );

    // Editing the rows or the selection replaces the value
    auto* dict = dynamic_cast<RimWorkflowDictBinding*>( input.items()[0] );
    ASSERT_TRUE( dict );
    auto* added = dict->addEntryByUi();
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( added->findField( "Key" )->uiCapability(), QString( "k" ) );
    EXPECT_EQ( QJsonValue( QJsonObject{ { "k", "" } } ), input.jsonValues().value( "names" ) );

    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[1]->valueField()->uiCapability(), QStringList( { "b" } ) );
    EXPECT_EQ( QJsonValue( QJsonArray{ "b" } ), input.jsonValues().value( "tags" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, enumListPlainTextOfOldProjectFilesIsKept )
{
    const QJsonObject fieldSchema{ { "name", "tags" }, { "type", "array" }, { "item_enum", QJsonArray{ "a", "b" } } };

    // Project files before NotListValue stored a value that is not a list as plain text
    RimWorkflowEnumListBinding binding;
    binding.applySchema( fieldSchema );
    binding.readObjectFromXmlString( R"(<WorkflowEnumListBinding><FieldName>tags</FieldName><HasValue>true</HasValue><Value>c</Value></WorkflowEnumListBinding>)",
                                     caf::PdmDefaultObjectFactory::instance() );
    binding.initAfterReadRecursively();
    EXPECT_EQ( QJsonValue( "c" ), binding.toJsonValue() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, dictStringValuesOfOtherTypesAreText )
{
    RimWorkflowDictEntry entry;
    entry.setValue( true );
    EXPECT_EQ( QJsonValue( "true" ), entry.value() );
    entry.setValue( 2.5 );
    EXPECT_EQ( QJsonValue( "2.5" ), entry.value() );
    entry.setValue( QJsonObject{ { "a", 1 } } );
    EXPECT_EQ( QJsonValue( R"({"a":1})" ), entry.value() );
    entry.setValue( QJsonArray{ 1, "x" } );
    EXPECT_EQ( QJsonValue( R"([1,"x"])" ), entry.value() );
    entry.setValue( QJsonValue::Null );
    EXPECT_EQ( QJsonValue( "" ), entry.value() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, nullableDictNoneIsKept )
{
    const QJsonObject dict{ { "type", "object" }, { "additionalProperties", QJsonObject{ { "type", "string" } } } };
    const QJsonObject inputSchema{ { "properties",
                                     QJsonObject{ { "names",
                                                    QJsonObject{ { "anyOf", QJsonArray{ dict, QJsonObject{ { "type", "null" } } } },
                                                                 { "default", QJsonObject{ { "a", "b" } } } } } } } };
    const QJsonObject none{ { "names", QJsonValue::Null } };
    auto              fields = [&]( const QJsonObject& configValues )
    { return QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "names", inputSchema, {}, configValues ) }; };
    EXPECT_TRUE( fields( {} )[0].toObject().value( "nullable" ).toBool() );
    EXPECT_EQ( RimWorkflowDictBinding::classKeywordStatic(), RimWorkflowTaskInput::bindingClassKeyword( fields( {} )[0].toObject() ) );

    // A None in input.yaml is kept, also when the model default is not None
    RimWorkflowTaskInput input;
    input.buildFromSchema( fields( none ) );
    EXPECT_EQ( none, input.jsonValues() );
    EXPECT_EQ( none, input.literalValues() );
    EXPECT_EQ( "None", input.items()[0]->displayValue() );

    // ... through a sync with the model default, the project file and a removal and return of the field
    QMap<QString, QJsonValue> detached;
    input.syncFromSchema( fields( {} ), detached );
    EXPECT_EQ( none, input.jsonValues() );

    RimWorkflowTaskInput read;
    read.buildFromSchema( fields( {} ) );
    readThroughProjectFile( input, read );
    EXPECT_EQ( none, read.jsonValues() );

    read.syncFromSchema( QJsonArray{}, detached );
    read.syncFromSchema( fields( {} ), detached );
    EXPECT_EQ( none, read.jsonValues() );
    EXPECT_TRUE( detached.isEmpty() );

    // A model default of None is not a value
    const QJsonObject    noneDefault{ { "properties",
                                        QJsonObject{ { "names",
                                                       QJsonObject{ { "anyOf", QJsonArray{ dict, QJsonObject{ { "type", "null" } } } },
                                                                    { "default", QJsonValue::Null } } } } } };
    RimWorkflowTaskInput modelNone;
    modelNone.buildFromSchema( QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "names", noneDefault, {}, {} ) } );
    EXPECT_TRUE( modelNone.jsonValues().isEmpty() );

    // Clearing None gives the rows, and editing the rows clears None
    auto* binding = dynamic_cast<RimWorkflowDictBinding*>( input.items()[0] );
    ASSERT_TRUE( binding );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( binding->findField( "IsNone" )->uiCapability(), false );
    EXPECT_EQ( QJsonValue( QJsonObject() ), input.jsonValues().value( "names" ) );

    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( binding->findField( "IsNone" )->uiCapability(), true );
    EXPECT_EQ( none, input.jsonValues() );
    binding->addEntry( "x", "y" );
    binding->removeEntryByUi( binding->addEntryByUi() );
    EXPECT_EQ( QJsonValue( QJsonObject{ { "x", "y" } } ), input.jsonValues().value( "names" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, enumFieldsAreSelectedFromChoices )
{
    const QJsonObject
        inputSchema{ { "$defs", QJsonObject{ { "Color", QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "red", "blue" } } } } } },
                     { "properties",
                       QJsonObject{ { "result_type", QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "STATIC_NATIVE", "GENERATED" } } } },
                                    { "level", QJsonObject{ { "type", "integer" }, { "enum", QJsonArray{ 1, 2 } } } },
                                    { "color", QJsonObject{ { "$ref", "#/$defs/Color" }, { "default", "blue" } } },
                                    { "single", QJsonObject{ { "type", "string" }, { "const", "only" } } },
                                    { "optional_mode",
                                      QJsonObject{ { "anyOf",
                                                     QJsonArray{ QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "x", "y" } } },
                                                                 QJsonObject{ { "type", "null" } } } },
                                                   { "default", QJsonValue::Null } } } } } };

    auto fieldSchema = [&]( const QString& name ) { return RimWorkflowSchemaTools::configFieldSchema( name, inputSchema, {}, {} ); };
    EXPECT_EQ( QJsonArray( { "STATIC_NATIVE", "GENERATED" } ), fieldSchema( "result_type" ).value( "enum" ).toArray() );
    EXPECT_EQ( QJsonArray( { 1, 2 } ), fieldSchema( "level" ).value( "enum" ).toArray() );
    EXPECT_EQ( QJsonArray( { "red", "blue" } ), fieldSchema( "color" ).value( "enum" ).toArray() );
    EXPECT_EQ( QJsonArray( { "only" } ), fieldSchema( "single" ).value( "enum" ).toArray() );
    EXPECT_EQ( QJsonArray( { "x", "y" } ), fieldSchema( "optional_mode" ).value( "enum" ).toArray() );

    QJsonObject level      = fieldSchema( "level" );
    level["default"]       = 2;
    QJsonObject resultType = fieldSchema( "result_type" );
    resultType["default"]  = "NOT_A_CHOICE";
    const QJsonArray fields{ resultType, level, fieldSchema( "color" ), fieldSchema( "optional_mode" ) };

    RimWorkflowTaskInput input;
    input.buildFromSchema( fields );
    ASSERT_EQ( 4u, input.items().size() );
    for ( auto* binding : input.items() )
        EXPECT_EQ( RimWorkflowEnumBinding::classKeywordStatic(), binding->classKeyword() );

    // Integer choices keep their type, and a model default of None leaves the field unset
    const QJsonObject expected{ { "result_type", "NOT_A_CHOICE" }, { "level", 2 }, { "color", "blue" } };
    EXPECT_EQ( expected, input.jsonValues() );
    EXPECT_EQ( "blue", input.items()[2]->displayValue() );
    EXPECT_EQ( "(not set)", input.items()[3]->displayValue() );

    auto optionTexts = []( RimWorkflowFieldBinding* binding )
    {
        QStringList texts;
        for ( const auto& option : binding->valueField()->uiCapability()->valueOptions() )
            texts.append( option.optionUiText() );
        return texts;
    };
    EXPECT_EQ( QStringList( { "(not set)", "1", "2" } ), optionTexts( input.items()[1] ) );
    EXPECT_EQ( QStringList( { "(not set)", "NOT_A_CHOICE (not a choice)", "STATIC_NATIVE", "GENERATED" } ), optionTexts( input.items()[0] ) );
    EXPECT_EQ( QStringList( { "(not set)", "None", "x", "y" } ), optionTexts( input.items()[3] ) );

    // A selected choice is stored
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[0]->valueField()->uiCapability(), QString( "GENERATED" ) );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[3]->valueField()->uiCapability(), QString( "y" ) );
    const QJsonObject edited{ { "result_type", "GENERATED" }, { "level", 2 }, { "color", "blue" }, { "optional_mode", "y" } };
    EXPECT_EQ( edited, input.jsonValues() );

    RimWorkflowTaskInput read;
    read.buildFromSchema( fields );
    readThroughProjectFile( input, read );
    EXPECT_EQ( edited, read.jsonValues() );
    EXPECT_EQ( QStringList( { "(not set)", "STATIC_NATIVE", "GENERATED" } ), optionTexts( read.items()[0] ) );

    // A required field can only be cleared while it is not set
    QJsonObject required = fieldSchema( "level" );
    required["required"] = true;
    RimWorkflowTaskInput requiredInput;
    requiredInput.buildFromSchema( QJsonArray{ required } );
    EXPECT_EQ( QStringList( { "(not set)", "1", "2" } ), optionTexts( requiredInput.items()[0] ) );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( requiredInput.items()[0]->valueField()->uiCapability(), QString( "1" ) );
    EXPECT_EQ( QStringList( { "1", "2" } ), optionTexts( requiredInput.items()[0] ) );

    // An optional field can be cleared, or set to None
    QMap<QString, QJsonValue> detached;
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( read.items()[3]->valueField()->uiCapability(), QString() );
    EXPECT_FALSE( read.jsonValues().contains( "optional_mode" ) );
    read.syncFromSchema( fields, detached );
    EXPECT_FALSE( read.jsonValues().contains( "optional_mode" ) );

    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( read.items()[3]->valueField()->uiCapability(), QString( "null" ) );
    read.syncFromSchema( fields, detached );
    EXPECT_EQ( QJsonValue( QJsonValue::Null ), read.jsonValues().value( "optional_mode" ) );
    EXPECT_TRUE( read.jsonValues().contains( "optional_mode" ) );
    EXPECT_EQ( "None", read.items()[3]->displayValue() );

    // A None in input.yaml is kept, also when the model default is not None
    const QJsonObject withDefault{
        { "properties", QJsonObject{ { "mode", QJsonObject{ { "enum", QJsonArray{ "x", "y" } }, { "default", "x" } } } } } };
    RimWorkflowTaskInput fromYaml;
    fromYaml.buildFromSchema(
        QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "mode", withDefault, {}, QJsonObject{ { "mode", QJsonValue::Null } } ) } );
    EXPECT_EQ( QJsonObject( { { "mode", QJsonValue::Null } } ), fromYaml.jsonValues() );

    // Strings are quoted when the choices mix strings and numbers
    RimWorkflowTaskInput mixed;
    mixed.buildFromSchema(
        QJsonArray{ QJsonObject{ { "name", "mixed" }, { "required", true }, { "enum", QJsonArray{ 1, "1", "a" } }, { "default", "1" } } } );
    EXPECT_EQ( QStringList( { "1", "\"1\"", "a" } ), optionTexts( mixed.items()[0] ) );
    EXPECT_EQ( "\"1\"", mixed.items()[0]->displayValue() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, enumListFieldsAreSelectedWithCheckBoxes )
{
    const QJsonObject
        inputSchema{ { "$defs", QJsonObject{ { "Level", QJsonObject{ { "type", "integer" }, { "enum", QJsonArray{ 1, 2, 3 } } } } } },
                     { "properties",
                       QJsonObject{ { "tags",
                                      QJsonObject{ { "type", "array" },
                                                   { "items", QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "a", "b", "c" } } } },
                                                   { "default", QJsonArray{ "c", "a" } } } },
                                    { "levels", QJsonObject{ { "type", "array" }, { "items", QJsonObject{ { "$ref", "#/$defs/Level" } } } } },
                                    { "optional_items",
                                      QJsonObject{ { "type", "array" },
                                                   { "items",
                                                     QJsonObject{ { "anyOf",
                                                                    QJsonArray{ QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "x" } } },
                                                                                QJsonObject{ { "type", "null" } } } } } } } } } } };

    auto fieldSchema = [&]( const QString& name ) { return RimWorkflowSchemaTools::configFieldSchema( name, inputSchema, {}, {} ); };
    EXPECT_EQ( QJsonArray( { "a", "b", "c" } ), fieldSchema( "tags" ).value( "item_enum" ).toArray() );
    EXPECT_EQ( QJsonArray( { 1, 2, 3 } ), fieldSchema( "levels" ).value( "item_enum" ).toArray() );
    EXPECT_FALSE( fieldSchema( "optional_items" ).contains( "item_enum" ) );

    QJsonObject levels = fieldSchema( "levels" );
    levels["default"]  = QJsonArray{ 3, 7 };
    const QJsonArray fields{ fieldSchema( "tags" ), levels };

    RimWorkflowTaskInput input;
    input.buildFromSchema( fields );
    ASSERT_EQ( 2u, input.items().size() );
    for ( auto* binding : input.items() )
        EXPECT_EQ( RimWorkflowEnumListBinding::classKeywordStatic(), binding->classKeyword() );

    // The default is kept as given, including values that are not choices
    EXPECT_EQ( ( QJsonObject{ { "tags", QJsonArray{ "c", "a" } }, { "levels", QJsonArray{ 3, 7 } } } ), input.jsonValues() );
    EXPECT_EQ( "c, a", input.items()[0]->displayValue() );

    auto optionTexts = []( RimWorkflowFieldBinding* binding )
    {
        QStringList texts;
        for ( const auto& option : binding->valueField()->uiCapability()->valueOptions() )
            texts.append( option.optionUiText() );
        return texts;
    };
    EXPECT_EQ( QStringList( { "7 (not a choice)", "1", "2", "3" } ), optionTexts( input.items()[1] ) );

    // A selection is listed in the order of the choices, with values that are not choices first
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[0]->valueField()->uiCapability(),
                                                                 QStringList( { "c", "b", "a" } ) );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[1]->valueField()->uiCapability(),
                                                                 QStringList( { "2", "7", "1" } ) );
    const QJsonObject edited{ { "tags", QJsonArray{ "a", "b", "c" } }, { "levels", QJsonArray{ 7, 1, 2 } } };
    EXPECT_EQ( edited, input.jsonValues() );

    RimWorkflowTaskInput read;
    read.buildFromSchema( fields );
    readThroughProjectFile( input, read );
    EXPECT_EQ( edited, read.jsonValues() );
    EXPECT_EQ( QStringList( { "7 (not a choice)", "1", "2", "3" } ), optionTexts( read.items()[1] ) );

    // An empty selection is an empty list
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( read.items()[0]->valueField()->uiCapability(), QStringList() );
    EXPECT_EQ( QJsonValue( QJsonArray() ), read.jsonValues().value( "tags" ) );

    // Duplicate values that are not choices are only listed once
    QJsonObject dupLevels = fieldSchema( "levels" );
    dupLevels["default"]  = QJsonArray{ 7, 7, 1 };
    RimWorkflowTaskInput dupInput;
    dupInput.buildFromSchema( QJsonArray{ dupLevels } );
    EXPECT_EQ( QStringList( { "7 (not a choice)", "1", "2", "3" } ), optionTexts( dupInput.items()[0] ) );

    // A single value is a list of one value
    QJsonObject single = fieldSchema( "levels" );
    single["default"]  = 3;
    RimWorkflowTaskInput singleInput;
    singleInput.buildFromSchema( QJsonArray{ single } );
    EXPECT_EQ( QJsonValue( QJsonArray{ 3 } ), singleInput.jsonValues().value( "levels" ) );

    // A single text that is a choice, or the literal text of one, is also a list of one value
    QJsonObject singleTag = fieldSchema( "tags" );
    singleTag["default"]  = "b";
    single["default"]     = "2";
    QJsonObject other     = fieldSchema( "tags" );
    other["name"]         = "other";
    other["default"]      = "not a choice";
    RimWorkflowTaskInput singleTexts;
    singleTexts.buildFromSchema( QJsonArray{ singleTag, single, other } );
    EXPECT_EQ( QJsonValue( QJsonArray{ "b" } ), singleTexts.jsonValues().value( "tags" ) );
    EXPECT_EQ( QJsonValue( QJsonArray{ 2 } ), singleTexts.jsonValues().value( "levels" ) );
    EXPECT_EQ( QJsonValue( "not a choice" ), singleTexts.jsonValues().value( "other" ) );
    EXPECT_EQ( "not a choice", singleTexts.items()[2]->displayValue() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, nullableEnumListNoneIsKept )
{
    const QJsonObject list{ { "type", "array" }, { "items", QJsonObject{ { "type", "string" }, { "enum", QJsonArray{ "a", "b" } } } } };
    const QJsonObject inputSchema{ { "properties",
                                     QJsonObject{ { "tags",
                                                    QJsonObject{ { "anyOf", QJsonArray{ list, QJsonObject{ { "type", "null" } } } },
                                                                 { "default", QJsonArray{ "a" } } } } } } };
    const QJsonObject none{ { "tags", QJsonValue::Null } };
    auto              fields = [&]( const QJsonObject& configValues )
    { return QJsonArray{ RimWorkflowSchemaTools::configFieldSchema( "tags", inputSchema, {}, configValues ) }; };
    EXPECT_TRUE( fields( {} )[0].toObject().value( "nullable" ).toBool() );
    EXPECT_EQ( RimWorkflowEnumListBinding::classKeywordStatic(), RimWorkflowTaskInput::bindingClassKeyword( fields( {} )[0].toObject() ) );

    // A None in input.yaml is kept, also when the model default is not None
    RimWorkflowTaskInput input;
    input.buildFromSchema( fields( none ) );
    EXPECT_EQ( none, input.jsonValues() );
    EXPECT_EQ( none, input.literalValues() );
    EXPECT_EQ( "None", input.items()[0]->displayValue() );

    // ... through a sync with the model default, the project file and a removal and return of the field
    QMap<QString, QJsonValue> detached;
    input.syncFromSchema( fields( {} ), detached );
    EXPECT_EQ( none, input.jsonValues() );

    RimWorkflowTaskInput read;
    read.buildFromSchema( fields( {} ) );
    readThroughProjectFile( input, read );
    EXPECT_EQ( none, read.jsonValues() );
    EXPECT_EQ( none, read.literalValues() );

    read.syncFromSchema( QJsonArray{}, detached );
    read.syncFromSchema( fields( {} ), detached );
    EXPECT_EQ( none, read.jsonValues() );
    EXPECT_TRUE( detached.isEmpty() );

    // Selecting values clears None, and clearing None without a selection leaves the field unset
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( read.items()[0]->valueField()->uiCapability(), QStringList( { "b" } ) );
    EXPECT_EQ( QJsonValue( QJsonArray{ "b" } ), read.jsonValues().value( "tags" ) );

    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( input.items()[0]->findField( "IsNone" )->uiCapability(), false );
    EXPECT_TRUE( input.jsonValues().isEmpty() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, legacyBindingValuesAreKept )
{
    // Enum and Literal fields used to be string, integer and list bindings
    const QJsonArray  legacyFields{ QJsonObject{ { "name", "mode" }, { "type", "string" }, { "default", "b" } },
                                   QJsonObject{ { "name", "level" }, { "type", "integer" }, { "default", 2 } },
                                   QJsonObject{ { "name", "mixed" }, { "type", "string" }, { "default", "1" } },
                                   QJsonObject{ { "name", "levels" }, { "type", "array" }, { "default", QJsonArray{ "3", 1 } } } };
    const QJsonArray  fields{ QJsonObject{ { "name", "mode" }, { "type", "string" }, { "enum", QJsonArray{ "a", "b" } } },
                             QJsonObject{ { "name", "level" }, { "type", "integer" }, { "enum", QJsonArray{ 1, 2 } } },
                             QJsonObject{ { "name", "mixed" }, { "type", "string" }, { "enum", QJsonArray{ 1, "a" } } },
                             QJsonObject{ { "name", "levels" }, { "type", "array" }, { "item_enum", QJsonArray{ 1, 2, 3 } } } };
    const QJsonObject expected{ { "mode", "b" }, { "level", 2 }, { "mixed", 1 }, { "levels", QJsonArray{ 3, 1 } } };

    // Bindings read from an existing project file
    RimWorkflowTaskInput      input;
    QMap<QString, QJsonValue> detached;
    input.buildFromSchema( legacyFields );
    input.syncFromSchema( fields, detached );
    EXPECT_EQ( expected, input.jsonValues() );
    EXPECT_TRUE( detached.isEmpty() );
    EXPECT_EQ( RimWorkflowEnumBinding::classKeywordStatic(), input.items()[0]->classKeyword() );
    EXPECT_EQ( RimWorkflowEnumListBinding::classKeywordStatic(), input.items()[3]->classKeyword() );

    // Detached values of legacy bindings
    RimWorkflowTaskInput removed;
    removed.buildFromSchema( legacyFields );
    removed.syncFromSchema( QJsonArray{}, detached );
    removed.syncFromSchema( fields, detached );
    EXPECT_EQ( expected, removed.jsonValues() );
    EXPECT_TRUE( detached.isEmpty() );

    // An entered None of a legacy binding is kept
    const QJsonArray legacyOptional{ QJsonObject{ { "name", "mode" },
                                                  { "type", "any" },
                                                  { "default", QJsonValue::Null },
                                                  { RimWorkflowSchemaTools::explicitNullKey(), true } } };
    const QJsonArray optionalFields{
        QJsonObject{ { "name", "mode" }, { "type", "string" }, { "enum", QJsonArray{ "a", 1 } }, { "nullable", true }, { "default", "a" } } };
    const QJsonObject explicitNone{ { "mode", QJsonValue::Null } };

    RimWorkflowTaskInput optionalInput;
    optionalInput.buildFromSchema( legacyOptional );
    ASSERT_EQ( explicitNone, optionalInput.jsonValues() );
    optionalInput.syncFromSchema( optionalFields, detached );
    EXPECT_EQ( explicitNone, optionalInput.jsonValues() );
    EXPECT_EQ( RimWorkflowEnumBinding::classKeywordStatic(), optionalInput.items()[0]->classKeyword() );

    RimWorkflowTaskInput optionalRemoved;
    optionalRemoved.buildFromSchema( legacyOptional );
    optionalRemoved.syncFromSchema( QJsonArray{}, detached );
    optionalRemoved.syncFromSchema( optionalFields, detached );
    EXPECT_EQ( explicitNone, optionalRemoved.jsonValues() );
    EXPECT_TRUE( detached.isEmpty() );

    // A legacy binding that is not set stays unset, also when the new field has a default
    const QJsonArray unsetLegacy{ QJsonObject{ { "name", "mode" }, { "type", "string" } },
                                  QJsonObject{ { "name", "levels" }, { "type", "array" } } };
    const QJsonArray withDefaults{ QJsonObject{ { "name", "mode" }, { "type", "string" }, { "enum", QJsonArray{ "a", "b" } }, { "default", "a" } },
                                   QJsonObject{ { "name", "levels" },
                                                { "type", "array" },
                                                { "item_enum", QJsonArray{ 1, 2 } },
                                                { "default", QJsonArray{ 1 } } } };

    RimWorkflowTaskInput unsetInput;
    unsetInput.buildFromSchema( unsetLegacy );
    ASSERT_TRUE( unsetInput.jsonValues().isEmpty() );
    unsetInput.syncFromSchema( withDefaults, detached );
    EXPECT_TRUE( unsetInput.jsonValues().isEmpty() );
    EXPECT_EQ( RimWorkflowEnumBinding::classKeywordStatic(), unsetInput.items()[0]->classKeyword() );
    EXPECT_EQ( RimWorkflowEnumListBinding::classKeywordStatic(), unsetInput.items()[1]->classKeyword() );

    // A field without a legacy binding gets the default
    RimWorkflowTaskInput newInput;
    newInput.syncFromSchema( withDefaults, detached );
    EXPECT_EQ( ( QJsonObject{ { "mode", "a" }, { "levels", QJsonArray{ 1 } } } ), newInput.jsonValues() );
}

//--------------------------------------------------------------------------------------------------
/// A nested task with an input that has a value in the inner workflow
//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowJobSync, valuesOfTheNestedWorkflowAreFollowedUntilChanged )
{
    // An undefined value is a required input
    auto outer = []( const QJsonValue& startMd, const QJsonObject& input = {} )
    {
        QJsonObject startMdSchema{ { "type", "number" } };
        QJsonArray  required;
        if ( startMd.isUndefined() )
            required.append( "start_md" );
        else
            startMdSchema["default"] = startMd;

        RimWorkflowDefinitionNode node;
        node.name   = "perforate";
        node.nested = RimWorkflowNestedRef{ .workflow = "../inner/workflow.yaml" };
        node.taskId = node.nested->taskId();

        RimWorkflowDefinition definition;
        definition.taskTypes[node.taskId] = RimWorkflowTaskType(
            QJsonObject{ { "id", node.taskId },
                         { "input_schema",
                           QJsonObject{ { "type", "object" },
                                        { "properties",
                                          QJsonObject{ { "start_md", startMdSchema },
                                                       { "comment", QJsonObject{ { "type", "string" }, { "default", QJsonValue::Null } } } } },
                                        { "required", required } } } } );
        definition.nodes.push_back( node );
        if ( !input.isEmpty() ) definition.inputs["perforate"] = input;
        return RimWorkflowDefinitionTools::normalize( definition );
    };
    auto shown = []( const RimWorkflowJob& job ) { return job.taskInputs().front()->items().front()->toJsonValue(); };
    auto used  = []( const RimWorkflowJob& job ) { return job.inputValues().value( "perforate" ).toObject(); };

    // The input is shown with its value, but the outer workflow does not store it
    const auto definition = outer( 2400 );
    EXPECT_EQ( QStringList( { "start_md" } ), definition.findNode( "perforate" )->configFields );
    EXPECT_FALSE( RimWorkflowDefinitionTools::setOptionalInputConfigured( definition, "perforate", "start_md", false ).has_value() );
    RimWorkflowJob job;
    job.syncTaskInputs( graphTasks( definition ) );
    EXPECT_EQ( 2400.0, shown( job ).toDouble() );
    EXPECT_TRUE( used( job ).isEmpty() );
    EXPECT_TRUE( job.literalInputValues().value( "perforate" ).isEmpty() );

    job.syncTaskInputs( graphTasks( outer( 2500 ) ) );
    EXPECT_EQ( 2500.0, shown( job ).toDouble() );

    // A value that is removed from the inner workflow must be entered
    job.syncTaskInputs( graphTasks( outer( QJsonValue::Undefined ) ) );
    EXPECT_TRUE( shown( job ).isNull() );
    job.syncTaskInputs( graphTasks( outer( 2500 ) ) );
    EXPECT_EQ( 2500.0, shown( job ).toDouble() );

    // A value of the outer workflow is kept when the inner workflow changes
    RimWorkflowJob changed;
    changed.syncTaskInputs( graphTasks( outer( 2400, { { "start_md", 2450 } } ) ) );
    changed.syncTaskInputs( graphTasks( outer( 2500 ) ) );
    EXPECT_EQ( QJsonObject( { { "start_md", 2450.0 } } ), used( changed ) );
    EXPECT_EQ( used( changed ), changed.literalInputValues().value( "perforate" ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, rollbackRestoresOnlyOriginalYamlFiles )
{
    QTemporaryDir folder;
    ASSERT_TRUE( folder.isValid() );
    QFile workflow( folder.filePath( "workflow.yaml" ) );
    ASSERT_TRUE( workflow.open( QIODevice::WriteOnly ) );
    ASSERT_EQ( 8, workflow.write( "original" ) );
    workflow.close();
    const auto snapshot = RimWorkflowFiles::readYaml( folder.path() );
    ASSERT_TRUE( workflow.open( QIODevice::WriteOnly ) );
    ASSERT_EQ( 7, workflow.write( "changed" ) );
    workflow.close();
    QFile input( folder.filePath( "input.yaml" ) );
    ASSERT_TRUE( input.open( QIODevice::WriteOnly ) );
    input.close();
    RimWorkflowFiles::restoreYaml( folder.path(), snapshot );
    EXPECT_FALSE( input.exists() );
    ASSERT_TRUE( workflow.open( QIODevice::ReadOnly ) );
    EXPECT_EQ( QByteArray( "original" ), workflow.readAll() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, missingSourcesDoNotWriteFiles )
{
    QTemporaryDir folder;
    ASSERT_TRUE( folder.isValid() );
    RimWorkflow workflow;
    workflow.setWorkflowDirectory( folder.path() );
    QString error;
    EXPECT_FALSE( workflow.loadFromDirectory( &error ) );
    EXPECT_EQ( "Missing workflow.yaml", error );
    workflow.setUnsavedDefinition( loadDataDefinition() );
    EXPECT_FALSE( workflow.prepareRunSource( {} ) );
    EXPECT_FALSE( workflow.saveAs( {} ) );
    EXPECT_TRUE( QDir( folder.path() ).isEmpty() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, copyPythonModules )
{
    QTemporaryDir directory;
    ASSERT_TRUE( directory.isValid() );
    const QDir root( directory.path() );
    auto       write = [&root]( const QString& path, const QByteArray& content )
    {
        QDir().mkpath( QFileInfo( root.absoluteFilePath( path ) ).absolutePath() );
        QFile file( root.absoluteFilePath( path ) );
        return file.open( QIODevice::WriteOnly ) && file.write( content ) == content.size();
    };
    ASSERT_TRUE( write( "source/tasks.py", "new" ) );
    ASSERT_TRUE( write( "source/workflow.yaml", "" ) );
    ASSERT_TRUE( write( "source/helpers/__init__.py", "" ) );
    ASSERT_TRUE( write( "source/helpers/math.py", "" ) );
    ASSERT_TRUE( write( "source/helpers/__pycache__/math.pyc", "" ) );
    ASSERT_TRUE( write( "source/data/values.py", "" ) );
    ASSERT_TRUE( write( "target/tasks.py", "existing" ) );

    ASSERT_TRUE( RimWorkflow::copyPythonModules( root.absoluteFilePath( "source" ), root.absoluteFilePath( "target" ) ).has_value() );
    EXPECT_TRUE( root.exists( "target/helpers/__init__.py" ) );
    EXPECT_TRUE( root.exists( "target/helpers/math.py" ) );
    EXPECT_FALSE( root.exists( "target/helpers/__pycache__" ) );
    EXPECT_FALSE( root.exists( "target/data" ) );
    EXPECT_FALSE( root.exists( "target/workflow.yaml" ) );

    QFile existing( root.absoluteFilePath( "target/tasks.py" ) );
    ASSERT_TRUE( existing.open( QIODevice::ReadOnly ) );
    EXPECT_EQ( "existing", existing.readAll() );

    // A target that cannot be created is reported
    ASSERT_TRUE( write( "blocked", "" ) );
    EXPECT_FALSE( RimWorkflow::copyPythonModules( root.absoluteFilePath( "source" ), root.absoluteFilePath( "blocked/target" ) ).has_value() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, nestedPathsAreRelativeToTheTargetOfALinkedFolder )
{
    QTemporaryDir folder;
    ASSERT_TRUE( folder.isValid() );
    const QDir root( QFileInfo( folder.path() ).canonicalFilePath() );
    ASSERT_TRUE( root.mkpath( "repo/examples/outer" ) );
    ASSERT_TRUE( root.mkpath( "workflows" ) );
    // On Windows, QFile::link creates a shortcut file instead of a symbolic link to the folder
    const QString linkPath = root.filePath( "workflows/outer" );
    if ( !QFile::link( root.filePath( "repo/examples/outer" ), linkPath ) || !QFileInfo( linkPath ).isSymLink() ||
         !QFileInfo( linkPath ).isDir() )
    {
        GTEST_SKIP() << "Symbolic links to folders are not supported";
    }

    RimWorkflow workflow;
    workflow.setWorkflowDirectory( root.filePath( "workflows/outer" ) );
    EXPECT_EQ( root.filePath( "repo/examples/outer" ), workflow.nestedBaseDirectory() );

    // The inner workflow is not saved yet, so it is described without running taskmaestro
    const auto inner = workflow.describeNestedWorkflow( root.filePath( "workflows/inner" ) );
    ASSERT_TRUE( inner.has_value() ) << inner.error().toStdString();
    EXPECT_EQ( "../../../workflows/inner/workflow.yaml", inner->ref.workflow );

    // The link and its target are the same workflow
    EXPECT_FALSE( workflow.describeNestedWorkflow( root.filePath( "repo/examples/outer" ) ).has_value() );

    // A folder that does not exist yet, inside a linked folder
    EXPECT_EQ( root.filePath( "repo/examples/outer/new/sub" ),
               RimWorkflowFiles::canonicalDirectory( root.filePath( "workflows/outer/new/sub" ) ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, changedJobValuesAreUnsaved )
{
    RimWorkflow workflow;
    workflow.setUnsavedDefinition( loadDataDefinition() );
    EXPECT_FALSE( workflow.hasUnsavedInputValues() );

    auto definition                         = loadDataDefinition();
    definition.inputs["load_model"]["path"] = "/other/grid.roff";
    RimWorkflowJob other;
    other.syncTaskInputs( graphTasks( definition ) );
    readThroughProjectFile( *other.taskInput( "load_model" ), *workflow.jobs().front()->taskInput( "load_model" ) );
    EXPECT_TRUE( workflow.hasUnsavedInputValues() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, unsavedInnerWorkflowsAreFoundAtAnyDepth )
{
    QTemporaryDir folder;
    ASSERT_TRUE( folder.isValid() );
    const QDir root( folder.path() );

    RimWorkflowCollection collection;
    auto                  add = [&]( const QString& name, const QStringList& nested )
    {
        auto definition = loadDataDefinition();
        for ( const QString& innerName : nested )
        {
            const RimWorkflowNestedRef ref{ .workflow = QString( "../%1/workflow.yaml" ).arg( innerName ) };
            definition.nodes.push_back( { .name = innerName, .taskId = ref.taskId(), .nested = ref } );
        }
        auto* workflow = new RimWorkflow;
        workflow->setUnsavedDefinition( definition, {}, root.filePath( name ) );
        collection.addItem( workflow );
        return workflow;
    };
    // `middle` also runs `outer`, a cycle that must not hang
    RimWorkflow* outer  = add( "outer", { "middle", "inner", "missing" } );
    RimWorkflow* middle = add( "middle", { "inner", "outer" } );
    RimWorkflow* inner  = add( "inner", {} );
    add( "unrelated", {} );

    EXPECT_EQ( ( std::vector<RimWorkflow*>{ inner, middle } ), collection.unsavedInnerWorkflows( outer ) );
    EXPECT_TRUE( collection.unsavedInnerWorkflows( inner ).empty() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, undoRedoAndDirtyState )
{
    RimWorkflow workflow;
    workflow.setUnsavedDefinition( loadDataDefinition() );
    EXPECT_TRUE( workflow.isEditable() );
    EXPECT_TRUE( workflow.isDirty() );
    EXPECT_FALSE( workflow.canUndo() );
    ASSERT_EQ( 1u, workflow.jobs().size() );
    RimWorkflowJob* job = workflow.jobs().front();
    EXPECT_EQ( "/path/to/grid.roff", pathValue( *job, "load_model" ) );

    const int revision = workflow.revision();
    auto      result   = workflow.applyEdit( RimWorkflowDefinitionTools::renameTask( workflow.definition(), "load_model", "load_grid" ),
                                             { { "load_model", "load_grid" } } );
    ASSERT_TRUE( result.has_value() );
    EXPECT_GT( workflow.revision(), revision );
    EXPECT_TRUE( workflow.canUndo() );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( *job, "load_grid" ) );
    EXPECT_TRUE( workflow.uiName().endsWith( " *" ) );

    using Renames = QMap<QString, QString>;
    EXPECT_EQ( ( Renames{ { "load_grid", "load_model" } } ), workflow.undoRenames() );
    EXPECT_TRUE( workflow.redoRenames().isEmpty() );

    workflow.undo();
    EXPECT_EQ( ( Renames{ { "load_model", "load_grid" } } ), workflow.redoRenames() );
    EXPECT_TRUE( workflow.definition().findNode( "load_model" ) );
    EXPECT_EQ( "/path/to/grid.roff", pathValue( *job, "load_model" ) );
    EXPECT_TRUE( workflow.canRedo() );

    workflow.redo();
    EXPECT_TRUE( workflow.definition().findNode( "load_grid" ) );
    EXPECT_FALSE( workflow.canRedo() );

    // Failed edits change nothing
    const auto before = workflow.definition();
    EXPECT_FALSE( workflow.applyEdit( RimWorkflowDefinitionTools::renameTask( before, "load_grid", "bad name" ) ).has_value() );
    EXPECT_EQ( before, workflow.definition() );

    // Read-only workflows cannot be edited
    RimWorkflow readOnly;
    auto        readOnlyDefinition = loadDataDefinition();
    readOnlyDefinition.editable    = false;
    readOnly.loadFromRegistered( QJsonObject{ { "id", "test.workflow" },
                                              { "name", "workflow" },
                                              { "definition", RimWorkflowDefinitionTools::toJson( readOnlyDefinition ) } } );
    EXPECT_FALSE( readOnly.isEditable() );
    EXPECT_FALSE( readOnly.isDirty() );
    EXPECT_FALSE( readOnly.applyEdit( RimWorkflowDefinitionTools::setResultTask( readOnly.definition(), "" ) ).has_value() );
    auto runSource = readOnly.prepareRunSource( {} );
    ASSERT_TRUE( runSource.has_value() );
    EXPECT_EQ( QStringList( { "run", "--registered", "test.workflow" } ), runSource->baseArgs );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, registeredWorkflowWithNestedWorkflowLoads )
{
    // `Workflow.as_task()` in a registered workflow has no task type, only a generated wrapper class
    const QJsonObject describe{ { "workflow", "outer" },
                                { "tasks",
                                  QJsonArray{ QJsonObject{ { "name", "load" }, { "python_type", "pipeline.Load" } },
                                              QJsonObject{ { "name", "analyze" },
                                                           { "python_type", "taskmaestro.workflow_task.WorkflowTask_analyze" } } } } };
    const QJsonObject definition{ { "name", "outer" },
                                  { "editable", false },
                                  { "readonly_reasons", QJsonArray{ "Task 'analyze' is a nested workflow" } },
                                  { "nodes",
                                    QJsonArray{ QJsonObject{ { "name", "load" }, { "task", "pipeline.Load" } },
                                                QJsonObject{ { "name", "analyze" }, { "task", QJsonValue() } } } },
                                  { "edges", QJsonArray{ QJsonObject{ { "from", "load" }, { "to", "analyze" } } } },
                                  { "describe", describe } };

    RimWorkflow workflow;
    QString     error;
    ASSERT_TRUE( workflow.loadFromRegistered( QJsonObject{ { "id", "test.nested" }, { "name", "outer" }, { "definition", definition } }, &error ) )
        << error.toStdString();
    EXPECT_TRUE( workflow.isNestedTask( "analyze" ) );
    EXPECT_FALSE( workflow.isNestedTask( "load" ) );

    auto runSource = workflow.prepareRunSource( {} );
    ASSERT_TRUE( runSource.has_value() );
    EXPECT_EQ( QStringList( { "run", "--registered", "test.nested" } ), runSource->baseArgs );

    // A task without a type is still rejected when it is not a nested workflow
    auto plain        = definition;
    plain["describe"] = QJsonObject{};
    QString plainError;
    EXPECT_FALSE( RimWorkflow().loadFromRegistered( QJsonObject{ { "id", "test.nested" }, { "definition", plain } }, &plainError ) );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, hiddenAndCollapsedTasksFollowRenamesAndRemovals )
{
    RimWorkflow workflow;
    workflow.setUnsavedDefinition( loadDataDefinition() );
    workflow.setTaskHidden( "connect_to_resinsight", true );
    workflow.setTaskHidden( "load_model", true );
    workflow.setTaskCollapsed( "load_model", true );
    EXPECT_FALSE( workflow.canUndo() );

    ASSERT_TRUE( workflow
                     .applyEdit( RimWorkflowDefinitionTools::renameTask( workflow.definition(), "load_model", "load_grid" ),
                                 { { "load_model", "load_grid" } } )
                     .has_value() );
    EXPECT_EQ( ( QStringList{ "connect_to_resinsight", "load_grid" } ), workflow.hiddenTasks() );
    EXPECT_EQ( ( QStringList{ "load_grid" } ), workflow.collapsedTasks() );

    workflow.undo();
    EXPECT_EQ( ( QStringList{ "connect_to_resinsight", "load_model" } ), workflow.hiddenTasks() );
    EXPECT_TRUE( workflow.isTaskCollapsed( "load_model" ) );

    ASSERT_TRUE( workflow.applyEdit( RimWorkflowDefinitionTools::removeTask( workflow.definition(), "load_model" ) ).has_value() );
    EXPECT_EQ( ( QStringList{ "connect_to_resinsight" } ), workflow.hiddenTasks() );
    EXPECT_TRUE( workflow.collapsedTasks().isEmpty() );

    workflow.setTaskHidden( "connect_to_resinsight", false );
    EXPECT_TRUE( workflow.hiddenTasks().isEmpty() );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowEditing, editabilityOfInstalledAndDuplicatedWorkflows )
{
    // An installed workflow is read-only even when its definition is editable,
    // but keeps the editable flag so it can be duplicated
    RimWorkflow installed;
    installed.loadFromRegistered( QJsonObject{ { "id", "test.workflow" },
                                               { "name", "workflow" },
                                               { "definition", RimWorkflowDefinitionTools::toJson( loadDataDefinition() ) } } );
    EXPECT_FALSE( installed.isEditable() );
    EXPECT_TRUE( installed.definition().editable );
    EXPECT_FALSE( installed.definition().readOnlyReasons.isEmpty() );

    RimWorkflow duplicate;
    duplicate.setUnsavedDefinition( installed.definition() );
    EXPECT_TRUE( duplicate.isEditable() );
    EXPECT_TRUE( duplicate.definition().readOnlyReasons.isEmpty() );

    // Unsupported structure (e.g. nested workflows) keeps a duplicate read-only
    auto nested                  = loadDataDefinition();
    nested.nodes.front().extra   = QJsonObject{ { "workflow", "other" } };
    const QStringList structural = RimWorkflowDefinitionTools::structuralReadOnlyReasons( nested );
    ASSERT_EQ( 1, structural.size() );
    EXPECT_TRUE( structural.front().contains( "workflow" ) );

    RimWorkflow nestedWorkflow;
    nestedWorkflow.setUnsavedDefinition( nested );
    EXPECT_FALSE( nestedWorkflow.isEditable() );
    EXPECT_EQ( structural, nestedWorkflow.definition().readOnlyReasons );
}

//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowValidationTools, issuesFromHelperResult )
{
    const QStringList nodes{ "load_model", "load_model_2", "import" };

    const QJsonObject describeError{ { "message", "Missing config" },
                                     { "task", "load_model" },
                                     { "issues", QJsonArray{ QJsonObject{ { "field", "path" }, { "code", "missing" } } } } };
    auto              result =
        RimWorkflowValidationTools::issuesFromHelperResult( QJsonObject{ { "status", "ok" }, { "describe_error", describeError } }, nodes );
    EXPECT_FALSE( result.describeSucceeded );
    ASSERT_EQ( 1u, result.issues.size() );
    EXPECT_EQ( "load_model", result.issues[0].task );
    EXPECT_EQ( "path", result.issues[0].field );
    EXPECT_EQ( RimWorkflowIssue::Severity::Error, result.issues[0].severity );

    // The task is found from a quoted name in the message, preferring the longest match
    result =
        RimWorkflowValidationTools::issuesFromHelperResult( QJsonObject{ { "status", "invalid" },
                                                                         { "error",
                                                                           QJsonObject{ { "message", "Task 'load_model_2' has a bad input" } } } },
                                                            nodes );
    ASSERT_EQ( 1u, result.issues.size() );
    EXPECT_EQ( "load_model_2", result.issues[0].task );

    // Unknown tasks go to the workflow
    result = RimWorkflowValidationTools::issuesFromHelperResult( QJsonObject{ { "status", "invalid" },
                                                                              { "error",
                                                                                QJsonObject{ { "message", "Broken" }, { "task", "other" } } } },
                                                                 nodes );
    ASSERT_EQ( 1u, result.issues.size() );
    EXPECT_TRUE( result.issues[0].task.isEmpty() );

    // Missing config values are warnings
    const QJsonObject describe{
        { "tasks", QJsonArray{ QJsonObject{ { "name", "import" }, { "missing_config_fields", QJsonArray{ "paths" } } } } } };
    result = RimWorkflowValidationTools::issuesFromHelperResult( QJsonObject{ { "status", "ok" }, { "describe", describe } }, nodes );
    EXPECT_TRUE( result.describeSucceeded );
    ASSERT_EQ( 1u, result.issues.size() );
    EXPECT_EQ( RimWorkflowIssue::Severity::Warning, result.issues[0].severity );
    EXPECT_EQ( "paths", result.issues[0].field );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowHelperProcess, invalidResultKeepsTaskAndField )
{
    const QByteArray invalid = R"({"status": "invalid", "error": {"message": "Bad value", "task": "load_model", "field": "path"}})";

    const auto result = RimWorkflowHelperProcess::invalidResult( invalid + "\n" );
    ASSERT_TRUE( result.has_value() );
    const auto validation = RimWorkflowValidationTools::issuesFromHelperResult( *result, { "load_model" } );
    EXPECT_FALSE( validation.describeSucceeded );
    ASSERT_EQ( 1u, validation.issues.size() );
    EXPECT_EQ( "load_model", validation.issues[0].task );
    EXPECT_EQ( "path", validation.issues[0].field );

    // parseOutput() reduces the same output to a message
    const auto parsed = RimWorkflowHelperProcess::parseOutput( 2, invalid, {} );
    ASSERT_FALSE( parsed.has_value() );
    EXPECT_TRUE( parsed.error().startsWith( "Bad value" ) );

    EXPECT_FALSE( RimWorkflowHelperProcess::invalidResult( R"({"status": "ok"})" ).has_value() );
    EXPECT_FALSE( RimWorkflowHelperProcess::invalidResult( "Traceback ..." ).has_value() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowHelperProcess, runEnvironmentIdentifiesResInsightInstance )
{
    const QString moduleDirectory = QDir::toNativeSeparators( "/tmp/workflow_folder" );

    const QProcessEnvironment env = RimWorkflowHelperProcess::runEnvironment( "/tmp/workflow_folder", 50123 );
    EXPECT_EQ( "50123", env.value( "RESINSIGHT_GRPC_PORT" ) );
    EXPECT_EQ( QCoreApplication::applicationFilePath(), env.value( "RESINSIGHT_EXECUTABLE" ) );
    EXPECT_TRUE( env.value( "PYTHONPATH" ).startsWith( moduleDirectory ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimWorkflowValidationTools, issuesWithJobValues )
{
    const QJsonObject missingCase{ { "task", "select" },
                                   { "field", "case" },
                                   { "severity", "warning" },
                                   { "message", RimWorkflowValidationTools::missingValueMessage( "case" ) } };
    const QJsonObject otherIssue{ { "task", "select" }, { "field", "" }, { "severity", "error" }, { "message", "Broken" } };

    // A value in the job removes the stale warning from describe
    QJsonArray issues = RimWorkflowValidationTools::issuesWithJobValues( "select", { missingCase, otherIssue }, { { "case", true } } );
    ASSERT_EQ( 1, issues.size() );
    EXPECT_EQ( "Broken", issues[0].toObject().value( "message" ).toString() );

    // A missing value in the job gives one warning, even if describe also reported it
    issues = RimWorkflowValidationTools::issuesWithJobValues( "select", { missingCase }, { { "case", false } } );
    ASSERT_EQ( 1, issues.size() );
    EXPECT_EQ( "case", issues[0].toObject().value( "field" ).toString() );
    EXPECT_EQ( "warning", issues[0].toObject().value( "severity" ).toString() );

    // Fields the job does not bind keep the warnings from describe
    issues = RimWorkflowValidationTools::issuesWithJobValues( "select", { missingCase }, {} );
    EXPECT_EQ( 1, issues.size() );
}
