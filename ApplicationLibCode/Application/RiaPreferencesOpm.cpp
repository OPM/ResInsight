/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025     Equinor ASA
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

#include "RiaPreferencesOpm.h"

#include "RiaApplication.h"
#include "RiaPreferences.h"
#include "RiaWslTools.h"

#include "Jobs/RimOpmFlowJobSettings.h"

#include "cafPdmUiCheckBoxEditor.h"
#include "cafPdmUiComboBoxEditor.h"
#include "cafPdmUiFilePathEditor.h"

CAF_PDM_SOURCE_INIT( RiaPreferencesOpm, "RiaPreferencesOpm" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaPreferencesOpm::RiaPreferencesOpm()
{
    CAF_PDM_InitFieldNoDefault( &m_opmFlowCommand, "opmFlowCommand", "Path to OPM Flow executable" );
    m_opmFlowCommand.uiCapability()->setUiEditorTypeName( caf::PdmUiFilePathEditor::uiEditorTypeName() );

    CAF_PDM_InitField( &m_useWsl, "useWsl", false, "Use WSL to run OPM Flow" );
    CAF_PDM_InitField( &m_useMpi, "useMpi", false, "Enable MPI" );

    CAF_PDM_InitField( &m_mpirunCommand, "mpirunCommand", QString( "/usr/bin/mpirun" ), "Path to mpirun or mpiexec executable" );
    m_mpirunCommand.uiCapability()->setUiEditorTypeName( caf::PdmUiFilePathEditor::uiEditorTypeName() );

    CAF_PDM_InitField( &m_makeFluxCommand, "makefluxCommand", QString( "/usr/bin/make_flux" ), "Path to OPM Flow make_flux executable" );
    m_makeFluxCommand.uiCapability()->setUiEditorTypeName( caf::PdmUiFilePathEditor::uiEditorTypeName() );

    CAF_PDM_InitField( &m_makeFluxArgument, "makefluxArgument", QString( "" ), "Optional argument for make_flux" );

    CAF_PDM_InitFieldNoDefault( &m_wslDistribution, "wslDistribution", "WSL Distribution to use:" );
    m_wslDistribution.uiCapability()->setUiEditorTypeName( caf::PdmUiComboBoxEditor::uiEditorTypeName() );

    CAF_PDM_InitFieldNoDefault( &m_jobSettings, "JobSettings", "OPM Flow Job Settings" );
    m_jobSettings = new RimOpmFlowJobSettings();
    m_jobSettings.uiCapability()->setUiTreeChildrenHidden( true );

    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_useWsl );
    caf::PdmUiNativeCheckBoxEditor::configureFieldForEditor( &m_useMpi );

    m_availableWslDists = RiaWslTools::wslDistributionList();
    if ( !m_availableWslDists.isEmpty() ) m_wslDistribution = m_availableWslDists.at( 0 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaPreferencesOpm* RiaPreferencesOpm::current()
{
    return RiaApplication::instance()->preferences()->opmPreferences();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiaPreferencesOpm::appendItems( caf::PdmUiOrdering& uiOrdering )
{
    caf::PdmUiGroup* opmGrp = uiOrdering.addNewGroup( "General Settings" );
    opmGrp->add( &m_opmFlowCommand );
    opmGrp->add( &m_makeFluxCommand );
    opmGrp->add( &m_makeFluxArgument );
    auto wslCmd = RiaWslTools::wslCommand();
    if ( !wslCmd.isEmpty() )
    {
        opmGrp->add( &m_useWsl );
        if ( m_useWsl() )
        {
            opmGrp->add( &m_wslDistribution );
        }
    }

    opmGrp->add( &m_useMpi );
    if ( m_useMpi() )
    {
        opmGrp->add( &m_mpirunCommand );
    }

    auto cmdGrp = uiOrdering.addNewGroup( "Default Command Line Settings" );
    m_jobSettings->uiOrdering( cmdGrp );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RiaPreferencesOpm::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;

    if ( fieldNeedingOptions == &m_wslDistribution )
    {
        for ( auto dist : m_availableWslDists )
        {
            options.push_back( caf::PdmOptionItemInfo( dist, QVariant::fromValue( dist ) ) );
        }
    }

    return options;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaPreferencesOpm::opmFlowCommand() const
{
    return m_opmFlowCommand;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaPreferencesOpm::mpirunCommand() const
{
    return m_mpirunCommand;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaPreferencesOpm::makeFluxCommand() const
{
    return m_makeFluxCommand;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiaPreferencesOpm::makeFluxArgument() const
{
    return m_makeFluxArgument().trimmed();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QStringList RiaPreferencesOpm::wslArguments() const
{
    QStringList options;
    if ( m_useWsl() )
    {
        options.append( "-d" );
        options.append( m_wslDistribution() );
    }

    return options;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaWslTools::WslOptions RiaPreferencesOpm::wslOptions() const
{
    return RiaWslTools::WslOptions{ .useWsl         = useWsl(),
                                    .wslCommand     = RiaWslTools::wslCommand(),
                                    .wslArguments   = wslArguments(),
                                    .wslEnvironment = RiaWslTools::wslEnvironmentVariables() };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaPreferencesOpm::validateFlowSettings() const
{
    return m_opmFlowCommand().size() > 0;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaPreferencesOpm::useWsl() const
{
    return m_useWsl();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RiaPreferencesOpm::useMpi() const
{
    return m_useMpi();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimOpmFlowJobSettings* RiaPreferencesOpm::createDefaultJobSettings() const
{
    return m_jobSettings->clone();
}
