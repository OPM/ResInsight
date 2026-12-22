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

#include "RicWorkflowFeatureTools.h"

#include "RicWorkflowLocationUi.h"

#include "RimProject.h"
#include "Workflow/RimWorkflow.h"
#include "Workflow/RimWorkflowCollection.h"
#include "Workflow/RimWorkflowDefinitionTools.h"
#include "Workflow/RimWorkflowJob.h"

#include "Riu3DMainWindowTools.h"
#include "RiuMainWindow.h"
#include "RiuWorkflowEditorWidget.h"
#include "RiuWorkflowInstalledList.h"
#include "RiuWorkflowTaskPalette.h"

#include "cafPdmPointer.h"
#include "cafSelectionManagerTools.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

#include <algorithm>

namespace
{
//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflowCollection* workflowCollection()
{
    RimProject* project = RimProject::current();
    return project ? project->workflowCollection() : nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void addAndSelect( RimWorkflow* workflow )
{
    RimWorkflowCollection* collection = workflowCollection();
    collection->addItem( workflow );
    collection->updateConnectedEditors();
    Riu3DMainWindowTools::selectAsCurrentItem( workflow );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool hasWorkflowFile( const QString& directory )
{
    return QFileInfo( QDir( directory ).absoluteFilePath( "workflow.yaml" ) ).isFile();
}

//--------------------------------------------------------------------------------------------------
/// Save a workflow that a nested task runs. Tells why when it cannot be saved.
//--------------------------------------------------------------------------------------------------
bool saveInnerWorkflow( RimWorkflow* inner )
{
    if ( inner->isLocked() )
    {
        RicWorkflowFeatureTools::showError( "Save Workflow",
                                            QString( "'%1' cannot be saved while one of its jobs is running." ).arg( inner->name() ) );
        return false;
    }
    return RicWorkflowFeatureTools::saveWorkflow( inner );
}

//--------------------------------------------------------------------------------------------------
/// A run reads the saved files of nested workflows, so offer to save the ones with unsaved changes.
/// False if the workflow should not be run.
//--------------------------------------------------------------------------------------------------
bool saveInnerWorkflowsBeforeRun( RimWorkflow* outerWorkflow )
{
    RimWorkflowCollection* collection = workflowCollection();
    if ( !collection || !outerWorkflow ) return true;

    std::vector<caf::PdmPointer<RimWorkflow>> unsaved;
    QStringList                               names;
    bool                                      allHaveFiles = true;
    for ( RimWorkflow* inner : collection->unsavedInnerWorkflows( outerWorkflow ) )
    {
        unsaved.emplace_back( inner );
        names.append( QString( "'%1'" ).arg( inner->name() ) );
        allHaveFiles = allHaveFiles && hasWorkflowFile( inner->workflowDirectory() );
    }
    if ( unsaved.empty() ) return true;

    QMessageBox box( QMessageBox::Question,
                     "Run Workflow",
                     QString( "Nested workflows with unsaved changes: %1.\n\nA run uses the saved versions." ).arg( names.join( ", " ) ),
                     QMessageBox::Cancel,
                     Riu3DMainWindowTools::mainWindowWidget() );
    auto*       save     = box.addButton( "Save and Run", QMessageBox::AcceptRole );
    auto*       runSaved = allHaveFiles ? box.addButton( "Run Saved Versions", QMessageBox::DestructiveRole ) : nullptr;
    box.setDefaultButton( save );

    // The workflows may be deleted while the dialog is open
    caf::PdmPointer<RimWorkflow> outer = outerWorkflow;
    box.exec();
    if ( !outer ) return false;
    if ( runSaved && box.clickedButton() == runSaved ) return true;
    if ( box.clickedButton() != save ) return false;

    const int revision = outer->revision();
    for ( const auto& inner : unsaved )
    {
        if ( !inner || !saveInnerWorkflow( inner ) ) return false;
    }
    if ( !outer ) return false;
    if ( outer->revision() != revision )
    {
        RicWorkflowFeatureTools::showError( "Run Workflow",
                                            "Saving changed the inputs or outputs of a nested task. Check its values and connections, "
                                            "then run the workflow again." );
        return false;
    }
    return true;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflow* RicWorkflowFeatureTools::selectedWorkflow()
{
    if ( auto* workflow = caf::firstAncestorOfTypeFromSelectedObject<RimWorkflow>() ) return workflow;
    return displayedWorkflow();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWorkflow* RicWorkflowFeatureTools::displayedWorkflow()
{
    auto* window = RiuMainWindow::instance();
    return window ? window->displayedWorkflow() : nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuWorkflowEditorWidget* RicWorkflowFeatureTools::workflowEditor()
{
    auto* window = RiuMainWindow::instance();
    return window ? window->workflowEditor() : nullptr;
}

//--------------------------------------------------------------------------------------------------
/// An empty workflow, saved to its folder on the first Save
//--------------------------------------------------------------------------------------------------
RimWorkflow* RicWorkflowFeatureTools::newWorkflow( const QString& title, const QString& defaultName, bool select )
{
    RimWorkflowCollection* collection = workflowCollection();
    if ( !collection ) return nullptr;

    const auto location = RicWorkflowLocationUi::askForLocation( title, defaultName );
    if ( !location ) return nullptr;

    auto* workflow = new RimWorkflow;
    workflow->setUnsavedDefinition( RimWorkflowDefinitionTools::createEmpty( location->name ), {}, location->folder );
    if ( select )
    {
        addAndSelect( workflow );
    }
    else
    {
        collection->addItem( workflow );
        collection->updateConnectedEditors();
    }
    return workflow;
}

//--------------------------------------------------------------------------------------------------
/// The YAML workflows that `outer` can run as nested tasks: every workflow with a folder, saved or
/// not, except `outer` itself
//--------------------------------------------------------------------------------------------------
std::vector<RimWorkflow*> RicWorkflowFeatureTools::nestableWorkflows( const RimWorkflow* outer )
{
    std::vector<RimWorkflow*> workflows;
    RimWorkflowCollection*    collection = workflowCollection();
    if ( !collection ) return workflows;

    for ( RimWorkflow* workflow : collection->items() )
    {
        if ( workflow == outer || workflow->workflowDirectory().isEmpty() ) continue;
        if ( workflow->source() != RimWorkflow::Source::YamlDirectory && workflow->source() != RimWorkflow::Source::Unsaved ) continue;
        workflows.push_back( workflow );
    }
    std::ranges::sort( workflows, {}, []( const RimWorkflow* workflow ) { return workflow->name().toLower(); } );
    return workflows;
}

//--------------------------------------------------------------------------------------------------
/// Ask for the name and folder of a new workflow, move the tasks there and replace them with a
/// nested task running it
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::extractNestedWorkflow( RimWorkflow* outerWorkflow, const QStringList& tasks, QString* addedName )
{
    // The workflow may be deleted while the dialog is open
    caf::PdmPointer<RimWorkflow> outer      = outerWorkflow;
    RimWorkflowCollection*       collection = workflowCollection();
    if ( !outer || !collection || !outer->isEditable() || outer->isLocked() ) return false;

    const auto location = RicWorkflowLocationUi::askForLocation( "Extract to Nested Workflow", "extracted_workflow" );
    if ( !location || !outer || !outer->isEditable() || outer->isLocked() ) return false;

    // The extraction refuses a folder that has a workflow, which then must not be loaded either
    const bool hadWorkflow = hasWorkflowFile( location->folder );
    auto       result      = outer->extractNestedWorkflow( tasks, location->name, location->folder, addedName );
    // The new folder may be written even when the edit failed
    if ( !hadWorkflow && hasWorkflowFile( location->folder ) ) collection->addWorkflowFromDirectory( location->folder );
    if ( !result )
    {
        showError( "Extract to Nested Workflow", result.error() );
        return false;
    }
    return true;
}

//--------------------------------------------------------------------------------------------------
/// A nested task runs the saved files of a workflow, so ask to save the workflow in `innerDirectory`
/// when it has unsaved changes. False if it should not be added as a nested task.
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::saveBeforeNesting( const QString& innerDirectory )
{
    RimWorkflowCollection*       collection = workflowCollection();
    caf::PdmPointer<RimWorkflow> inner      = collection ? collection->findWorkflowByDirectory( innerDirectory ) : nullptr;
    if ( !inner || !inner->isEditable() || ( !inner->isDirty() && !inner->hasUnsavedInputValues() ) ) return true;

    if ( inner->definition().nodes.empty() )
    {
        showError( "Add Nested Workflow", QString( "'%1' has no tasks. Add a task to it first." ).arg( inner->name() ) );
        return false;
    }

    const QString reason = hasWorkflowFile( inner->workflowDirectory() ) ? "has unsaved changes" : "is not saved yet";
    QMessageBox   box( QMessageBox::Question,
                     "Add Nested Workflow",
                     QString( "'%1' %2. A nested task runs the saved workflow.\n\nSave '%1' and add it?" ).arg( inner->name(), reason ),
                     QMessageBox::Cancel,
                     Riu3DMainWindowTools::mainWindowWidget() );
    auto*         save = box.addButton( "Save and Add", QMessageBox::AcceptRole );
    box.setDefaultButton( save );
    box.exec();
    return box.clickedButton() == save && inner && saveInnerWorkflow( inner );
}

//--------------------------------------------------------------------------------------------------
/// The workflow of a folder, loaded into the project tree if it is not there yet
//--------------------------------------------------------------------------------------------------
RimWorkflow* RicWorkflowFeatureTools::workflowInDirectory( const QString& directory )
{
    RimWorkflowCollection* collection = workflowCollection();
    if ( !collection || directory.isEmpty() ) return nullptr;
    if ( RimWorkflow* workflow = collection->findWorkflowByDirectory( directory ) ) return workflow;
    if ( !hasWorkflowFile( directory ) ) return nullptr;
    return collection->addWorkflowFromDirectory( directory );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicWorkflowFeatureTools::selectWorkflow( RimWorkflow* workflow )
{
    if ( workflow ) Riu3DMainWindowTools::selectAsCurrentItem( workflow );
}

//--------------------------------------------------------------------------------------------------
/// An editable copy with the values of the selected job. Python modules next to the source YAML
/// are copied on the first Save.
//--------------------------------------------------------------------------------------------------
RimWorkflow* RicWorkflowFeatureTools::duplicateAsEditable( RimWorkflow* workflow )
{
    if ( !workflow || !workflowCollection() ) return nullptr;
    if ( !workflow->loadError().isEmpty() )
    {
        showError( "Duplicate Workflow", workflow->loadError() );
        return nullptr;
    }
    if ( !workflow->definition().editable )
    {
        showError( "Duplicate Workflow",
                   QString( "An editable copy is not possible:\n%1" ).arg( workflow->definition().readOnlyReasons.join( "\n" ) ) );
        return nullptr;
    }

    const auto location = RicWorkflowLocationUi::askForLocation( "Duplicate as Editable", workflow->name() + "_copy" );
    if ( !location ) return nullptr;

    RimWorkflowDefinition copy = RimWorkflowDefinitionTools::editableCopy( workflow->definition(), location->name );
    copy.inputs.insert( workflow->inputValuesForSave() );

    auto* duplicate = new RimWorkflow;
    duplicate->setUnsavedDefinition( copy, workflow->sourceDirectory(), location->folder );
    addAndSelect( duplicate );
    if ( !duplicate->isEditable() )
        showError( "Duplicate Workflow", QString( "The copy cannot be edited: %1" ).arg( duplicate->readOnlyReason() ) );
    return duplicate;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::saveWorkflow( RimWorkflow* workflow )
{
    if ( !workflow || !workflow->isEditable() || workflow->isLocked() ) return false;
    if ( workflow->source() == RimWorkflow::Source::Unsaved && workflow->workflowDirectory().isEmpty() ) return saveWorkflowAs( workflow );

    const QStringList warnings = workflow->saveInPlaceWarnings();
    if ( !warnings.isEmpty() )
    {
        const auto answer = QMessageBox::question( Riu3DMainWindowTools::mainWindowWidget(),
                                                   "Save Workflow",
                                                   warnings.join( "\n\n" ) + "\n\nSave anyway?",
                                                   QMessageBox::Save | QMessageBox::Cancel,
                                                   QMessageBox::Cancel );
        if ( answer != QMessageBox::Save ) return false;
    }

    const bool firstSave = !hasWorkflowFile( workflow->workflowDirectory() );
    auto       result    = workflow->save();
    if ( !result )
    {
        showError( "Save Workflow", result.error() );
        return false;
    }
    workflow->updateConnectedEditors();
    if ( auto* collection = workflowCollection() ) collection->refreshNestedTaskTypes( workflow, firstSave );
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::saveWorkflowAs( RimWorkflow* workflow )
{
    if ( !workflow || !workflow->isEditable() || workflow->isLocked() ) return false;

    const auto location = RicWorkflowLocationUi::askForLocation( "Save Workflow As", workflow->name() );
    if ( !location ) return false;

    const bool rename = location->name != workflow->name();
    if ( rename )
    {
        auto renamed = workflow->applyEdit( RimWorkflowDefinitionTools::renameWorkflow( workflow->definition(), location->name ) );
        if ( !renamed )
        {
            showError( "Save Workflow As", renamed.error() );
            return false;
        }
    }

    const bool firstSave = !hasWorkflowFile( location->folder );
    auto       result    = workflow->saveAs( location->folder );
    if ( !result )
    {
        if ( rename ) workflow->undo();
        showError( "Save Workflow As", result.error() );
        return false;
    }
    workflow->updateConnectedEditors();
    if ( auto* collection = workflowCollection() ) collection->refreshNestedTaskTypes( workflow, firstSave );
    return true;
}

//--------------------------------------------------------------------------------------------------
/// Ask for a new name; the workflow folder gets the same name
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::renameWorkflow( RimWorkflow* workflowToRename )
{
    // The workflow may be deleted while a dialog is open
    caf::PdmPointer<RimWorkflow> workflow = workflowToRename;
    if ( !workflow || !workflow->isEditable() || workflow->isLocked() ) return false;

    QWidget* parent = Riu3DMainWindowTools::mainWindowWidget();
    while ( true )
    {
        bool          ok      = false;
        const QString newName = QInputDialog::getText( parent,
                                                       "Rename Workflow",
                                                       "Workflow name (letters, digits and underscores):",
                                                       QLineEdit::Normal,
                                                       workflow->name(),
                                                       &ok )
                                    .trimmed();
        if ( !ok || !workflow || newName == workflow->name() ) return false;

        if ( !RimWorkflowDefinitionTools::isIdentifier( newName ) )
        {
            showError( "Rename Workflow",
                       QString( "'%1' is not a valid workflow name; use letters, digits and underscores, and do not start with a digit." )
                           .arg( newName ) );
            if ( !workflow ) return false;
            continue;
        }

        // The workflow may have changed or be deleted while the dialog was open
        if ( !workflow->isEditable() || workflow->isLocked() ) return false;

        bool acceptWarnings = false;
        if ( const QStringList warnings = workflow->saveInPlaceWarnings(); !warnings.isEmpty() )
        {
            const auto answer = QMessageBox::question( parent,
                                                       "Rename Workflow",
                                                       warnings.join( "\n\n" ) + "\n\nRename anyway?",
                                                       QMessageBox::Yes | QMessageBox::Cancel,
                                                       QMessageBox::Cancel );
            // The workflow may have changed or be deleted while the question was open
            if ( answer != QMessageBox::Yes || !workflow || !workflow->isEditable() || workflow->isLocked() ) return false;
            acceptWarnings = true;
        }

        auto result = workflow->rename( newName, acceptWarnings );
        if ( !result )
        {
            showError( "Rename Workflow", result.error() );
            return false;
        }

        workflow->updateConnectedEditors();
        if ( auto* window = RiuMainWindow::instance() ) window->workflowDefinitionChanged( workflow );
        return true;
    }
}

//--------------------------------------------------------------------------------------------------
/// Ask, then move the workflow folder to the trash and remove the workflow from the project tree.
/// Only a saved workflow folder, one holding workflow.yaml, is touched on disk; an unsaved
/// workflow has written nothing, and its target folder may belong to someone else. A folder that
/// is a link or a junction, like those into a git checkout, loses only the link.
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::deleteWorkflow( RimWorkflow* workflowToDelete )
{
    // The workflow may be deleted while the dialog is open
    caf::PdmPointer<RimWorkflow> workflow   = workflowToDelete;
    RimWorkflowCollection*       collection = workflowCollection();

    auto canDelete = [&]()
    {
        if ( !workflow || !collection || !workflow->isEditable() || workflow->isLocked() ) return false;
        const auto items = collection->items();
        return std::ranges::find( items, workflow.p() ) != items.end();
    };
    if ( !canDelete() ) return false;

    const QString   directory = workflow->workflowDirectory();
    const QFileInfo info( directory );
    const bool      isLink       = info.isSymLink() || info.isJunction();
    const bool      removeFolder = workflow->source() == RimWorkflow::Source::YamlDirectory && !directory.isEmpty() &&
                              ( isLink || ( info.isDir() && QFileInfo( QDir( directory ).absoluteFilePath( "workflow.yaml" ) ).isFile() ) );

    QString message = QString( "Delete the workflow '%1'?" ).arg( workflow->name() );
    if ( removeFolder && isLink )
        message += QString( "\n\nThe link %1 is removed. The folder it points to is kept." ).arg( directory );
    else if ( removeFolder )
        message += QString( "\n\nThe workflow folder %1 is moved to the trash." ).arg( directory );

    const auto answer = QMessageBox::question( Riu3DMainWindowTools::mainWindowWidget(),
                                               "Delete Workflow",
                                               message,
                                               QMessageBox::Yes | QMessageBox::No,
                                               QMessageBox::No );
    if ( answer != QMessageBox::Yes ) return false;

    // The workflow may have changed or be deleted while the dialog was open
    if ( !canDelete() || workflow->workflowDirectory() != directory ) return false;

    if ( removeFolder )
    {
        bool removed = false;
        if ( isLink )
        {
#ifdef Q_OS_WIN
            // Directory links and junctions are removed as directories, without following them
            removed = QDir().rmdir( directory );
#else
            removed = QFile::remove( directory );
#endif
        }
        else
        {
            removed = QFile::moveToTrash( directory );
        }

        if ( !removed )
        {
            showError( "Delete Workflow",
                       isLink ? QString( "Could not remove the link '%1'." ).arg( directory )
                              : QString( "Could not move the folder '%1' to the trash. Delete it manually." ).arg( directory ) );
            return false;
        }
    }

    collection->deleteItem( workflow );
    collection->updateConnectedEditors();
    if ( auto* window = RiuMainWindow::instance() ) window->workflowDefinitionChanged( nullptr );
    return true;
}

//--------------------------------------------------------------------------------------------------
/// Reload the task catalog and the workflow folders. Unsaved edits of saved workflows are lost.
//--------------------------------------------------------------------------------------------------
bool RicWorkflowFeatureTools::rescanWorkflows()
{
    RimWorkflowCollection* collection = workflowCollection();
    if ( !collection ) return false;

    QStringList dirtyNames;
    for ( RimWorkflow* workflow : collection->items() )
    {
        if ( workflow->source() != RimWorkflow::Source::Unsaved && workflow->isEditable() && workflow->isDirty() )
            dirtyNames << workflow->name();
    }
    if ( !dirtyNames.isEmpty() )
    {
        const auto answer =
            QMessageBox::question( Riu3DMainWindowTools::mainWindowWidget(),
                                   "Rescan Workflows",
                                   QString( "Rescanning discards the unsaved changes of: %1\n\nContinue?" ).arg( dirtyNames.join( ", " ) ),
                                   QMessageBox::Discard | QMessageBox::Cancel,
                                   QMessageBox::Cancel );
        if ( answer != QMessageBox::Discard ) return false;
    }

    collection->rescanWorkflows();

    if ( auto* window = RiuMainWindow::instance() ) window->workflowDefinitionChanged( nullptr );
    if ( auto* editor = workflowEditor() )
    {
        editor->palette()->reload();
        editor->installedList()->reload();
    }
    return true;
}

//--------------------------------------------------------------------------------------------------
/// Asks before running when nested workflows have unsaved changes, or when the last validation of
/// the workflow reported problems
//--------------------------------------------------------------------------------------------------
void RicWorkflowFeatureTools::runJob( RimWorkflowJob* job )
{
    if ( !job || job->isRunning() ) return;

    // The job may be deleted or started while a dialog is open
    caf::PdmPointer<RimWorkflowJob> guardedJob = job;
    auto*                           workflow   = job->firstAncestorOrThisOfType<RimWorkflow>();
    if ( !saveInnerWorkflowsBeforeRun( workflow ) || !guardedJob || job->isRunning() ) return;

    // E.g. the editor has not validated the workflow since it was loaded or edited
    if ( workflow && workflow->isEditable() && !workflow->isValidationCurrent() )
    {
        QApplication::setOverrideCursor( Qt::WaitCursor );
        workflow->validateNow();
        QApplication::restoreOverrideCursor();
    }

    if ( workflow && workflow->isEditable() && workflow->lastValidationFailed() )
    {
        const auto answer = QMessageBox::question( Riu3DMainWindowTools::mainWindowWidget(),
                                                   "Run Workflow",
                                                   "The last validation of the workflow reported problems. Run anyway?",
                                                   QMessageBox::Yes | QMessageBox::No,
                                                   QMessageBox::No );
        if ( answer != QMessageBox::Yes ) return;
    }
    job->runJob();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicWorkflowFeatureTools::cancelJob( RimWorkflowJob* job )
{
    if ( job && job->isRunning() ) job->cancelJob();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicWorkflowFeatureTools::showError( const QString& title, const QString& message )
{
    QMessageBox::warning( Riu3DMainWindowTools::mainWindowWidget(), title, message );
}
