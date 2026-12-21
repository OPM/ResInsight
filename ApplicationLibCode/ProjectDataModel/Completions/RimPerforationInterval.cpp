/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2011-     Statoil ASA
//  Copyright (C) 2013-     Ceetron Solutions AS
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

#include "RimPerforationInterval.h"

#include "RiaColorTables.h"
#include "RiaEclipseUnitTools.h"
#include "RiaQDateTimeTools.h"

#include "RigCaseCellResultsData.h"
#include "Well/RigWellPath.h"

#include "RimCellFilter.h"
#include "RimDataFilterCollection.h"
#include "RimEclipseCase.h"
#include "RimPerforationCollection.h"
#include "RimProject.h"
#include "RimReservoirGridEnsemble.h"
#include "RimWellLogTrack.h"
#include "RimWellPath.h"
#include "RimWellPathValve.h"

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"
#include "cafPdmUiDateEditor.h"
#include "cafPdmUiDoubleSliderEditor.h"

CAF_PDM_SOURCE_INIT( RimPerforationInterval, "Perforation" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimPerforationInterval::RimPerforationInterval()
{
    CAF_PDM_InitScriptableObject( "Perforation", ":/PerforationInterval16x16.png" );

    CAF_PDM_InitScriptableField( &m_startMD, "StartMeasuredDepth", 0.0, "Start MD" );
    CAF_PDM_InitScriptableField( &m_endMD, "EndMeasuredDepth", 0.0, "End MD" );
    CAF_PDM_InitScriptableField( &m_diameter, "Diameter", 0.216, "Diameter" );
    CAF_PDM_InitScriptableField( &m_skinFactor, "SkinFactor", 0.0, "Skin Factor" );
    CAF_PDM_InitScriptableField( &m_completionNumber, "CompletionNumber", 0, "Completion Number" );

    CAF_PDM_InitField( &m_startOfHistory_OBSOLETE, "StartOfHistory", true, "All Timesteps" );
    m_startOfHistory_OBSOLETE.xmlCapability()->setIOWritable( false );

    CAF_PDM_InitField( &m_useCustomStartDate, "UseCustomStartDate", false, "Custom Start Date" );
    CAF_PDM_InitField( &m_startDate, "StartDate", QDateTime::currentDateTime(), "Start Date" );
    m_startDate.uiCapability()->setAttribute( caf::PdmUiDateEditor::Keys::DATE_FORMAT, "dd MMM yyyy" );

    CAF_PDM_InitField( &m_useCustomEndDate, "UseCustomEndDate", false, "Custom End Date" );
    CAF_PDM_InitField( &m_endDate, "EndDate", QDateTime::currentDateTime(), "End Date" );
    m_endDate.uiCapability()->setAttribute( caf::PdmUiDateEditor::Keys::DATE_FORMAT, "dd MMM yyyy" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_valves, "Valves", "Valves" );

    // Non-scriptable: a scriptable PdmPtrField surfaces in Python as an opaque address string.
    // Keeping the field non-scriptable makes the generator emit a `cell_filter()` accessor that
    // resolves to a CellFilter object (same pattern as `valve.template()`). The setter goes
    // through RimcPerforationInterval_addFilter ("AddFilter").
    CAF_PDM_InitFieldNoDefault( &m_cellFilter, "CellFilter", "Cell Filter" );
    CAF_PDM_InitField( &m_showOnlyFilteredParts, "ShowOnlyFilteredParts", false, "Show Only Filtered Parts" );
    m_showOnlyFilteredParts.uiCapability()->setUiToolTip(
        "When the selected cell filter is enabled, show only the parts of the perforation in active cells accepted by\n"
        "the cell filter, as in the completion export. Parts in inactive cells and outside the grid are hidden. The\n"
        "filter is evaluated on the case and time step shown in the view." );

    nameField()->uiCapability()->setUiReadOnly( true );

    m_startMD.uiCapability()->setUiEditorTypeName( caf::PdmUiDoubleSliderEditor::uiEditorTypeName() );
    m_endMD.uiCapability()->setUiEditorTypeName( caf::PdmUiDoubleSliderEditor::uiEditorTypeName() );

    setDeletable( true );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimPerforationInterval::~RimPerforationInterval()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setStartAndEndMD( double startMD, double endMD )
{
    m_startMD = startMD;
    m_endMD   = endMD;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::enableCustomStartDate( bool enable )
{
    m_useCustomStartDate = enable;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setCustomStartDate( const QDate& date )
{
    if ( date.isValid() )
    {
        m_startDate = RiaQDateTimeTools::createDateTime( date );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setCustomEndDate( const QDate& date )
{
    if ( date.isValid() )
    {
        m_endDate = RiaQDateTimeTools::createDateTime( date );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setDiameter( double diameter )
{
    m_diameter = diameter;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setSkinFactor( double skinFactor )
{
    m_skinFactor = skinFactor;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RimPerforationInterval::diameter( RiaDefines::EclipseUnitSystem unitSystem ) const
{
    auto wellPath = firstAncestorOrThisOfTypeAsserted<RimWellPath>();
    if ( unitSystem == RiaDefines::EclipseUnitSystem::UNITS_METRIC && wellPath->unitSystem() == RiaDefines::EclipseUnitSystem::UNITS_FIELD )
    {
        return RiaEclipseUnitTools::feetToMeter( m_diameter() );
    }
    else if ( unitSystem == RiaDefines::EclipseUnitSystem::UNITS_FIELD && wellPath->unitSystem() == RiaDefines::EclipseUnitSystem::UNITS_METRIC )
    {
        return RiaEclipseUnitTools::meterToFeet( m_diameter() );
    }

    return m_diameter();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RimPerforationInterval::skinFactor() const
{
    return m_skinFactor();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setCompletionNumber( int number )
{
    m_completionNumber = number;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
int RimPerforationInterval::completionNumber() const
{
    return m_completionNumber();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimPerforationInterval::isActiveOnDate( const QDateTime& date ) const
{
    if ( m_useCustomStartDate() && date < m_startDate() ) return false;

    if ( m_useCustomEndDate() && date > m_endDate() ) return false;

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::BoundingBox RimPerforationInterval::boundingBoxInDomainCoords() const
{
    cvf::BoundingBox bb;

    auto wellPath = firstAncestorOrThisOfTypeAsserted<RimWellPath>();

    RigWellPath* rigWellPath = wellPath->wellPathGeometry();
    if ( rigWellPath )
    {
        bb.add( rigWellPath->interpolatedPointAlongWellPath( startMD() ) );
        bb.add( rigWellPath->interpolatedPointAlongWellPath( endMD() ) );
    }

    return bb;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setUnitSystemSpecificDefaults()
{
    auto wellPath = firstAncestorOrThisOfType<RimWellPath>();
    if ( wellPath )
    {
        if ( wellPath->unitSystem() == RiaDefines::EclipseUnitSystem::UNITS_METRIC )
        {
            m_diameter = 0.216;
        }
        else if ( wellPath->unitSystem() == RiaDefines::EclipseUnitSystem::UNITS_FIELD )
        {
            m_diameter = 0.709;
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::addValve( RimWellPathValve* valve )
{
    m_valves.push_back( valve );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellPathValve*> RimPerforationInterval::valves() const
{
    std::vector<RimWellPathValve*> allValves;
    for ( RimWellPathValve* valve : m_valves() )
    {
        allValves.push_back( valve );
    }
    return allValves;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimCellFilter* RimPerforationInterval::cellFilter() const
{
    return m_cellFilter();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setCellFilter( RimCellFilter* filter )
{
    m_cellFilter = filter;

    if ( m_showOnlyFilteredParts() )
    {
        // "Show Only Filtered Parts" has no meaning without a filter
        if ( !filter ) setShowOnlyFilteredParts( false );

        if ( auto* project = RimProject::current() ) project->scheduleCreateDisplayModelAndRedrawAllViews();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimPerforationInterval::showOnlyFilteredParts() const
{
    return m_showOnlyFilteredParts();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::markCellFilterDeleted()
{
    m_cellFilterDeleted = true;
}

//--------------------------------------------------------------------------------------------------
/// The caller is responsible for recomputing the completions and redrawing the views.
//--------------------------------------------------------------------------------------------------
bool RimPerforationInterval::resetIfCellFilterDeleted()
{
    if ( !m_cellFilterDeleted ) return false;

    m_cellFilterDeleted = false;

    // A new filter may have been assigned after the deletion
    if ( m_cellFilter() ) return false;

    // "Show Only Filtered Parts" has no meaning without a filter
    if ( m_showOnlyFilteredParts() ) setShowOnlyFilteredParts( false );
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimPerforationInterval::resetAllWithDeletedCellFilter()
{
    auto* project = RimProject::current();
    if ( !project ) return false;

    bool anyReset               = false;
    bool needsCompletionsReload = false;
    for ( auto* wellPath : project->allWellPaths() )
    {
        for ( auto* perforation : wellPath->descendantsIncludingThisOfType<RimPerforationInterval>() )
        {
            if ( !perforation->resetIfCellFilterDeleted() ) continue;

            anyReset = true;
            if ( perforation->isChecked() ) needsCompletionsReload = true;
        }
    }

    if ( needsCompletionsReload )
    {
        // Also redraws all views
        project->reloadCompletionTypeResultsInAllViews();
    }
    else if ( anyReset )
    {
        project->scheduleCreateDisplayModelAndRedrawAllViews();
    }

    return anyReset;
}

//--------------------------------------------------------------------------------------------------
/// A filter may be applied in views of any case, so all views are redrawn.
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::updateAfterDataFiltersChanged( const RimDataFilterCollection* collection )
{
    auto* project = RimProject::current();
    if ( !project ) return;

    // A deleted filter clears the reference to it, but marks the perforation. The completions computed
    // using the filter are recomputed, and "Show Only Filtered Parts" is reset.
    resetAllWithDeletedCellFilter();

    bool needsRedraw = false;
    for ( auto* wellPath : project->allWellPaths() )
    {
        for ( auto* perforation : wellPath->descendantsIncludingThisOfType<RimPerforationInterval>() )
        {
            auto* filter = perforation->cellFilter();
            if ( filter && perforation->showOnlyFilteredParts() && filter->firstAncestorOfType<RimDataFilterCollection>() == collection )
            {
                needsRedraw = true;
            }
        }
    }

    if ( needsRedraw ) project->scheduleCreateDisplayModelAndRedrawAllViews();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::updateAfterDataFilterChanged( const RimCellFilter* filter )
{
    auto* project = RimProject::current();
    if ( !project || !filter ) return;

    for ( auto* wellPath : project->allWellPaths() )
    {
        for ( auto* perforation : wellPath->descendantsIncludingThisOfType<RimPerforationInterval>() )
        {
            if ( perforation->isChecked() && perforation->cellFilter() == filter )
            {
                project->reloadCompletionTypeResultsInAllViews();
                return;
            }
        }
    }
}

//--------------------------------------------------------------------------------------------------
/// Sets the value only. The caller is responsible for redrawing the views.
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::setShowOnlyFilteredParts( bool show )
{
    m_showOnlyFilteredParts = show;
    updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::updateAllReferringTracks()
{
    std::vector<RimWellLogTrack*> wellLogTracks = objectsWithReferringPtrFieldsOfType<RimWellLogTrack>();
    for ( RimWellLogTrack* track : wellLogTracks )
    {
        track->loadDataAndUpdate();
    }
    updateConnectedEditors();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimPerforationInterval::isEnabled() const
{
    auto perforationCollection = firstAncestorOrThisOfTypeAsserted<RimPerforationCollection>();
    return perforationCollection->isChecked() && isChecked();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiaDefines::WellPathComponentType RimPerforationInterval::componentType() const
{
    return RiaDefines::WellPathComponentType::PERFORATION_INTERVAL;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimPerforationInterval::componentLabel() const
{
    return QString( "Perforation Interval\n%1" ).arg( name() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RimPerforationInterval::componentTypeLabel() const
{
    return "Perforations";
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
cvf::Color3f RimPerforationInterval::defaultComponentColor() const
{
    return RiaColorTables::wellPathComponentColors()[componentType()];
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RimPerforationInterval::startMD() const
{
    return m_startMD();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
double RimPerforationInterval::endMD() const
{
    return m_endMD();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::applyOffset( double offsetMD )
{
    m_startMD = m_startMD + offsetMD;
    m_endMD   = m_endMD + offsetMD;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == &m_showOnlyFilteredParts )
    {
        if ( auto* project = RimProject::current() ) project->scheduleCreateDisplayModelAndRedrawAllViews();
        return;
    }

    if ( changedField == &m_cellFilter && !m_cellFilter() )
    {
        // "Show Only Filtered Parts" has no meaning without a filter
        m_showOnlyFilteredParts = false;
    }

    if ( changedField == &m_startMD || changedField == &m_endMD )
    {
        for ( RimWellPathValve* valve : m_valves() )
        {
            valve->perforationIntervalUpdated();
        }
    }

    updateAllReferringTracks();

    RimProject* proj = RimProject::current();
    proj->reloadCompletionTypeResultsInAllViews();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName /*= ""*/ )
{
    setName( QString( "%1 - %2" ).arg( m_startMD() ).arg( m_endMD() ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    {
        auto wellPath = firstAncestorOrThisOfType<RimWellPath>();
        if ( wellPath )
        {
            if ( wellPath->unitSystem() == RiaDefines::EclipseUnitSystem::UNITS_METRIC )
            {
                m_startMD.uiCapability()->setUiName( "Start MD [m]" );
                m_endMD.uiCapability()->setUiName( "End MD [m]" );
                m_diameter.uiCapability()->setUiName( "Diameter [m]" );
            }
            else if ( wellPath->unitSystem() == RiaDefines::EclipseUnitSystem::UNITS_FIELD )
            {
                m_startMD.uiCapability()->setUiName( "Start MD [ft]" );
                m_endMD.uiCapability()->setUiName( "End MD [ft]" );
                m_diameter.uiCapability()->setUiName( "Diameter [ft]" );
            }

            for ( auto* field : { &m_startMD, &m_endMD } )
            {
                field->uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::MINIMUM,
                                                     static_cast<double>( wellPath->uniqueStartMD() ) );
                field->uiCapability()->setAttribute( caf::PdmUiDoubleSliderEditor::Keys::MAXIMUM,
                                                     static_cast<double>( wellPath->uniqueEndMD() ) );
            }
        }
    }

    uiOrdering.add( &m_startMD );
    uiOrdering.add( &m_endMD );
    uiOrdering.add( &m_diameter );
    uiOrdering.add( &m_skinFactor );
    uiOrdering.add( &m_completionNumber );

    auto filterGrp = uiOrdering.addNewGroup( "Cell Filter" );
    filterGrp->add( &m_cellFilter );
    filterGrp->add( &m_showOnlyFilteredParts );
    m_showOnlyFilteredParts.uiCapability()->setUiReadOnly( !m_cellFilter() );

    auto dateGrp = uiOrdering.addNewGroup( "Date Settings" );
    dateGrp->setCollapsedByDefault();
    dateGrp->add( &m_useCustomStartDate );
    dateGrp->add( &m_startDate );
    m_startDate.uiCapability()->setUiReadOnly( !m_useCustomStartDate );
    dateGrp->add( &m_useCustomEndDate );
    dateGrp->add( &m_endDate );
    m_endDate.uiCapability()->setUiReadOnly( !m_useCustomEndDate );

    uiOrdering.skipRemainingFields();
}

//--------------------------------------------------------------------------------------------------
/// Populate the "Cell Filter" dropdown with case-level and grid ensemble data filters. View-owned filters
/// (under RimGridView's RimCellFilterCollection) are excluded — completion export operates on a
/// case, not a view, so per-view filters are not applicable here.
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimPerforationInterval::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;

    if ( fieldNeedingOptions == &m_cellFilter )
    {
        options.push_back( caf::PdmOptionItemInfo( "None", static_cast<RimCellFilter*>( nullptr ) ) );

        if ( auto* project = RimProject::current() )
        {
            std::vector<std::pair<RimEclipseCase*, std::vector<RimCellFilter*>>> filtersByCase;
            for ( RimCase* rimCase : project->allGridCases() )
            {
                auto* eclipseCase = dynamic_cast<RimEclipseCase*>( rimCase );
                if ( !eclipseCase ) continue;

                RimDataFilterCollection* dataFilters = eclipseCase->dataFilterCollection();
                if ( !dataFilters ) continue;

                std::vector<RimCellFilter*> caseFilters;
                for ( RimCellFilter* filter : dataFilters->filters() )
                {
                    if ( filter ) caseFilters.push_back( filter );
                }
                if ( !caseFilters.empty() ) filtersByCase.emplace_back( eclipseCase, caseFilters );
            }

            const bool prefixWithCaseName = filtersByCase.size() > 1;
            for ( const auto& [eclipseCase, caseFilters] : filtersByCase )
            {
                for ( RimCellFilter* filter : caseFilters )
                {
                    QString label = prefixWithCaseName ? QString( "%1 : %2" ).arg( eclipseCase->caseUserDescription(), filter->name() )
                                                       : filter->name();
                    options.push_back( caf::PdmOptionItemInfo( label, filter ) );
                }
            }

            for ( auto* gridEnsemble : project->descendantsOfType<RimReservoirGridEnsemble>() )
            {
                RimDataFilterCollection* dataFilters = gridEnsemble->dataFilterCollection();
                if ( !dataFilters ) continue;

                for ( RimCellFilter* filter : dataFilters->filters() )
                {
                    if ( !filter ) continue;
                    options.push_back( caf::PdmOptionItemInfo( QString( "%1 : %2" ).arg( gridEnsemble->name(), filter->name() ), filter ) );
                }
            }
        }
    }

    return options;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimPerforationInterval::initAfterRead()
{
    if ( !m_startOfHistory_OBSOLETE )
    {
        m_useCustomStartDate = true;
    }
}
