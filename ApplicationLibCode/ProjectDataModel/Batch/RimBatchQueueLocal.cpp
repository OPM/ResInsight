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

CAF_PDM_SOURCE_INIT( RimBatchQueueLocal, "BatchQueueLocal" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimBatchQueueLocal::RimBatchQueueLocal()
    : RimBatchQueue( RiaDefines::BatchSchedulerType::LOCAL_COMPUTER )
    , m_currentProcessIdx( 0 )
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
bool RimBatchQueueLocal::queueCommands( std::shared_ptr<RimProcessList> procList, int )
{
    if ( procList == nullptr ) return false;
    if ( m_batchCallback == nullptr )
    {
        RiaLogging::error( "Batch callback is missing!" );
        return false;
    }

    m_currentProcessIdx = 0;

    createProcesses( procList );
    if ( m_processes.empty() )
    {
        RiaLogging::error( "No processes to queue!" );
        m_batchCallback->onFinished( false );
        return false;
    }

    if ( m_currentProcessIdx < m_processes.size() )
    {
        auto& proc = m_processes[m_currentProcessIdx];
        RimProcessQueuedRunner::queueProcess( proc.get() );
    }

    return true;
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

    for ( auto cmdline : procList->commands() )
    {
        if ( cmdline.empty() ) continue;

        auto monitor = std::make_shared<RimLocalProcessMonitor>( this );
        auto proc    = std::make_shared<RimProcess>( true /*log output*/, monitor );
        auto cmd     = cmdline.takeFirst();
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
void RimBatchQueueLocal::onBatchJobStart()
{
    if ( m_batchCallback && m_currentProcessIdx == 0 ) m_batchCallback->onBatchJobStart();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimBatchQueueLocal::onFinished( bool runOk )
{
    if ( runOk && ( m_processes.size() > 0 ) && ( m_currentProcessIdx < m_processes.size() - 1 ) )
    {
        m_currentProcessIdx++;
        auto& proc = m_processes[m_currentProcessIdx];
        RimProcessQueuedRunner::queueProcess( proc.get() );
    }
    else
    {
        if ( m_batchCallback ) m_batchCallback->onFinished( runOk );
    }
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
    // only clear for first process
    if ( ( m_currentProcessIdx == 0 ) && m_batchCallback ) m_batchCallback->clearStdOutErr();
}
