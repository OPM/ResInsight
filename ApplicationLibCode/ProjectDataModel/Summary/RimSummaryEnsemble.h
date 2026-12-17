/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2016-     Statoil ASA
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

#include "RiaDefines.h"
#include "Summary/RiaSummaryDefines.h"
#include "cafPdmUiTreeAttributes.h"

#include "RifEclipseSummaryAddress.h"

#include "RigEnsembleParameter.h"

#include "cafPdmChildArrayField.h"
#include "cafPdmChildField.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmProxyValueField.h"

#include "cvfColor3.h"

#include <QString>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

class RimSummaryCase;
class RimSummaryAddressCollection;
class RiaSummaryAddressAnalyzer;
class RimSummaryEnsembleParameterCollection;

//==================================================================================================
///
//==================================================================================================
class RimSummaryEnsemble : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    caf::Signal<>                caseNameChanged;
    caf::Signal<RimSummaryCase*> caseRemoved;

    // Sent when the custom color of the ensemble is changed, enabled or disabled. Objects showing the ensemble connect to
    // this signal to update their color, see customColor().
    caf::Signal<> customColorChanged;

    // Sent when the data of the ensemble has changed, for instance when cases are added, removed or recomputed. Objects
    // showing the ensemble connect to this signal to reload their data. The argument is true if the plot showing the
    // data should be zoomed to fit the new data.
    caf::Signal<bool> dataChanged;

    // Sent when the cases of the ensemble have been deleted. There is nothing to read at that point, so objects showing
    // the ensemble clear their curves and do not reload.
    caf::Signal<> casesDeleted;

public:
    RimSummaryEnsemble();
    ~RimSummaryEnsemble() override;

    void removeCase( RimSummaryCase* summaryCase, bool notifyChange = true );
    void addCase( RimSummaryCase* summaryCase, bool notifyChange = true );
    void replaceCases( const std::vector<RimSummaryCase*>& summaryCases, bool notifyChange = true );

    virtual void reloadCases();

    virtual std::vector<RimSummaryCase*> allSummaryCases() const;
    RimSummaryCase*                      firstSummaryCase() const;

    QString name() const;

    void                                        setNameTemplate( const QString& name );
    void                                        setAutoName( bool autoName );
    virtual void                                updateName( const std::set<QString>& existingEnsembleNames );
    void                                        setUsePathKey1( bool useKey1 );
    void                                        setUsePathKey2( bool useKey2 );
    virtual std::pair<std::string, std::string> nameKeys() const;
    virtual QString                             nameTemplateText() const;

    void                             setGroupingMode( RiaDefines::EnsembleGroupingMode groupingMode );
    RiaDefines::EnsembleGroupingMode groupingMode() const;

    bool                                       isEnsemble() const;
    void                                       setAsEnsemble( bool isEnsemble );
    virtual std::set<RifEclipseSummaryAddress> ensembleSummaryAddresses() const;
    virtual std::set<time_t>                   ensembleTimeSteps() const;

    // Hint that these addresses are about to be read, given before the curves pull their values. Sources that
    // fetch data remotely can use it to load everything in one go instead of one blocking request per address.
    // Data is still loaded on demand, so this is an optimization only: not calling it changes nothing but speed.
    virtual void prefetchSummaryData( const std::vector<RifEclipseSummaryAddress>& resultAddresses ) {}

    // Hint that the ensemble parameters are about to be read. Sources that fetch the parameters remotely start
    // loading them without waiting, and the parameters are empty until they have arrived.
    virtual void prefetchEnsembleParameters() {}

    // Whether any of these addresses is being loaded right now, for sources that load without waiting. A plot
    // asks about the addresses of its own curves, so it can say it is still waiting for data.
    virtual bool isSummaryDataPending( const std::vector<RifEclipseSummaryAddress>& resultAddresses ) const { return false; }

    void setEnsembleId( int ensembleId );
    int  ensembleId() const;
    bool hasEnsembleParameters() const;

    // Color for the curve sets showing the ensemble. Nullopt unless the ensemble gets its color from elsewhere,
    // as an ensemble made from a Sumo data source or an ensemble file set does.
    virtual std::optional<cvf::Color3f> customColor() const;

    // Asks the user for a color and applies it, for ensembles that get their color from elsewhere
    virtual void editCustomColor();

    // Refreshes the editors and notifies the objects showing the ensemble after its custom color changed
    void onCustomColorChanged();

    std::vector<RigEnsembleParameter> variationSortedEnsembleParameters( bool excludeNoVariation = false ) const;
    std::vector<std::pair<RigEnsembleParameter, double>> correlationSortedEnsembleParameters( const RifEclipseSummaryAddress& address ) const;
    std::vector<std::pair<RigEnsembleParameter, double>> correlationSortedEnsembleParameters( const RifEclipseSummaryAddress& address,
                                                                                              time_t selectedTimeStep ) const;
    std::vector<std::pair<RigEnsembleParameter, double>> parameterCorrelations( const RifEclipseSummaryAddress&  address,
                                                                                time_t                           selectedTimeStep,
                                                                                const std::vector<QString>&      selectedParameters = {},
                                                                                const std::set<RimSummaryCase*>& selectedCases = {} ) const;

    std::vector<std::pair<RigEnsembleParameter, double>>
        parameterCorrelationsAllTimeSteps( const RifEclipseSummaryAddress& address, const std::vector<QString>& selectedParameters = {} ) const;

    RigEnsembleParameter ensembleParameter( const QString& paramName ) const;
    void                 calculateEnsembleParametersIntersectionHash();

    void loadDataAndUpdate();

    static bool validateEnsembleCases( const std::vector<RimSummaryCase*> cases );
    bool        operator<( const RimSummaryEnsemble& rhs ) const;

    RiaDefines::EclipseUnitSystem unitSystem() const;

    void onCalculationUpdated();
    void onSummaryVectorsChanged();

    // Notify the objects showing the ensemble that the data has changed, see dataChanged
    void notifyDataChanged();
    void notifyDataChangedZoomAll();

    RiaSummaryAddressAnalyzer* addressAnalyzer();

    void                      computeMinMax( const RifEclipseSummaryAddress& address );
    void                      setMinMax( const RifEclipseSummaryAddress& address, double min, double max );
    std::pair<double, double> minMax( const RifEclipseSummaryAddress& address );

    virtual void cleanupBeforeDelete();

    bool includeInAutoReload() const;

