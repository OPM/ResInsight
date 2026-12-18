/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RimWorkflowJob.h"

#include "RimWorkflow.h"
#include "RimWorkflowDictBinding.h"
#include "RimWorkflowHelperProcess.h"

#include "RiaApplication.h"
#include "RiaLogging.h"

#include "RiuMainWindow.h"
#include "RiuWorkflowJobRunner.h"

#include "cafCmdFeatureMenuBuilder.h"
#include "cafPdmPointer.h"
#include "cafPdmUiGroup.h"
#include "cafPdmUiOrdering.h"
#include "cafPdmUiTreeOrdering.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QProcessEnvironment>
#include <QUuid>

CAF_PDM_SOURCE_INIT( RimWorkflowJob, "WorkflowJob" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowJob::RimWorkflowJob()
{
    CAF_PDM_InitObject( "Job", ":/codicons/settings.svg" );

    CAF_PDM_InitFieldNoDefault( &m_name, "Name", "Name" );

    CAF_PDM_InitFieldNoDefault( &m_taskInputs, "TaskInputs", "" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowJob::~RimWorkflowJob()
{
    cancelJob();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::setJobName( const QString& name )
{
    m_name = name;
    setUiName( name );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::initAfterRead()
{
    setUiName( m_name() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    uiOrdering.add( &m_name );

    for ( RimWorkflowTaskInput* task : m_taskInputs.childrenByType() )
    {
        if ( !task || task->count() == 0 ) continue;
        caf::PdmUiGroup* group = uiOrdering.addNewGroup( task->taskName() );
        for ( RimWorkflowFieldBinding* b : task->items() )
        {
            if ( b ) b->appendUiItems( *group );
        }
    }
    uiOrdering.skipRemainingFields( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName )
{
    uiTreeOrdering.skipRemainingChildren( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflowTaskInput*> RimWorkflowJob::taskInputs() const
{
    std::vector<RimWorkflowTaskInput*> result;
    result.reserve( m_taskInputs.size() );
    for ( RimWorkflowTaskInput* t : m_taskInputs.childrenByType() )
    {
        if ( t ) result.push_back( t );
    }
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::setTaskInputs( std::vector<RimWorkflowTaskInput*> inputs )
{
    m_taskInputs.deleteChildren();
    for ( RimWorkflowTaskInput* t : inputs )
    {
        if ( t ) m_taskInputs.push_back( t );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == &m_name )
    {
        setUiName( m_name() );
        uiCapability()->updateConnectedEditors();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const
{
    menuBuilder << "RicRunWorkflowJobFeature";
    menuBuilder << "RicCancelWorkflowJobFeature";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWorkflowJob::isRunning() const
{
    return m_runner && m_runner->isRunning();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QMap<QString, QString> RimWorkflowJob::taskStates() const
{
    return m_taskStates;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QMap<QString, QString> RimWorkflowJob::taskErrors() const
{
    return m_taskErrors;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowJob::runStatus() const
{
    return m_runStatus;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::updateTaskState( const QString& runId, const QString& taskName, const QString& state, const QString& error )
{
    static const QStringList knownStates{ "running", "completed", "failed", "skipped" };
    if ( runId != m_runId || !knownStates.contains( state ) ) return;
    auto* workflow = firstAncestorOrThisOfType<RimWorkflow>();
    if ( !workflow ) return;
    bool knownTask = false;
    for ( const auto& task : workflow->editorGraph().tasks )
    {
        if ( task.config.name == taskName ) knownTask = true;
    }
    if ( !knownTask ) return;

    m_taskStates[taskName] = state;
    if ( state == "running" ) m_activeTask = taskName;
    if ( state == "failed" )
    {
        m_taskErrors[taskName] = error;
        m_runStatus            = "Failed: " + error;
    }

    // A task whose run condition did not hold, or whose alternatives (first of) were all skipped
    if ( state == "skipped" && !error.isEmpty() ) m_taskErrors[taskName] = "Skipped: " + error;
    if ( auto* window = RiuMainWindow::instance() ) window->workflowJobStateChanged( this );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QMap<QString, QMap<QString, QString>> RimWorkflowJob::itemStates() const
{
    return m_itemStates;
}

QMap<QString, QMap<QString, QString>> RimWorkflowJob::itemErrors() const
{
    return m_itemErrors;
}

void RimWorkflowJob::updateItemState( const QString& runId, const QString& taskName, const QString& item, const QString& state, const QString& error )
{
    if ( runId != m_runId || !m_taskStates.contains( taskName ) ) return;
    if ( state != "running" && state != "completed" && state != "failed" ) return;

    m_itemStates[taskName][item] = state;
    if ( state == "failed" )
        m_itemErrors[taskName][item] = error;
    else if ( m_itemErrors.contains( taskName ) )
        m_itemErrors[taskName].remove( item );
    if ( auto* window = RiuMainWindow::instance() ) window->workflowJobStateChanged( this );
}

void RimWorkflowJob::finishRun( const QString& runId, bool succeeded, bool cancelled )
{
    if ( runId != m_runId ) return;
    if ( !succeeded )
    {
        if ( m_taskStates.value( m_activeTask ) == "running" ) m_taskStates[m_activeTask] = "interrupted";
        for ( auto it = m_taskStates.begin(); it != m_taskStates.end(); ++it )
        {
            if ( it.value() == "pending" ) it.value() = "skipped";
        }
    }
    if ( cancelled )
        m_runStatus = "Cancelled";
    else if ( succeeded )
        m_runStatus.clear();
    else if ( !m_runStatus.startsWith( "Failed:" ) )
        m_runStatus = "Failed (see workflow log)";
    m_activeTask.clear();
    if ( auto* window = RiuMainWindow::instance() ) window->workflowJobStateChanged( this );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::cancelJob()
{
    if ( m_runner ) m_runner->cancel();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowTaskInput* RimWorkflowJob::taskInput( const QString& taskName ) const
{
    for ( RimWorkflowTaskInput* input : taskInputs() )
    {
        if ( input->taskName() == taskName ) return input;
    }
    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::copyTaskInputValues( const QString& fromTask, const QString& toTask )
{
    const RimWorkflowTaskInput* source = taskInput( fromTask );
    RimWorkflowTaskInput*       target = taskInput( toTask );
    if ( !source || !target || source == target ) return;
    target->copyValuesFrom( *source );
    target->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
/// Make the task inputs follow the tasks of the workflow graph. Inputs of renamed tasks
/// (`renames` maps old to new names) keep their values; values of removed fields are kept aside
/// and restored if the field comes back.
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::syncTaskInputs( const QJsonArray& graphTasks, const QMap<QString, QString>& renames )
{
    std::vector<RimWorkflowTaskConfig> tasks;
    tasks.reserve( graphTasks.size() );
    for ( const QJsonValue& value : graphTasks )
    {
        const QJsonObject task = value.toObject();
        tasks.push_back( { task.value( "name" ).toString(),
                           task.value( "task_id" ).toString(),
                           task.value( "description" ).toString(),
                           RimWorkflowConfigField::fromJsonArray( task.value( "config_fields" ).toArray() ) } );
    }
    syncTaskConfigs( tasks, renames );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::syncTaskConfigs( const std::vector<RimWorkflowTaskConfig>& tasks, const QMap<QString, QString>& renames )
{
    // Detached values are stored as "task/field/binding"
    QMap<QString, QJsonValue> detached;
    for ( auto it = m_detachedValues.begin(); it != m_detachedValues.end(); ++it )
    {
        const QString task = it.key().section( '/', 0, 0 );
        const QString rest = it.key().section( '/', 1 );
        detached.insert( renames.value( task, task ) + "/" + rest, it.value() );
    }

    std::vector<RimWorkflowTaskInput*> existing = taskInputs();
    m_taskInputs.clearWithoutDelete();

    auto takeExisting = [&existing, &renames]( const QString& name ) -> RimWorkflowTaskInput*
    {
        for ( auto it = existing.begin(); it != existing.end(); ++it )
        {
            const QString currentName = renames.value( ( *it )->taskName(), ( *it )->taskName() );
            if ( currentName == name )
            {
                RimWorkflowTaskInput* input = *it;
                existing.erase( it );
                return input;
            }
        }
        return nullptr;
    };

    for ( const auto& task : tasks )
    {
        RimWorkflowTaskInput* input = takeExisting( task.name );
        if ( !input ) input = new RimWorkflowTaskInput;
        input->setTaskName( task.name );
        input->setTaskInfo( task.taskId, task.description );

        QMap<QString, QJsonValue> taskDetached;
        const QString             prefix = task.name + "/";
        for ( auto it = detached.begin(); it != detached.end(); )
        {
            if ( it.key().startsWith( prefix ) )
            {
                taskDetached.insert( it.key().mid( prefix.size() ), it.value() );
                it = detached.erase( it );
            }
            else
            {
                ++it;
            }
        }

        input->syncFromFields( task.fields, taskDetached );
        for ( auto it = taskDetached.begin(); it != taskDetached.end(); ++it )
            detached.insert( prefix + it.key(), it.value() );

        m_taskInputs.push_back( input );
    }

    // Inputs of removed tasks are kept aside, in case the removal is undone
    for ( RimWorkflowTaskInput* removed : existing )
    {
        const QString name = renames.value( removed->taskName(), removed->taskName() );
        for ( RimWorkflowFieldBinding* binding : removed->items() )
        {
            const QJsonValue value = binding->toJsonValue();
            if ( !value.isNull() || binding->isExplicitNull() )
                detached.insert( name + "/" + RimWorkflowTaskInput::detachedKey( binding->fieldName(), binding->classKeyword() ), value );
        }
        delete removed;
    }

    m_detachedValues = detached;
    uiCapability()->updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
/// The values used to run the job, including references to ResInsight objects
//--------------------------------------------------------------------------------------------------
QJsonObject RimWorkflowJob::inputValues() const
{
    QJsonObject values;
    for ( RimWorkflowTaskInput* input : taskInputs() )
    {
        if ( input->count() > 0 ) values.insert( input->taskName(), input->jsonValues() );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
/// Values that can be saved to input.yaml
//--------------------------------------------------------------------------------------------------
QMap<QString, QJsonObject> RimWorkflowJob::literalInputValues() const
{
    QMap<QString, QJsonObject> values;
    for ( RimWorkflowTaskInput* input : taskInputs() )
    {
        if ( input->count() > 0 ) values.insert( input->taskName(), input->literalValues() );
    }
    return values;
}

//--------------------------------------------------------------------------------------------------
/// Write the input values as JSON, which is also valid YAML
//--------------------------------------------------------------------------------------------------
QString RimWorkflowJob::writeInputYaml( const QString& path ) const
{
    QFile out( path );
    if ( !out.open( QIODevice::WriteOnly | QIODevice::Truncate ) ) return {};
    out.write( QJsonDocument( inputValues() ).toJson( QJsonDocument::Indented ) );
    out.close();
    return path;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimWorkflowJob::inputValidationError() const
{
    for ( const auto* input : taskInputs() )
    {
        for ( const auto* binding : input->items() )
        {
            const auto* dict = dynamic_cast<const RimWorkflowDictBinding*>( binding );
            if ( !dict || !dict->isObjectReference() ) continue;

            // Validate the effective rows: ignore unentered keys and use the last row for duplicate keys.
            const auto values = dict->toJsonValue().toObject();
            for ( auto it = values.begin(); it != values.end(); ++it )
            {
                if ( it.value().isNull() )
                    return QString( "Select an object for %1.%2 at key '%3' or remove the entry." )
                        .arg( input->taskName(), dict->fieldName(), it.key() );
            }
        }
    }
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWorkflowJob::runJob()
{
    if ( isRunning() )
    {
        RiaLogging::warning( "Job is already running." );
        return;
    }

    auto* workflow = firstAncestorOrThisOfType<RimWorkflow>();
    if ( !workflow )
    {
        RiaLogging::warning( "Cannot run job: parent workflow not found." );
        return;
    }

    if ( const QString error = inputValidationError(); !error.isEmpty() )
    {
        RiaLogging::warning( QString( "Cannot run workflow: %1" ).arg( error ).toStdString() );
        return;
    }

    auto port = RiaApplication::instance()->activeGrpcPortNumber();
    if ( !port.has_value() )
    {
        RiaLogging::warning( "Cannot run workflow: gRPC server is not active. Enable it in Preferences." );
        return;
    }

    QString python = RimWorkflow::findPythonExecutable();
    if ( python.isEmpty() )
    {
        RiaLogging::warning( "Cannot run workflow: no Python interpreter found." );
        return;
    }

    QDir    tmp( QDir::tempPath() );
    QString runDir = QString( "resinsight_workflow_%1" ).arg( QUuid::createUuid().toString( QUuid::WithoutBraces ) );
    if ( !tmp.mkpath( runDir ) )
    {
        RiaLogging::warning( "Cannot create temp dir for workflow run." );
        return;
    }

    auto runSource = workflow->prepareRunSource( tmp.absoluteFilePath( runDir ) );
    if ( !runSource )
    {
        RiaLogging::warning( QString( "Cannot run workflow: %1" ).arg( runSource.error() ).toStdString() );
        return;
    }
    QString inputPath = tmp.absoluteFilePath( runDir + "/input.yaml" );
    if ( writeInputYaml( inputPath ).isEmpty() )
    {
        RiaLogging::warning( "Failed to write input.yaml" );
        return;
    }

    m_runId = QUuid::createUuid().toString( QUuid::WithoutBraces );
    m_taskStates.clear();
    m_taskErrors.clear();
    m_itemStates.clear();
    m_itemErrors.clear();
    for ( const auto& task : workflow->editorGraph().tasks )
    {
        const QString& taskName = task.config.name;
        if ( !taskName.isEmpty() ) m_taskStates.insert( taskName, "pending" );
    }
    m_activeTask.clear();
    m_runStatus = "Running";

    const QStringList args = RimWorkflowHelperProcess::helperArguments(
        runSource->baseArgs + QStringList{ "--input", inputPath, "--grpc-port", QString::number( port.value() ), "--run-id", m_runId } );

    QProcessEnvironment env   = RimWorkflowHelperProcess::runEnvironment( runSource->pythonModuleDirectory, port.value() );
    const QString       label = workflow->uiName() + " / " + m_name();

    m_runner                                    = new RiuWorkflowJobRunner( label, RiuMainWindow::instance() );
    const QString                         runId = m_runId;
    const caf::PdmPointer<RimWorkflowJob> safeJob( this );
    QObject::connect( m_runner,
                      &RiuWorkflowJobRunner::taskStateChanged,
                      m_runner,
                      [safeJob, runId]( const QString& eventRunId, const QString& taskName, const QString& state, const QString& error )
                      {
                          if ( safeJob && eventRunId == runId ) safeJob->updateTaskState( runId, taskName, state, error );
                      } );
    QObject::connect( m_runner,
                      &RiuWorkflowJobRunner::mapItemStateChanged,
                      m_runner,
                      [safeJob,
                       runId]( const QString& eventRunId, const QString& taskName, const QString& item, const QString& state, const QString& error )
                      {
                          if ( safeJob && eventRunId == runId ) safeJob->updateItemState( runId, taskName, item, state, error );
                      } );
    QObject::connect( m_runner,
                      &RiuWorkflowJobRunner::runFinished,
                      m_runner,
                      [safeJob, runId]( bool succeeded, bool cancelled )
                      {
                          if ( safeJob ) safeJob->finishRun( runId, succeeded, cancelled );
                      } );
    m_runner->start( python, args, env );

    // Notify after the start, so the runner reports the job as running
    if ( auto* window = RiuMainWindow::instance() ) window->workflowJobStateChanged( this );
}
