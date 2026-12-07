/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RimWellEventTimeline.h"

#include "RiaLogging.h"

#include "RimKeywordEvent.h"
#include "RimWellEvent.h"
#include "RimWellEventControl.h"
#include "RimWellEventInsertDate.h"
#include "RimWellEventKeyword.h"
#include "RimWellEventPerf.h"
#include "RimWellEventRawText.h"
#include "RimWellEventSegment.h"
#include "RimWellEventSegmentSpec.h"
#include "RimWellEventState.h"
#include "RimWellEventType.h"
#include "RimWellEventValve.h"
#include "RimWellEventWellSpec.h"

#include "RimPerforationCollection.h"
#include "RimPerforationInterval.h"
#include "RimProject.h"
#include "RimSegmentCollection.h"
#include "RimSegmentInterval.h"
#include "RimTools.h"
#include "RimValveTemplate.h"
#include "RimValveTemplateCollection.h"
#include "RimWellPath.h"
#include "RimWellPathAicdParameters.h"
#include "RimWellPathCollection.h"
#include "RimWellPathValve.h"

#include "Riu3DMainWindowTools.h"

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObjectScriptingCapability.h"
#include "cafPdmUiTreeOrdering.h"
#include "cafPdmUiTreeSelectionEditor.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

CAF_PDM_SOURCE_INIT( RimWellEventTimeline, "WellEventTimeline" );

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventTimeline::RimWellEventTimeline()
{
    CAF_PDM_InitScriptableObject( "Well Event Timeline", "", "", "WellEventTimeline" );

    CAF_PDM_InitScriptableFieldNoDefault( &m_events, "Events", "Events" );

    CAF_PDM_InitFieldNoDefault( &m_sortBy, "SortBy", "Sort By" );
    CAF_PDM_InitField( &m_sortDescending, "SortDescending", false, "Descending" );

    CAF_PDM_InitFieldNoDefault( &m_wellPathFilter, "WellPathFilter", "Wells" );
    m_wellPathFilter.uiCapability()->setUiEditorTypeName( caf::PdmUiTreeSelectionEditor::uiEditorTypeName() );
    m_wellPathFilter.uiCapability()->setUiLabelPosition( caf::PdmUiItemInfo::LabelPosition::TOP );

    CAF_PDM_InitFieldNoDefault( &m_eventTypeFilter, "EventTypeFilter", "Event Types" );
    m_eventTypeFilter.uiCapability()->setUiEditorTypeName( caf::PdmUiTreeSelectionEditor::uiEditorTypeName() );
    m_eventTypeFilter.uiCapability()->setUiLabelPosition( caf::PdmUiItemInfo::LabelPosition::TOP );

    CAF_PDM_InitField( &m_filterByStartDate, "FilterByStartDate", false, "Filter by Start Date" );
    CAF_PDM_InitField( &m_startDateFilter, "StartDateFilter", QDateTime::currentDateTime(), "Start Date" );

    CAF_PDM_InitField( &m_filterByEndDate, "FilterByEndDate", false, "Filter by End Date" );
    CAF_PDM_InitField( &m_endDateFilter, "EndDateFilter", QDateTime::currentDateTime(), "End Date" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventTimeline::~RimWellEventTimeline()
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellEvent*> RimWellEventTimeline::events() const
{
    return m_events.childrenByType();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<QDateTime> RimWellEventTimeline::getAllEventDates() const
{
    std::set<QDateTime> uniqueDates;

    for ( const auto& event : m_events )
    {
        if ( event && event->eventDate().isValid() )
        {
            uniqueDates.insert( event->eventDate() );
        }
    }

    return std::vector<QDateTime>( uniqueDates.begin(), uniqueDates.end() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellEvent*> RimWellEventTimeline::getEventsAtDate( const QDateTime& date ) const
{
    std::vector<RimWellEvent*> result;

    for ( auto& event : m_events )
    {
        if ( event && event->eventDate() == date )
        {
            result.push_back( event );
        }
    }

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellEvent*> RimWellEventTimeline::getEventsByType( RimWellEvent::EventType type ) const
{
    std::vector<RimWellEvent*> result;

    for ( auto& event : m_events )
    {
        if ( event && event->eventType() == type )
        {
            result.push_back( event );
        }
    }

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellEvent*> RimWellEventTimeline::getEventsUpToDate( const QDateTime& date ) const
{
    std::vector<RimWellEvent*> result;

    for ( auto& event : m_events )
    {
        if ( event && event->eventDate().isValid() && event->eventDate() <= date )
        {
            result.push_back( event );
        }
    }

    // Sort by date
    std::stable_sort( result.begin(),
                      result.end(),
                      []( const RimWellEvent* a, const RimWellEvent* b ) { return a->eventDate() < b->eventDate(); } );

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellPath*> RimWellEventTimeline::getWellPathsWithEvents() const
{
    std::set<RimWellPath*> uniqueWellPaths;

    for ( auto& event : m_events )
    {
        if ( event && event->wellPath() )
        {
            uniqueWellPaths.insert( event->wellPath() );
        }
    }

    return std::vector<RimWellPath*>( uniqueWellPaths.begin(), uniqueWellPaths.end() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellPath*> RimWellEventTimeline::getWellPathsWithEventsUpToDate( const QDateTime& date ) const
{
    std::set<RimWellPath*> uniqueWellPaths;

    for ( auto& event : m_events )
    {
        if ( event && event->wellPath() && event->eventDate().isValid() && event->eventDate() <= date )
        {
            uniqueWellPaths.insert( event->wellPath() );
        }
    }

    return std::vector<RimWellPath*>( uniqueWellPaths.begin(), uniqueWellPaths.end() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QDateTime RimWellEventTimeline::lastAppliedTimestamp() const
{
    return m_lastAppliedTimestamp;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellEvent*> RimWellEventTimeline::queryEvents( const EventQuery& query ) const
{
    auto keywordName = []( const RimWellEvent* event ) -> QString
    {
        if ( auto keywordEvent = dynamic_cast<const RimWellEventKeyword*>( event ) ) return keywordEvent->keywordName().toUpper();
        if ( auto scheduleKeywordEvent = dynamic_cast<const RimKeywordEvent*>( event ) )
            return scheduleKeywordEvent->keywordName().toUpper();
        return {};
    };

    auto matchesType = [&]( const RimWellEvent* event )
    {
        if ( query.eventTypes.empty() && query.keywords.empty() ) return true;
        if ( query.eventTypes.contains( event->eventType() ) ) return true;
        if ( query.keywords.empty() ) return false;

        const QString keyword = keywordName( event );
        return !keyword.isEmpty() && query.keywords.contains( keyword );
    };

    std::vector<RimWellEvent*> result;
    for ( auto& event : m_events )
    {
        if ( !event || !event->eventDate().isValid() ) continue;

        const QDateTime date = event->eventDate();
        if ( query.startDate.isValid() && date < query.startDate ) continue;
        if ( query.endDate.isValid() && date > query.endDate ) continue;
        if ( !query.wellPaths.empty() && !query.wellPaths.contains( event->wellPath() ) ) continue;
        if ( !matchesType( event ) ) continue;

        result.push_back( event );
    }

    std::stable_sort( result.begin(),
                      result.end(),
                      []( const RimWellEvent* a, const RimWellEvent* b ) { return a->eventDate() < b->eventDate(); } );

    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventPerf* RimWellEventTimeline::addPerforationEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventPerf();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventValve* RimWellEventTimeline::addValveEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventValve();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventSegment* RimWellEventTimeline::addSegmentEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventSegment();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventState* RimWellEventTimeline::addStateEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventState();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventType* RimWellEventTimeline::addTypeEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventType();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventWellSpec* RimWellEventTimeline::addWellSpecEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventWellSpec();
    event->setWellPath( wellPath );
    event->setEventDate( date );

    if ( wellPath && wellPath->completionSettings() )
    {
        auto* settings = wellPath->completionSettings();
        event->setBaselineData( { settings->groupName(), settings->allowWellCrossFlow(), settings->referenceDepth(), settings->wellType() } );
    }

    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventSegmentSpec* RimWellEventTimeline::addSegmentSpecEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventSegmentSpec();
    event->setWellPath( wellPath );
    event->setEventDate( date );

    if ( wellPath && wellPath->segmentCollection() )
    {
        const auto data = wellPath->segmentCollection()->segmentSpecData();
        event->setBaselineData( data );
        event->setSegmentSpecData( data );
    }

    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventControl* RimWellEventTimeline::addControlEvent( RimWellPath* wellPath, const QDateTime& date )
{
    auto* event = new RimWellEventControl();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventKeyword* RimWellEventTimeline::addWellKeywordEvent( RimWellPath* wellPath, const QDateTime& date, const QString& keywordName )
{
    auto* event = new RimWellEventKeyword();
    event->setWellPath( wellPath );
    event->setEventDate( date );
    event->setKeywordName( keywordName );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimKeywordEvent* RimWellEventTimeline::addKeywordEvent( const QDateTime& date, const QString& keywordName )
{
    auto* event = new RimKeywordEvent();
    // Note: wellPath is NOT set for schedule-level keyword events
    event->setEventDate( date );
    event->setKeywordName( keywordName );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventRawText* RimWellEventTimeline::addRawTextEvent( const QDateTime& date )
{
    auto* event = new RimWellEventRawText();
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RimWellEventInsertDate* RimWellEventTimeline::addInsertDateEvent( const QDateTime& date )
{
    auto* event = new RimWellEventInsertDate();
    event->setEventDate( date );
    m_events.push_back( event );
    updateEditorsAfterEventChange();
    return event;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::addEvent( RimWellEvent* event )
{
    if ( event )
    {
        m_events.push_back( event );
        updateEditorsAfterEventChange();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::removeEvent( RimWellEvent* event )
{
    m_events.removeChild( event );
    delete event;
    updateEditorsAfterEventChange();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::clearAllEvents()
{
    m_events.deleteChildren();
    updateEditorsAfterEventChange();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::updateEditorsAfterEventChange()
{
    updateConnectedEditors();

    if ( auto* wellPathCollection = firstAncestorOrThisOfType<RimWellPathCollection>() )
    {
        wellPathCollection->updateConnectedEditors();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
size_t RimWellEventTimeline::eventCount() const
{
    return m_events.size();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<void, QString> RimWellEventTimeline::applyEventsUpToDate( const QDateTime& date )
{
    // Get events up to the specified date (already sorted by date)
    std::vector<RimWellEvent*> eventsToApply = getEventsUpToDate( date );

    if ( eventsToApply.empty() )
    {
        m_lastAppliedTimestamp = date;
        return {}; // Nothing to apply is not an error
    }

    // Get the well path collection from the parent hierarchy
    auto* wellPathCollection = firstAncestorOrThisOfType<RimWellPathCollection>();
    if ( !wellPathCollection )
    {
        return std::unexpected( QString( "The event timeline has no well path collection." ) );
    }

    bool        anyEventApplied = false;
    QStringList failures;

    // Apply each event based on its type
    for ( RimWellEvent* event : eventsToApply )
    {
        auto result = applyEvent( wellPathCollection, event );
        if ( !result )
        {
            RiaLogging::warning( result.error().toStdString() );
            failures.push_back( result.error() );
        }
        else if ( result.value() )
        {
            anyEventApplied = true;
        }
    }

    // Update views if any events were applied
    if ( anyEventApplied )
    {
        wellPathCollection->updateAllRequiredEditors();
        RimProject::current()->scheduleCreateDisplayModelAndRedrawAllViews();
    }

    // Events that are not applicable (e.g. production data keywords) are valid input and are not failures.
    if ( !failures.isEmpty() )
    {
        return std::unexpected( failures.join( "\n" ) );
    }

    // Store the timestamp for later use in schedule generation, only when all events were handled
    m_lastAppliedTimestamp = date;
    return {};
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<bool, QString> RimWellEventTimeline::applyEvent( RimWellPathCollection* wellPathCollection, RimWellEvent* event )
{
    // Only events that modify well state need a well path. Others, such as schedule-level keywords, are not applicable.
    switch ( event->eventType() )
    {
        case RimWellEvent::EventType::PERF:
        case RimWellEvent::EventType::VALVE:
        case RimWellEvent::EventType::SEGMENT:
        case RimWellEvent::EventType::WELLSPEC:
            break;
        default:
            return false;
    }

    const QString date     = event->eventDate().date().toString( Qt::ISODate );
    const QString typeText = caf::AppEnum<RimWellEvent::EventType>::text( event->eventType() );

    // Find the well path by name
    RimWellPath* wellPath = wellPathCollection->wellPathByName( event->wellName() );
    if ( !wellPath )
    {
        if ( event->wellName().isEmpty() )
        {
            return std::unexpected( QString( "%1 event at %2 has no well path." ).arg( typeText, date ) );
        }
        return std::unexpected( QString( "Well path '%1' not found for %2 event at %3." ).arg( event->wellName(), typeText, date ) );
    }

    auto toResult = [&]( bool applied ) -> std::expected<bool, QString>
    {
        if ( !applied )
            return std::unexpected( QString( "Unable to apply %1 event at %2 for well '%3'." ).arg( typeText, date, event->wellName() ) );
        return true;
    };

    auto unexpectedType = [&]() -> std::expected<bool, QString>
    {
        return std::unexpected( QString( "Internal error: %1 event at %2 has an unexpected object type." ).arg( typeText, date ) );
    };

    {
        switch ( event->eventType() )
        {
            case RimWellEvent::EventType::PERF:
            {
                if ( auto* perfEvent = dynamic_cast<RimWellEventPerf*>( event ) )
                {
                    return toResult( applyPerfEvent( *perfEvent, *wellPath ) );
                }
                return unexpectedType();
            }
            case RimWellEvent::EventType::SEGMENT:
            {
                if ( auto* segmentEvent = dynamic_cast<RimWellEventSegment*>( event ) )
                {
                    return toResult( applySegmentEvent( *segmentEvent, *wellPath ) );
                }
                return unexpectedType();
            }
            case RimWellEvent::EventType::VALVE:
            {
                if ( auto* valveEvent = dynamic_cast<RimWellEventValve*>( event ) )
                {
                    return toResult( applyValveEvent( *valveEvent, *wellPath ) );
                }
                return unexpectedType();
            }
            case RimWellEvent::EventType::WELLSPEC:
            {
                if ( auto* wellSpecEvent = dynamic_cast<RimWellEventWellSpec*>( event ) )
                {
                    return toResult( applyWellSpecEvent( *wellSpecEvent, *wellPath ) );
                }
                return unexpectedType();
            }
            case RimWellEvent::EventType::SEGMENTSPEC:
            {
                if ( auto* segmentSpecEvent = dynamic_cast<RimWellEventSegmentSpec*>( event ) )
                {
                    return applySegmentSpecEvent( *segmentSpecEvent, *wellPath );
                }
                break;
            }
            case RimWellEvent::EventType::WSTATE:
            case RimWellEvent::EventType::WCONTROL:
            case RimWellEvent::EventType::WTYPE:
                // Skip WSTATE and WCONTROL events per requirements
                break;
        }
    }

    return false; // Not applicable
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellEventTimeline::applyWellSpecEvent( const RimWellEventWellSpec& event, RimWellPath& wellPath )
{
    auto* settings = wellPath.completionSettings();
    if ( !settings ) return false;

    const auto data = event.wellSpecData();
    settings->setGroupName( data.groupName );
    settings->setAllowWellCrossFlow( data.allowCrossFlow );
    settings->setReferenceDepth( data.referenceDepth );
    settings->setWellType( data.wellType );
    settings->updateConnectedEditors();
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellEventTimeline::applySegmentSpecEvent( const RimWellEventSegmentSpec& event, RimWellPath& wellPath )
{
    if ( !wellPath.isTopLevelWellPath() ) return false;

    auto* segmentCollection = wellPath.segmentCollection();
    if ( !segmentCollection ) return false;

    segmentCollection->setSegmentSpecData( event.segmentSpecData() );
    segmentCollection->updateConnectedEditors();
    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::migrateLegacyWellSpecPressureDrop()
{
    std::map<RimWellPath*, std::vector<RimWellEventWellSpec*>> wellSpecsByWell;
    std::set<RimWellPath*>                                     wellsWithSegmentSpec;
    for ( auto* event : events() )
    {
        if ( auto* wellSpec = dynamic_cast<RimWellEventWellSpec*>( event ); wellSpec && wellSpec->wellPath() )
        {
            wellSpecsByWell[wellSpec->wellPath()].push_back( wellSpec );
        }
        else if ( event && event->eventType() == RimWellEvent::EventType::SEGMENTSPEC )
        {
            wellsWithSegmentSpec.insert( event->wellPath() );
        }
    }

    for ( auto& [wellPath, wellSpecs] : wellSpecsByWell )
    {
        if ( !wellPath->isTopLevelWellPath() || wellsWithSegmentSpec.contains( wellPath ) || !wellPath->segmentCollection() ) continue;

        // Only project files written between #14958 and #15108 store a pressure drop on WELLSPEC events. Older files
        // have WELLSPEC events without it, and their WELSEGS header uses the segment collection pressure drop.
        const bool hasPressureDrop = std::ranges::any_of( wellSpecs,
                                                          []( const RimWellEventWellSpec* wellSpec )
                                                          { return wellSpec->obsoletePressureDrop().has_value(); } );
        if ( !hasPressureDrop ) continue;

        std::ranges::stable_sort( wellSpecs, {}, []( const RimWellEventWellSpec* wellSpec ) { return wellSpec->eventDate(); } );

        // The WELSEGS header used the pressure drop of the latest WELLSPEC event, otherwise the baseline of the first
        // one. Create SEGMENTSPEC events only where this pressure drop changes, all sharing the first baseline.
        const auto settings   = wellPath->segmentCollection()->segmentSpecData();
        auto       baseline   = settings;
        baseline.pressureDrop = wellSpecs.front()->obsoleteBaselinePressureDrop().value_or( settings.pressureDrop );

        auto previousPressureDrop = baseline.pressureDrop;
        bool needsEvent           = baseline.pressureDrop != settings.pressureDrop;

        for ( auto* wellSpec : wellSpecs )
        {
            const auto pressureDrop = wellSpec->obsoletePressureDrop().value_or( previousPressureDrop );
            if ( pressureDrop != previousPressureDrop || needsEvent )
            {
                auto data         = settings;
                data.pressureDrop = pressureDrop;

                auto* event = new RimWellEventSegmentSpec();
                event->setWellPath( wellPath );
                event->setEventDate( wellSpec->eventDate() );
                event->setSegmentSpecData( data );
                event->setBaselineData( baseline );
                m_events.push_back( event );
                needsEvent = false;
            }
            previousPressureDrop = pressureDrop;
        }
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellEventTimeline::applySegmentEvent( const RimWellEventSegment& event, RimWellPath& wellPath )
{
    auto* segmentCollection = wellPath.segmentCollection();
    if ( !segmentCollection )
    {
        return false;
    }

    RimSegmentInterval* interval = nullptr;
    for ( auto* existingInterval : segmentCollection->intervals() )
    {
        if ( std::abs( existingInterval->startMD() - event.startMD() ) <= 1.0e-6 &&
             std::abs( existingInterval->endMD() - event.endMD() ) <= 1.0e-6 )
        {
            interval = existingInterval;
            interval->setDiameter( event.innerDiameter() );
            interval->setRoughnessFactor( event.roughness() );
            break;
        }
    }
    if ( !interval )
        interval = segmentCollection->createInterval( event.startMD(), event.endMD(), event.innerDiameter(), event.roughness() );

    if ( interval )
    {
        // Set the custom start date based on the event date
        interval->enableCustomStartDate( true );
        interval->setCustomStartDate( event.eventDate().date() );

        // The event defines the complete segmentation of the interval
        interval->setFixedSegmentLength( std::nullopt );
        interval->setMinSegmentLength( std::nullopt );
        interval->setMaxSegmentLength( std::nullopt );
        interval->setMinSegmentLength( event.minSegmentLength() );
        interval->setMaxSegmentLength( event.maxSegmentLength() );
        interval->setFixedSegmentLength( event.fixedSegmentLength() );

        // WELSEGS TOP_LENGTH is the reference MD, which must be the start of the first segment
        double firstSegmentMD = std::numeric_limits<double>::infinity();
        for ( auto* existingInterval : segmentCollection->intervals() )
        {
            firstSegmentMD = std::min( firstSegmentMD, existingInterval->startMD() );
        }
        segmentCollection->setReferenceMDType( RimSegmentCollection::ReferenceMDType::MANUAL_REFERENCE_MD );
        segmentCollection->setManualReferenceMD( firstSegmentMD );

        segmentCollection->updateConnectedEditors();
        return true;
    }

    return false;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellEventTimeline::applyPerfEvent( const RimWellEventPerf& event, RimWellPath& wellPath )
{
    auto* perfCollection = wellPath.perforationIntervalCollection();
    if ( !perfCollection )
    {
        return false;
    }

    // Create a new perforation interval
    auto* perfInterval = new RimPerforationInterval;
    perfInterval->setStartAndEndMD( event.startMD(), event.endMD() );
    perfInterval->setDiameter( event.diameter() );
    perfInterval->setSkinFactor( event.skinFactor() );
    perfInterval->setUnitSystemSpecificDefaults();

    // A non-zero completion number drives COMPLUMP generation downstream.
    if ( event.completionNumber() > 0 )
    {
        perfInterval->setCompletionNumber( event.completionNumber() );
    }

    if ( event.cellFilter() )
    {
        perfInterval->setCellFilter( event.cellFilter() );
    }

    // Set the custom start date based on the event date
    perfInterval->enableCustomStartDate( true );
    perfInterval->setCustomStartDate( event.eventDate().date() );

    perfCollection->appendPerforation( perfInterval );
    perfCollection->updateConnectedEditors();

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool RimWellEventTimeline::applyValveEvent( RimWellEventValve& event, RimWellPath& wellPath )
{
    auto* perfCollection = wellPath.perforationIntervalCollection();
    if ( !perfCollection )
    {
        return false;
    }

    auto findByMeasuredDepth = []( const std::vector<RimPerforationInterval*>& perfs, double valveMD ) -> RimPerforationInterval*
    {
        for ( auto* perf : perfs )
        {
            if ( valveMD >= perf->startMD() && valveMD <= perf->endMD() ) return perf;
        }

        return nullptr;
    };

    // Find a perforation interval that contains this valve's measured depth
    std::vector<RimPerforationInterval*> perfs      = perfCollection->perforationsNoConst();
    double                               valveMD    = event.measuredDepth();
    RimPerforationInterval*              targetPerf = findByMeasuredDepth( perfs, valveMD );

    if ( !targetPerf )
    {
        // No matching perforation found - the valve is skipped. This is not treated as a failure, as valves
        // outside all perforations are accepted input.
        return true;
    }

    // Create a new valve
    auto* valve = new RimWellPathValve;

    targetPerf->addValve( valve );

    // For ICD/AICD valves, the valve range must cover the perforation interval so that
    // valveLocations() returns a non-empty list and the accumulator can validate the valve.
    // For ICV, a single point at the valve MD is sufficient.
    if ( event.valveType() == RimWellEventValve::ValveType::ICV )
    {
        valve->setMeasuredDepthAndCount( valveMD, 0, 1 );
    }
    else
    {
        double perfRange = targetPerf->endMD() - targetPerf->startMD();
        valve->setMeasuredDepthAndCount( targetPerf->startMD(), perfRange, 1 );
    }

    // Set the custom start date based on the event date
    valve->enableCustomStartDate( true );
    valve->setCustomStartDate( event.eventDate().date() );

    auto convertToValveType = []( RimWellEventValve::ValveType valveType )
    {
        switch ( valveType )
        {
            case RimWellEventValve::ValveType::ICD:
                return RiaDefines::WellPathComponentType::ICD;
            case RimWellEventValve::ValveType::AICD:
                return RiaDefines::WellPathComponentType::AICD;
            case RimWellEventValve::ValveType::ICV:
            default:
                return RiaDefines::WellPathComponentType::ICV;
        }
    };

    // Map the event valve type to the RiaDefines type and find a matching template
    RiaDefines::WellPathComponentType valveComponentType = convertToValveType( event.valveType() );

    // Reuse the template assigned to the event; otherwise create one from the event's specific
    // parameters and assign it back to the event so the UI shows the template in use
    RimValveTemplate* tmpl = event.valveTemplate();
    if ( !tmpl )
    {
        if ( RimProject* project = RimProject::current() )
        {
            auto collections = project->allValveTemplateCollections();
            if ( !collections.empty() )
            {
                tmpl = new RimValveTemplate;
                tmpl->setType( valveComponentType );

                tmpl->setFlowCoefficient( event.flowCoefficient() );
                double orifice_mm = 2000.0 * std::sqrt( event.area() / cvf::PI_D );
                tmpl->setOrificeDiameter( orifice_mm );

                if ( valveComponentType == RiaDefines::WellPathComponentType::AICD )
                {
                    tmpl->setAicdParameter( AICD_STRENGTH, event.aicdStrength() );
                    tmpl->setAicdParameter( AICD_DENSITY_CALIB_FLUID, event.aicdDensityCalibFluid() );
                    tmpl->setAicdParameter( AICD_VISCOSITY_CALIB_FLUID, event.aicdViscosityCalibFluid() );
                    tmpl->setAicdParameter( AICD_VOL_FLOW_EXP, event.aicdVolFlowExp() );
                    tmpl->setAicdParameter( AICD_VISOSITY_FUNC_EXP, event.aicdViscFuncExp() );
                }

                tmpl->setUserLabel( QString( "Event Valve %1" ).arg( event.measuredDepth() ) );
                collections.front()->addItem( tmpl );
                event.setValveTemplate( tmpl );
                event.updateConnectedEditors();
            }
        }
    }

    if ( tmpl )
    {
        valve->setValveTemplate( tmpl );
    }

    targetPerf->updateConnectedEditors();

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RimWellEvent*> RimWellEventTimeline::filteredAndSortedEventsForUi() const
{
    std::vector<RimWellEvent*> filteredEvents;

    std::set<RimWellPath*> wellPathFilter( m_wellPathFilter.begin(), m_wellPathFilter.end() );

    std::set<RimWellEvent::EventType> eventTypeFilter;
    for ( const auto& eventType : m_eventTypeFilter() )
    {
        eventTypeFilter.insert( eventType.value() );
    }

    for ( auto* event : events() )
    {
        // Events without a well (schedule-level keywords) are hidden when a well filter is active
        if ( !wellPathFilter.empty() && !wellPathFilter.contains( event->wellPath() ) ) continue;
        if ( !eventTypeFilter.empty() && !eventTypeFilter.contains( event->eventType() ) ) continue;
        if ( m_filterByStartDate() && event->eventDate() < m_startDateFilter() ) continue;
        if ( m_filterByEndDate() && event->eventDate() > m_endDateFilter() ) continue;

        filteredEvents.push_back( event );
    }

    auto compareEvents = [this]( const RimWellEvent* a, const RimWellEvent* b )
    {
        switch ( m_sortBy() )
        {
            case SortMode::WELL:
                if ( a->wellName() != b->wellName() ) return a->wellName() < b->wellName();
                break;
            case SortMode::TYPE:
                if ( a->eventType() != b->eventType() ) return a->eventType() < b->eventType();
                break;
            case SortMode::DATE:
            default:
                break;
        }
        return a->eventDate() < b->eventDate();
    };
    std::stable_sort( filteredEvents.begin(), filteredEvents.end(), compareEvents );

    if ( m_sortDescending() )
    {
        std::reverse( filteredEvents.begin(), filteredEvents.end() );
    }

    return filteredEvents;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering )
{
    auto sortGroup = uiOrdering.addNewGroup( "Sorting" );
    sortGroup->add( &m_sortBy );
    sortGroup->add( &m_sortDescending );

    auto filterGroup = uiOrdering.addNewGroup( "Filter" );
    filterGroup->add( &m_wellPathFilter );
    filterGroup->add( &m_eventTypeFilter );
    filterGroup->add( &m_filterByStartDate );
    filterGroup->add( &m_startDateFilter );
    m_startDateFilter.uiCapability()->setUiReadOnly( !m_filterByStartDate() );
    filterGroup->add( &m_filterByEndDate );
    filterGroup->add( &m_endDateFilter );
    m_endDateFilter.uiCapability()->setUiReadOnly( !m_filterByEndDate() );

    uiOrdering.skipRemainingFields();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName )
{
    std::vector<RimWellEvent*> visibleEvents = filteredAndSortedEventsForUi();

    if ( visibleEvents.size() != m_events.size() )
    {
        setUiName( QString( "Event Timeline (%1 of %2 events)" ).arg( visibleEvents.size() ).arg( m_events.size() ) );
    }
    else
    {
        setUiName( QString( "Event Timeline (%1 events)" ).arg( m_events.size() ) );
    }

    for ( auto* event : visibleEvents )
    {
        uiTreeOrdering.add( event );
    }

    uiTreeOrdering.skipRemainingChildren();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RimWellEventTimeline::fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue )
{
    if ( changedField == &m_sortBy || changedField == &m_sortDescending || changedField == &m_wellPathFilter ||
         changedField == &m_eventTypeFilter || changedField == &m_filterByStartDate || changedField == &m_startDateFilter ||
         changedField == &m_filterByEndDate || changedField == &m_endDateFilter )
    {
        updateConnectedEditors();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QList<caf::PdmOptionItemInfo> RimWellEventTimeline::calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions )
{
    QList<caf::PdmOptionItemInfo> options;

    if ( fieldNeedingOptions == &m_wellPathFilter )
    {
        for ( auto* wellPath : getWellPathsWithEvents() )
        {
            options.push_back( caf::PdmOptionItemInfo( wellPath->name(), wellPath, false ) );
        }
    }
    else if ( fieldNeedingOptions == &m_eventTypeFilter )
    {
        for ( size_t i = 0; i < caf::AppEnum<RimWellEvent::EventType>::size(); i++ )
        {
            options.push_back( caf::PdmOptionItemInfo( caf::AppEnum<RimWellEvent::EventType>::uiTextFromIndex( i ),
                                                       caf::AppEnum<RimWellEvent::EventType>::fromIndex( i ) ) );
        }
    }

    return options;
}

namespace caf
{
template <>
void AppEnum<RimWellEventTimeline::SortMode>::setUp()
{
    addItem( RimWellEventTimeline::SortMode::DATE, "DATE", "Date" );
    addItem( RimWellEventTimeline::SortMode::WELL, "WELL", "Well" );
    addItem( RimWellEventTimeline::SortMode::TYPE, "TYPE", "Type" );
    setDefault( RimWellEventTimeline::SortMode::DATE );
}
} // namespace caf
