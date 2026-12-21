/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2021     Equinor ASA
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

#include "cafAppEnum.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RiaPreferencesSystem : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    enum class EclipseTextFileReaderMode
    {
        MEMORY_MAPPED_FILE,
        FILE,
    };
    using EclipseTextFileReaderModeType = caf::AppEnum<EclipseTextFileReaderMode>;

    enum class FileDialogType
    {
        NATIVE,
        QT,
    };
    using FileDialogTypeEnum = caf::AppEnum<FileDialogType>;

public:
    RiaPreferencesSystem();

    static RiaPreferencesSystem* current();

    void    setAppendClassNameToUiText( bool enable );
    bool    appendClassNameToUiText() const;
    bool    appendFieldKeywordToToolTipText() const;
    bool    showViewIdInProjectTree() const;
    bool    showTestToolbar() const;
    bool    includeFractureDebugInfoFile() const;
    bool    showProjectChangedDialog() const;
    QString holoLensExportFolder() const;
    bool    useShaders() const;
    bool    show3dInformation() const;
    QString gtestFilter() const;
    bool    showProgressBar() const;
    bool    showPdfExportDialog() const;
    double  exportPdfScalingFactor() const;

    std::optional<int> threadCount() const;

    int minimumAngularCellCount() const;

    EclipseTextFileReaderMode eclipseTextFileReaderMode() const;

    // Native dialogs are the default on Windows, Qt dialogs on other platforms. The default is used when the
    // setting is missing from the stored preferences, or when the preferences are not available.
    static bool defaultUseNativeFileDialogs();
    bool        useNativeFileDialogs() const;

    bool isLoggingActivatedForKeyword( const QString& keyword ) const;
    bool isFeatureEnabled( const QString& keyword ) const;

    // Read directly from the application settings store, for use before the QApplication object
    // (and thus the preferences object) exists.
    static bool isFeatureEnabledInSettingsStore( const QString& keyword );

    void appendExperimentalFeaturesItems( caf::PdmUiOrdering& uiOrdering );

protected:
    void                          defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    QList<caf::PdmOptionItemInfo> calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions ) override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void initAfterRead() override;

private:
    caf::PdmField<bool> m_appendClassNameToUiText;
    caf::PdmField<bool> m_appendFieldKeywordToToolTipText;
    caf::PdmField<bool> m_showViewIdInProjectTree;
    caf::PdmField<bool> m_useShaders;
    caf::PdmField<bool> m_showHud;

    caf::PdmField<bool> m_showProjectChangedDialog;

    caf::PdmField<bool>    m_showTestToolbar;
    caf::PdmField<bool>    m_includeFractureDebugInfoFile;
    caf::PdmField<QString> m_holoLensExportFolder;

    caf::PdmField<bool>   m_showPdfExportDialog;
    caf::PdmField<double> m_exportScalingFactor;

    caf::PdmField<bool> m_showProgressBar;

    caf::PdmField<int> m_mimimumAngularCellCount;

    caf::PdmField<QString> m_gtestFilter;

    caf::PdmField<EclipseTextFileReaderModeType> m_eclipseReaderMode;

    caf::PdmField<FileDialogTypeEnum> m_fileDialogType;

    caf::PdmField<QString> m_keywordsForLogging;

    caf::PdmField<std::vector<QString>> m_enabledFeatures;
    caf::PdmField<QString>              m_currentFeatureKeyword; // Transient: keyword of the highlighted feature row
    caf::PdmField<QString>              m_selectedFeatureDescription; // Transient: description shown below the list
    caf::PdmField<QString>              m_featureKeywords; // Legacy free-text field, kept for migration only

    caf::PdmField<std::pair<bool, QString>> m_maximumNumberOfThreads;
};
