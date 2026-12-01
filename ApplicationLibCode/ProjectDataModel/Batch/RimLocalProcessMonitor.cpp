/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025    Equinor ASA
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

#include "RimLocalProcessMonitor.h"

#include "RimBatchCallbackInterface.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimLocalProcessMonitor::RimLocalProcessMonitor( RimBatchCallbackInterface* callback )
    : RimProcessMonitor( 0, true )
    , m_batchCallback( callback )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimLocalProcessMonitor::~RimLocalProcessMonitor()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimLocalProcessMonitor::finished( int exitCode, QProcess::ExitStatus exitStatus )
{
    RimProcessMonitor::finished( exitCode, exitStatus );
    if ( m_batchCallback != nullptr )
    {
        m_batchCallback->onFinished( ( exitStatus == QProcess::NormalExit ) && ( exitCode == 0 ) );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimLocalProcessMonitor::started()
{
    if ( m_batchCallback != nullptr )
    {
        m_batchCallback->onBatchJobStart();
    }

    RimProcessMonitor::started();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimLocalProcessMonitor::appendStdOut( QString line )
{
    if ( m_batchCallback != nullptr )
    {
        m_batchCallback->onStdOut( line );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimLocalProcessMonitor::appendStdErr( QString line )
{
    if ( m_batchCallback != nullptr )
    {
        m_batchCallback->onStdErr( line );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimLocalProcessMonitor::clearStdOutErr()
{
    if ( m_batchCallback != nullptr )
    {
        m_batchCallback->clearStdOutErr();
    }
    RimProcessMonitor::clearStdOutErr();
}
