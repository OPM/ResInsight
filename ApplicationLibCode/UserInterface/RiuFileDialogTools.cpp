/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2020 Equinor ASA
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

#include "RiuFileDialogTools.h"

#include "RiaApplication.h"
#include "RiaPreferences.h"
#include "RiaPreferencesSystem.h"

#include <QDir>
#include <QFileDialog>
#include <QSettings>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Options controlling if the native or the Qt file dialog is used
//--------------------------------------------------------------------------------------------------
QFileDialog::Options dialogOptions()
{
    return RiuFileDialogTools::useNativeDialogs() ? QFileDialog::Options() : QFileDialog::Options( QFileDialog::DontUseNativeDialog );
}

//--------------------------------------------------------------------------------------------------
/// The native dialog does not support a history, so the Qt dialog is used to show recently used
/// folders in the "Look in" dropdown
//--------------------------------------------------------------------------------------------------
QString getExistingDirectoryWithHistory( QWidget* parent, const QString& caption, const QString& dir, QFileDialog::Options options )
{
    const QString registryKey      = "RiuFileDialogTools/RecentFolders";
    const int     maxRecentFolders = 10;

    QSettings   settings;
    QStringList recentFolders;
    for ( const QString& folder : settings.value( registryKey ).toStringList() )
    {
        if ( QDir( folder ).exists() ) recentFolders.push_back( folder );
    }

    QFileDialog dialog( parent, caption, dir );
    dialog.setFileMode( QFileDialog::Directory );
    dialog.setOptions( options );

    // The dialog lists the history with the last entry on top
    QStringList history( recentFolders.rbegin(), recentFolders.rend() );
    dialog.setHistory( history );

    if ( dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty() ) return {};

    const QString selectedFolder = QDir::cleanPath( dialog.selectedFiles().front() );

    recentFolders.removeAll( selectedFolder );
    recentFolders.prepend( selectedFolder );
    while ( recentFolders.size() > maxRecentFolders )
    {
        recentFolders.removeLast();
    }
    settings.setValue( registryKey, recentFolders );

    return selectedFolder;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiuFileDialogTools::useNativeDialogs()
{
    RiaApplication* app = RiaApplication::instance();
    if ( app && app->preferences() && app->preferences()->systemPreferences() )
    {
        return app->preferences()->systemPreferences()->useNativeFileDialogs();
    }

    // The preferences are not available, use the default for the platform
    return RiaPreferencesSystem::defaultUseNativeFileDialogs();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiuFileDialogTools::getSaveFileName( QWidget*       parent /*= nullptr*/,
                                             const QString& caption /*= QString()*/,
                                             const QString& dir /*= QString()*/,
                                             const QString& filter /*= QString()*/,
                                             QString*       selectedFilter /*= nullptr */ )
{
    return QFileDialog::getSaveFileName( parent, caption, dir, filter, selectedFilter, dialogOptions() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RiuFileDialogTools::getOpenFileNames( QWidget*       parent /*= nullptr*/,
                                                  const QString& caption /*= QString()*/,
                                                  const QString& dir /*= QString()*/,
                                                  const QString& filter /*= QString()*/,
                                                  QString*       selectedFilter /*= nullptr */ )
{
    return QFileDialog::getOpenFileNames( parent, caption, dir, filter, selectedFilter, dialogOptions() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiuFileDialogTools::getExistingDirectory( QWidget*       parent /*= nullptr*/,
                                                  const QString& caption /*= QString()*/,
                                                  const QString& dir /*= QString() */ )
{
    const QFileDialog::Options folderOptions = QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks | dialogOptions();
    if ( !useNativeDialogs() ) return getExistingDirectoryWithHistory( parent, caption, dir, folderOptions );

    return QFileDialog::getExistingDirectory( parent, caption, dir, folderOptions );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiuFileDialogTools::getOpenFileName( QWidget*       parent /*= nullptr*/,
                                             const QString& caption /*= QString()*/,
                                             const QString& dir /*= QString()*/,
                                             const QString& filter /*= QString()*/,
                                             QString*       selectedFilter /*= nullptr */ )
{
    return QFileDialog::getOpenFileName( parent, caption, dir, filter, selectedFilter, dialogOptions() );
}
