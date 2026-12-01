/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026    Equinor ASA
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

#include "RiaWslTools.h"

#include <QString>
#include <QStringList>

#include <memory>
#include <utility>
#include <vector>

class RimProcess;

class RimProcessList
{
public:
    RimProcessList();
    ~RimProcessList();

    void addProcessCommand( QString command, QStringList arguments );
    void addProcessCommand( QStringList arguments );
    void addEnvironmentVariable( QString name, QString value );
    void setWorkingDirectory( QString filePath );
    void setName( QString name );

    QString                           name() const;
    QString                           workingDirectory() const;
    const std::map<QString, QString>& environment() const;

    const std::vector<QStringList>& commands() const;

    void                           setWslOptions( const RiaWslTools::WslOptions& wslOpt );
    const RiaWslTools::WslOptions& wslOptions() const;

private:
    std::vector<QStringList>   m_commandList;
    std::map<QString, QString> m_environment;
    QString                    m_workingDirectory;
    QString                    m_name;

    RiaWslTools::WslOptions m_wslOptions;
};
