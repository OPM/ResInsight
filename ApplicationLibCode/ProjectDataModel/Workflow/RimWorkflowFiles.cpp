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

#include "RimWorkflowFiles.h"

#include "RimWorkflowDefinitionTools.h"
#include "RimWorkflowHelperProcess.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

std::expected<RimWorkflowDefinition, QString> RimWorkflowFiles::load( const QString& directory )
{
    const QDir folder( directory );
    if ( !folder.exists( "workflow.yaml" ) ) return std::unexpected( "Missing workflow.yaml" );
    const auto output = RimWorkflowHelperProcess::runSync( { "load", folder.absolutePath(), "--describe" } );
    if ( !output ) return std::unexpected( output.error() );
    return RimWorkflowDefinitionTools::fromJson( *output );
}

std::expected<QJsonObject, QString> RimWorkflowFiles::save( const QString&    directory,
                                                            SaveMode          mode,
                                                            const QByteArray& definition,
                                                            const QString&    sourceDirectory,
                                                            const QString&    nestedBaseDirectory )
{
    return RimWorkflowHelperProcess::runSync( saveArguments( directory, mode, nestedBaseDirectory ),
                                              definition,
                                              RimWorkflowHelperProcess::defaultTimeoutMs,
                                              sourceDirectory );
}

//--------------------------------------------------------------------------------------------------
/// The folder with symlinks resolved, also when the last folders of the path do not exist yet
//--------------------------------------------------------------------------------------------------
QString RimWorkflowFiles::canonicalDirectory( const QString& directory )
{
    if ( directory.isEmpty() ) return {};

    const QString absolute = QDir::cleanPath( QDir( directory ).absolutePath() );
    QString       existing = absolute;
    while ( !QFileInfo::exists( existing ) )
    {
        const QString parent = QFileInfo( existing ).absolutePath();
        if ( parent == existing ) return absolute;
        existing = parent;
    }
    return QDir::cleanPath( QFileInfo( existing ).canonicalFilePath() + "/" + absolute.mid( existing.size() ) );
}

//--------------------------------------------------------------------------------------------------
/// The arguments of `taskmaestro_helper save`
//--------------------------------------------------------------------------------------------------
QStringList RimWorkflowFiles::saveArguments( const QString& directory, SaveMode mode, const QString& nestedBaseDirectory )
{
    QStringList args{ "save", "--out-dir", directory, mode == SaveMode::WorkflowOnly ? "--workflow-only" : "--describe" };
    if ( mode == SaveMode::Backup ) args << "--backup";
    if ( !nestedBaseDirectory.isEmpty() ) args << "--source-dir" << nestedBaseDirectory;
    return args;
}

QDateTime RimWorkflowFiles::modificationTime( const QString& directory )
{
    return QFileInfo( QDir( directory ).absoluteFilePath( "workflow.yaml" ) ).lastModified();
}

RimWorkflowFiles::YamlSnapshot RimWorkflowFiles::readYaml( const QString& directory )
{
    YamlSnapshot files;
    for ( const QString& name : QStringList{ "workflow.yaml", "input.yaml" } )
    {
        QFile file( QDir( directory ).absoluteFilePath( name ) );
        if ( file.open( QIODevice::ReadOnly ) )
            files[name] = file.readAll();
        else
            files[name] = std::nullopt;
    }
    return files;
}

void RimWorkflowFiles::restoreYaml( const QString& directory, const YamlSnapshot& files )
{
    for ( const auto& [name, content] : files )
    {
        const QString path = QDir( directory ).absoluteFilePath( name );
        if ( !content )
        {
            QFile::remove( path );
            continue;
        }
        QFile file( path );
        if ( file.open( QIODevice::WriteOnly | QIODevice::Truncate ) ) file.write( *content );
    }
}

QStringList RimWorkflowFiles::saveWarnings( const QString& directory, const QDateTime& loaded )
{
    QStringList     warnings;
    const QFileInfo yamlFile( QDir( directory ).absoluteFilePath( "workflow.yaml" ) );
    if ( loaded.isValid() && yamlFile.exists() && yamlFile.lastModified() != loaded )
    {
        warnings << "workflow.yaml has been changed on disk since it was loaded. Saving overwrites those changes.";
    }

    const QFileInfo directoryInfo( directory );
    if ( directoryInfo.isSymLink() || yamlFile.isSymLink() )
    {
        QDir dir( yamlFile.canonicalPath() );
        do
        {
            if ( dir.exists( ".git" ) )
            {
                warnings << QString( "The workflow folder is a link to the folder '%1', which is shared with other files. Saving changes "
                                     "files there." )
                                .arg( dir.absolutePath() );
                break;
            }
        } while ( dir.cdUp() );
    }
    return warnings;
}

std::expected<void, QString> RimWorkflowFiles::copyPythonModules( const QString& sourceDirectory, const QString& targetDirectory )
{
    const QDir source( sourceDirectory );
    QDir       target( targetDirectory );
    if ( !target.exists() && !QDir().mkpath( targetDirectory ) )
        return std::unexpected( QString( "Could not create the folder '%1'" ).arg( targetDirectory ) );

    for ( const QString& fileName : source.entryList( { "*.py" }, QDir::Files ) )
    {
        if ( target.exists( fileName ) ) continue;
        if ( !QFile::copy( source.absoluteFilePath( fileName ), target.absoluteFilePath( fileName ) ) )
            return std::unexpected( QString( "Could not copy '%1' to '%2'" ).arg( source.absoluteFilePath( fileName ), targetDirectory ) );
    }

    for ( const QString& folderName : source.entryList( QDir::Dirs | QDir::NoDotAndDotDot ) )
    {
        if ( folderName == "__pycache__" || !QFileInfo::exists( source.absoluteFilePath( folderName + "/__init__.py" ) ) ) continue;
        if ( auto copied = copyPythonModules( source.absoluteFilePath( folderName ), target.absoluteFilePath( folderName ) ); !copied )
            return copied;
    }
    return {};
}
