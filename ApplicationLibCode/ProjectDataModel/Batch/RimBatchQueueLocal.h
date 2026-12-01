/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026 Equinor ASA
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

#include "RimBatchQueue.h"

#include <QMutex>

#include <list>
#include <vector>

//==================================================================================================
///
///
//==================================================================================================
class RimBatchQueueLocal : public RimBatchQueue, public RimBatchCallbackInterface
{
    CAF_PDM_HEADER_INIT;

public:
    RimBatchQueueLocal();
    ~RimBatchQueueLocal() override;

    void queueCommands( std::shared_ptr<RimProcessList> procList, int nProcessesPerTask ) override;
    void stopProcess() override;

protected:
    QString launchScriptDirective() const override;

    // batch callback interface
    void onBatchJobStart( int stage, int totalStages ) override;
    void onFinished( bool runOk ) override;
    void onStdOut( const QString& logLine ) override;
    void onStdErr( const QString& logLine ) override;
    void clearStdOutErr() override;

private:
    void createProcesses( std::shared_ptr<RimProcessList> procList );

    std::vector<std::shared_ptr<RimProcess>> m_processes;
    size_t                                   m_currentProcessIdx;
};
