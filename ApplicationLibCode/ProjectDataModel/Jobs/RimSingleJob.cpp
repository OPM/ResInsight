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

#include "RimSingleJob.h"

#include "RiaColorTools.h"
#include "RiaGuiApplication.h"
#include "RiaLogging.h"
#include "RiaPreferencesOpm.h"
#include "RiaQStringFormatter.h"

#include "Batch/RimBatchCallbackInterface.h"
#include "Batch/RimBatchQueue.h"
#include "RimProcessList.h"

#include "RiuGuiTheme.h"

#include "cafPdmUiTreeAttributes.h"
#include "cafProgressInfo.h"

#include <QMessageBox>

CAF_PDM_XML_ABSTRACT_SOURCE_INIT( RimSingleJob, "SingleJob" ); // Do not use. Abstract class

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSingleJob::RimSingleJob()
    : m_percentageDone( 0.0 )
    , m_errorsDetected( 0 )
    , m_warningsDetected( 0 )
    , m_processList( nullptr )
    , m_queue( nullptr )
{
    CAF_PDM_InitObject( "Generic Single Job" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimSingleJob::~RimSingleJob()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RimSingleJob::percentageDone() const
{
    return m_percentageDone;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSingleJob::stop()
{
    if ( isRunning() && m_queue != nullptr )
    {
        m_queue->stopProcess();
        RiaLogging::info( std::format( "Stop job \"{}\" requested by user.", name() ) );
    }
    return;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimSingleJob::execute()
{
    if ( isRunning() ) return false;

    m_percentageDone = 0.0;
    m_processList    = nullptr;
    clearStdOutErr();

    setState( JobState::Idle );

    onProgress( m_percentageDone );

    // job preparations
    {
        caf::ProgressInfo prepProgress( 1, name(), false );

        auto prepRun = prepProgress.task( "Preparing for run, please wait..." );

        if ( !onPrepare() )
        {
            setFinished( false );
            return false;
        }
    }

    // check if we should run
    if ( !onRun() ) return false;

    auto cmdLines = commands();
    if ( cmdLines.size() == 0 )
    {
        setFinished( false );
        return false;
    }

    // cannot delete job while running
    setDeletable( false );
    setState( JobState::Queued );

    m_processList = std::make_shared<RimProcessList>();
    m_processList->setWslOptions( RiaPreferencesOpm::current()->wslOptions() );
    m_processList->setName( name() );
    m_processList->setWorkingDirectory( workingDirectory() );
    for ( auto& cmdline : cmdLines )
    {
        m_processList->addProcessCommand( cmdline );
    }

    m_queue.reset( RimBatchQueue::createBatchQueue( this ) );
    if ( !m_queue->queueCommands( m_processList, numberOfProcesses() ) )
    {
        setFinished( false );
        return false;
    }
    onProgress( m_percentageDone );

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSingleJob::setFinished( bool runOk )
{
    if ( !m_stdErr.isEmpty() )
    {
        for ( auto& line : m_stdErr )
        {
            RiaLogging::error( line.toStdString() );
        }
        runOk = false;
    }

    RimGenericJob::setFinished( runOk );

    m_percentageDone = 100.0;
    onProgress( m_percentageDone );
    setDeletable( !isChildJob() );

    onCompleted( runOk );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSingleJob::setStarted()
{
    setState( RimSingleJob::JobState::Running );
    onProgress( m_percentageDone );
    RimGenericJob::setStarted();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSingleJob::clearStdOutErr()
{
    RimGenericJob::clearStdOutErr();
    resetErrors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimSingleJob::resetErrors()
{
    m_errorsDetected   = 0;
    m_warningsDetected = 0;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<caf::PdmUiTreeViewItemTag> RimSingleJob::treeItemTags()
{
    std::vector<caf::PdmUiTreeViewItemTag> tagsToReturn;

    static auto warnColor = QColor( RiaColorTools::toQColor( cvf::Color3f( cvf::Color3f::DARK_YELLOW ) ) );
    static auto contrastWarnColor =
        QColor( RiaColorTools::toQColor( RiaColorTools::contrastColor( cvf::Color3f( cvf::Color3f::DARK_YELLOW ) ) ) );

    static auto waitColor = QColor( RiaColorTools::toQColor( cvf::Color3f( cvf::Color3f::LIGHT_GRAY ) ) );
    static auto contrastWaitColor =
        QColor( RiaColorTools::toQColor( RiaColorTools::contrastColor( cvf::Color3f( cvf::Color3f::LIGHT_GRAY ) ) ) );

    if ( state() == JobState::Failed )
    {
        auto txt = m_errorsDetected > 0 ? QString( "[%1]" ).arg( m_errorsDetected ) : "!!!";
        auto tag = caf::PdmUiTreeViewItemTag::create( QColor( Qt::red ), RiuGuiTheme::getColorByVariableName( "backgroundColor1" ), txt );
        tagsToReturn.push_back( std::move( tag ) );
    }
    else if ( state() == JobState::Queued )
    {
        auto tag    = caf::PdmUiTreeViewItemTag::create();
        tag.text    = "Waiting...";
        tag.bgColor = waitColor;
        tag.fgColor = contrastWaitColor;
        tagsToReturn.push_back( std::move( tag ) );
    }
    else if ( ( state() == JobState::Running ) || ( state() == JobState::Completed ) )
    {
        auto tag = caf::PdmUiTreeViewItemTag::create();

        if ( state() == JobState::Running )
        {
            if ( m_percentageDone == 0.0 )
            {
                tag.text = "Submitted";
            }
            else
            {
                tag.text = QString( "%1 %" ).arg( m_percentageDone, 0, 'f', 1 );
            }
        }
        else
        {
            tag.text = "Done";
        }

        double factor = m_percentageDone / 100.0;

        cvf::Color3f viewColor = cvf::Color3f( cvf::Color3f::GREEN );
        viewColor.set( viewColor.r() * factor, viewColor.g() * factor, viewColor.b() * factor );
        cvf::Color3f viewTextColor = RiaColorTools::contrastColor( viewColor );
        tag.bgColor                = QColor( RiaColorTools::toQColor( viewColor ) );
        tag.fgColor                = QColor( RiaColorTools::toQColor( viewTextColor ) );
        tagsToReturn.push_back( std::move( tag ) );

        if ( ( state() == JobState::Running ) && !isChildJob() )
        {
            auto timeTag = caf::PdmUiTreeViewItemTag::create( QColor( Qt::black ), QColor( Qt::white ), runTimeString() );
            tagsToReturn.push_back( std::move( timeTag ) );
        }
    }
    if ( m_warningsDetected > 0 )
    {
        auto warnTxt = QString( "[%1]" ).arg( m_warningsDetected );

        auto warnTag = caf::PdmUiTreeViewItemTag::create( warnColor, contrastWarnColor, warnTxt );
        tagsToReturn.push_back( std::move( warnTag ) );
        auto iconTag = caf::PdmUiTreeViewItemTag::create();
        iconTag.icon = caf::IconProvider( ":/warning.png" );
        tagsToReturn.push_back( std::move( iconTag ) );
    }

    return tagsToReturn;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const QStringList RimSingleJob::jobLog() const
{
    return m_stdOut;
}
