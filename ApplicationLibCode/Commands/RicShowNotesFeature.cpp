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

#include "RicShowNotesFeature.h"

#include "RiaGuiApplication.h"

#include "Components/RimObjectNotesCollection.h"

#include "RiuDockWidgetTools.h"
#include "RiuNotesPanel.h"
#include "RiuPlotMainWindow.h"

#include "cafPdmObject.h"
#include "cafSelectionManager.h"

#include "DockWidget.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicShowNotesFeature, "RicShowNotesFeature" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
caf::PdmObject* RicShowNotesFeature::selectedObjectWithNotes()
{
    const auto uiItems = caf::SelectionManager::instance()->selectedItems();
    if ( uiItems.size() != 1 ) return nullptr;

    auto* object = dynamic_cast<caf::PdmObject*>( uiItems.front() );
    if ( !object || RimObjectNotesCollection::notesFor( object ).trimmed().isEmpty() ) return nullptr;

    return object;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicShowNotesFeature::isCommandEnabled() const
{
    return selectedObjectWithNotes() != nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicShowNotesFeature::onActionTriggered( bool isChecked )
{
    auto* object     = selectedObjectWithNotes();
    auto* mainWindow = RiaGuiApplication::activeMainWindow();
    if ( !object || !mainWindow ) return;

    const QString dockWidgetName = dynamic_cast<RiuPlotMainWindow*>( mainWindow ) ? RiuDockWidgetTools::plotMainWindowNotesName()
                                                                                  : RiuDockWidgetTools::mainWindowNotesName();

    auto* dockWidget = RiuDockWidgetTools::findDockWidget( mainWindow->dockManager(), dockWidgetName );
    if ( !dockWidget ) return;

    // The panel follows the last changed selection, which can be in another tree view
    if ( auto* panel = dynamic_cast<RiuNotesPanel*>( dockWidget->widget() ); panel && panel->selectedObject() != object )
    {
        panel->showNotesFor( object );
    }

    // Opens a closed dock widget, and makes it the current tab
    dockWidget->toggleView( true );
    dockWidget->raise();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicShowNotesFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Show Notes" );
    actionToSetup->setIcon( QIcon( ":/codicons/note.svg" ) );
}
