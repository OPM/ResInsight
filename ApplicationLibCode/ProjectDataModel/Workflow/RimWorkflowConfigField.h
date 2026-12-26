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

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include <optional>
#include <vector>

struct RimWorkflowConfigField
{
    QString name;
    QString type = "string";
    QString format;
    QString resinsightType;
    QString description;
    QString error;
    bool    required = false;
    bool    nullable = false;

    // Undefined means absent; null is a model default unless explicitly entered.
    QJsonValue defaultValue = QJsonValue::Undefined;
    bool       explicitNull = false;

    // The value set in a nested workflow. It is not a value of the outer workflow.
    QJsonValue inheritedDefault = QJsonValue::Undefined;

    QString                   itemType;
    std::optional<QJsonArray> choices;
    std::optional<QJsonArray> itemChoices;
    std::optional<QString>    dictValueType;
    bool                      dictDefaultHasEntries = false;

    bool    mapOver = false;
    QString valueType;
    QString valueResinsightType;
    QString valueFormat;
    QString typeName;
    QString icon;

    static RimWorkflowConfigField              fromJson( const QJsonObject& json );
    static std::vector<RimWorkflowConfigField> fromJsonArray( const QJsonArray& fields );
    QJsonObject                                toJson() const;
};

struct RimWorkflowTaskConfig
{
    QString                             name;
    QString                             taskId;
    QString                             description;
    std::vector<RimWorkflowConfigField> fields;
};
