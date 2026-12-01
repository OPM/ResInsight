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

#include "RimBatchQueueLocal.h"

#include "RiaLogging.h"

#include "ProcessControl/RimProcess.h"
#include "ProcessControl/RimProcessList.h"
#include "ProcessControl/RimProcessQueuedRunner.h"
#include "RimLocalProcessMonitor.h"

#include <QMutexLocker>

CAF_PDM_SOURCE_INIT( RimBatchQueueLocal, "BatchQueueLocal" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimBatchQueueLocal::RimBatchQueueLocal()
    : RimBatchQueue( RiaDefines::BatchSchedulerType::LOCAL_COMPUTER )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimBatchQueueLocal::~RimBatchQueueLocal()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::queueCommands( std::shared_ptr<RimProcessList> procList, int )
{
    if ( procList == nullptr ) return;
    if ( m_batchCallback == nullptr )
    {
        RiaLogging::error( "Batch callback is missing!" );
        return;
    }

    createProcesses( procList );

    // TODO - launch one process at the time, wait for it to complete before launching next one

    for ( auto& proc : m_processes )
    {
        RimProcessQueuedRunner::queueProcess( proc.get() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::stopProcess()
{
    for ( auto& proc : m_processes )
    {
        RimProcessQueuedRunner::stopProcess( proc->ID() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimBatchQueueLocal::launchScriptDirective() const
{
    return "";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::createProcesses( std::shared_ptr<RimProcessList> procList )
{
    m_processes.clear();

    auto monitor = std::make_shared<RimLocalProcessMonitor>( this );

    for ( auto cmdline : procList->commands() )
    {
        auto proc = std::make_shared<RimProcess>( true /*log output*/, monitor );
        auto cmd  = cmdline.takeFirst();
        proc->setCommand( cmd );
        proc->addParameters( cmdline );
        proc->setWslOptions( procList->wslOptions() );
        for ( auto& [var, val] : procList->environment() )
        {
            proc->addEnvironmentVariable( var, val );
        }
        proc->setWorkingDirectory( procList->workingDirectory() );
        proc->setDescription( procList->name() );

        m_processes.push_back( proc );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::onBatchJobStart( int stage, int totalStages )
{
    if ( m_batchCallback ) m_batchCallback->onBatchJobStart( stage, totalStages );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::onFinished( bool runOk )
{
    if ( m_batchCallback ) m_batchCallback->onFinished( runOk );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::onStdOut( const QString& logLine )
{
    // just pass on to job
    if ( m_batchCallback ) m_batchCallback->onStdOut( logLine );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::onStdErr( const QString& logLine )
{
    // just pass on to job
    if ( m_batchCallback ) m_batchCallback->onStdErr( logLine );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::clearStdOutErr()
{
    // just pass on to job
    if ( m_batchCallback ) m_batchCallback->clearStdOutErr();
}
