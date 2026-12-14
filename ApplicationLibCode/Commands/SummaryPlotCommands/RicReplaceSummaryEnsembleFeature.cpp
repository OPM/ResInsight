/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025 Equinor ASA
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

#include "RicReplaceSummaryEnsembleFeature.h"

#include "Ensemble/RiaEnsembleImportTools.h"
#include "RiaFilePathTools.h"
#include "RiaGuiApplication.h"
#include "RiaLogging.h"
#include "RiaQStringFormatter.h"
#include "Summary/RiaSummaryTools.h"

#include "RicImportGridAndSummaryEnsembleDialog.h"

#include "EnsembleFileSet/RimEnsembleFileSet.h"
#include "EnsembleFileSet/RimEnsembleFileSetCollection.h"
#include "RimProject.h"
#include "RimSummaryCase.h"
#include "RimSummaryCaseMainCollection.h"
#include "RimSummaryEnsemble.h"
#include "Summary/Ensemble/RimSummaryFileSetEnsemble.h"

#include "cafPdmObject.h"
#include "cafSelectionManager.h"

#include <QAction>

CAF_CMD_SOURCE_INIT( RicReplaceSummaryEnsembleFeature, "RicReplaceSummaryEnsembleFeature" );

//--------------------------------------------------------------------------------------------------
/// Find the path pattern of the existing ensemble, where the varying realization number is replaced by '*'
//--------------------------------------------------------------------------------------------------
static RicImportGridAndSummaryEnsembleReplaceValues findInitialSearchValues( RimSummaryEnsemble* summaryEnsemble )
{
    RicImportGridAndSummaryEnsembleReplaceValues initialValues;
    initialValues.groupingMode = summaryEnsemble->groupingMode();

    QString pattern;
    if ( auto fileSetEnsemble = dynamic_cast<RimSummaryFileSetEnsemble*>( summaryEnsemble ) )
    {
        if ( auto fileSet = fileSetEnsemble->ensembleFileSet() ) pattern = fileSet->pathPattern();
    }

    QStringList paths;
    for ( auto summaryCase : summaryEnsemble->allSummaryCases() )
    {
        paths.append( RiaFilePathTools::removeFileExtension( RiaFilePathTools::toInternalSeparator( summaryCase->summaryHeaderFilename() ) ) );
    }

    if ( pattern.isEmpty() && !paths.isEmpty() )
    {
        pattern = RiaEnsembleImportTools::findPathPattern( paths, "*" ).first;
    }

    if ( !pattern.isEmpty() )
    {
        pattern = RiaFilePathTools::removeFileExtension( RiaFilePathTools::toInternalSeparator( pattern ) );

        const auto separatorIndex = pattern.lastIndexOf( '/' );
        if ( separatorIndex > 0 )
        {
            initialValues.pathFilter =
                RiaEnsembleImportTools::defaultSearchFolderPattern( pattern.left( separatorIndex ), initialValues.groupingMode );
        }
    }
    else if ( !paths.isEmpty() )
    {
        // No varying realization number found. Search from the directory common to all cases, to avoid dropping realizations.
        QStringList commonDirComponents;
        bool        allDirsEqual = true;
        for ( int i = 0; i < paths.size(); i++ )
        {
            const auto        separatorIndex = paths[i].lastIndexOf( '/' );
            const QStringList components     = paths[i].left( std::max<qsizetype>( separatorIndex, 0 ) ).split( '/' );

            if ( i == 0 )
            {
                commonDirComponents = components;
                continue;
            }

            qsizetype commonCount = 0;
            while ( commonCount < std::min( commonDirComponents.size(), components.size() ) &&
                    commonDirComponents[commonCount] == components[commonCount] )
            {
                commonCount++;
            }
            if ( commonCount != commonDirComponents.size() || commonCount != components.size() ) allDirsEqual = false;
            commonDirComponents = commonDirComponents.mid( 0, commonCount );
        }

        const QString commonDir = commonDirComponents.join( '/' );
        if ( !commonDir.isEmpty() )
        {
            initialValues.pathFilter = allDirsEqual
                                           ? RiaEnsembleImportTools::defaultSearchFolderPattern( commonDir, initialValues.groupingMode )
                                           : commonDir + "/*";
        }
    }
    return initialValues;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RicReplaceSummaryEnsembleFeature::isCommandEnabled() const
{
    auto summaryEnsemble = caf::SelectionManager::instance()->selectedItemOfType<RimSummaryEnsemble>();
    return summaryEnsemble != nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicReplaceSummaryEnsembleFeature::onActionTriggered( bool isChecked )
{
    auto summaryEnsemble = caf::SelectionManager::instance()->selectedItemOfType<RimSummaryEnsemble>();
    if ( !summaryEnsemble ) return;

    RiaLogging::info( std::format( "Starting replace ensemble for '{}'", summaryEnsemble->name() ) );

    auto result = RicImportGridAndSummaryEnsembleDialog::runReplaceSummaryDialog( RiaGuiApplication::widgetToUseAsParent(),
                                                                                  findInitialSearchValues( summaryEnsemble ) );
    if ( !result.ok ) return;

    const QStringList          fileNames = result.summaryFiles;
    const RiaDefines::FileType fileType  = RiaDefines::FileType::SMSPEC;

    if ( fileNames.isEmpty() ) return;

    if ( auto fileSetEnsemble = dynamic_cast<RimSummaryFileSetEnsemble*>( summaryEnsemble ) )
    {
        if ( auto fileSet = fileSetEnsemble->ensembleFileSet() )
        {
            auto collection = RimProject::current()->ensembleFileSetCollection();

            fileSet->findAndSetPathPatternAndRangeString( fileNames );

            collection->updateFileSetNames();
            collection->updateAllRequiredEditors();

            RiaLogging::info( std::format( "Completed replace ensemble, new name is '{}'", summaryEnsemble->name() ) );

            return;
        }

        RiaLogging::error( "Failed to get ensemble file set from summary ensemble." );
        return;
    }

    RiaEnsembleImportTools::CreateConfig createConfig{ .fileType              = fileType,
                                                       .ensembleOrGroup       = false,
                                                       .allowDialogs          = false,
                                                       .buildSummaryAddresses = false };

    auto newCases = RiaEnsembleImportTools::createSummaryCasesFromFiles( fileNames, createConfig );
    if ( newCases.empty() )
    {
        RiaLogging::warning( "No new cases are created." );
        return;
    }

    summaryEnsemble->replaceCases( newCases );

    // Update name of cases and ensemble after all cases are added
    for ( auto summaryCase : newCases )
    {
        summaryCase->setDisplayNameOption( RimCaseDisplayNameTools::DisplayName::SHORT_CASE_NAME );
        summaryCase->updateAutoShortName();
    }

    if ( auto sumCaseMainColl = RiaSummaryTools::summaryCaseMainCollection() )
    {
        sumCaseMainColl->updateEnsembleNames();
        sumCaseMainColl->updateAllRequiredEditors();
    }

    RiaSummaryTools::updateConnectedPlots( summaryEnsemble );

    RiaLogging::info( std::format( "Completed replace ensemble, new name is '{}'", summaryEnsemble->name() ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicReplaceSummaryEnsembleFeature::setupActionLook( QAction* actionToSetup )
{
    actionToSetup->setText( "Replace" );
    actionToSetup->setIcon( QIcon( ":/ReplaceCase16x16.png" ) );
}