protected:
    virtual void onLoadDataAndUpdate();

    // Add a case without notifying the delta ensembles depending on this ensemble. Used when the caller is itself the
    // owner of the dependency update, as is the case when a delta ensemble rebuilds its derived cases.
    void addCaseWithoutDependencyUpdate( RimSummaryCase* summaryCase );

    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    void buildMetaData();
    void appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const override;

    bool isAutoNameChecked() const;

    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void initAfterRead() override;
    void buildChildNodes();

private:
    caf::PdmFieldHandle* userDescriptionField() override;
    void                 defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName = "" ) override;
    std::vector<caf::PdmUiTreeViewItemTag> treeItemTags() override;

    QString nameAndItemCount() const;
    void    updateIcon();

    void onCaseNameChanged( const SignalEmitter* emitter );

    void clearChildNodes();

    QString ensembleDescription() const;

protected:
    caf::PdmChildArrayField<RimSummaryCase*> m_cases;
    caf::PdmField<QString>                   m_name;
    caf::PdmField<bool>                      m_includeInAutoReload;

private:
    caf::PdmField<QString>           m_nameTemplateString;
    caf::PdmField<bool>              m_autoName;
    caf::PdmField<bool>              m_useKey1;
    caf::PdmField<bool>              m_useKey2;
    caf::PdmProxyValueField<QString> m_ensembleDescription;

    caf::PdmField<caf::AppEnum<RiaDefines::EnsembleGroupingMode>> m_groupingMode;

    caf::PdmProxyValueField<QString>                 m_nameAndItemCount;
    caf::PdmField<bool>                              m_isEnsemble;
    caf::PdmChildField<RimSummaryAddressCollection*> m_dataVectorFolders;

    caf::PdmChildField<RimSummaryEnsembleParameterCollection*> m_ensembleParameters;

    caf::PdmField<int> m_ensembleId;

    mutable std::vector<RigEnsembleParameter>  m_cachedSortedEnsembleParameters;
    std::unique_ptr<RiaSummaryAddressAnalyzer> m_analyzer;

    std::map<RifEclipseSummaryAddress, std::pair<double, double>> m_minMaxValues;
};
