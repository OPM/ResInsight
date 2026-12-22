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

#include "RimWorkflowDefinition.h"

#include <QDateTime>

#include <expected>
#include <map>

namespace RimWorkflowFiles
{
enum class SaveMode
{
    Save,
    Backup,
    WorkflowOnly
};

std::expected<RimWorkflowDefinition, QString> load( const QString& directory );
// Nested workflow paths in the definition are relative to nestedBaseDirectory, and are rebased to
// the folder the YAML is written to. Python modules are imported from sourceDirectory.
std::expected<QJsonObject, QString> save( const QString&    directory,
                                          SaveMode          mode,
                                          const QByteArray& definition,
                                          const QString&    sourceDirectory,
                                          const QString&    nestedBaseDirectory );
QString                             canonicalDirectory( const QString& directory );
QStringList                         saveArguments( const QString& directory, SaveMode mode, const QString& nestedBaseDirectory );
std::expected<void, QString>        copyPythonModules( const QString& sourceDirectory, const QString& targetDirectory );
QDateTime                           modificationTime( const QString& directory );
QStringList                         saveWarnings( const QString& directory, const QDateTime& loaded );

using YamlSnapshot = std::map<QString, std::optional<QByteArray>>;
YamlSnapshot readYaml( const QString& directory );
void         restoreYaml( const QString& directory, const YamlSnapshot& files );
} // namespace RimWorkflowFiles
