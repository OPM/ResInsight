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

#include "RicScheduleDataGenerator.h"

#include "ReservoirDataModel/CompletionsMsw/RigMswTableData.h"

#include "RicWellPathExportCompletionDataFeatureImpl.h"
#include "RicWellPathExportMswTableData.h"

#include "RigCompletionData.h"

#include "RiaLogging.h"

#include "RifEventKeywordFormatter.h"

#include "ProjectDataModel/Jobs/RimKeywordFactory.h"
#include "RimEclipseCase.h"
#include "RimKeywordEvent.h"
#include "RimWellEvent.h"
#include "RimWellEventRawText.h"
#include "RimWellEventSegmentSpec.h"
#include "RimWellEventTimeline.h"
#include "RimWellEventWellSpec.h"
#include "RimWellPath.h"
#include "RimWellPathCompletionSettings.h"
#include "RimWellPathTieIn.h"

#include "opm/input/eclipse/Deck/DeckKeyword.hpp"
#include "opm/input/eclipse/Deck/DeckRecord.hpp"

#include <QLocale>
#include <QProcessEnvironment>
#include <QStringList>

#include <algorithm>
#include <limits>
#include <map>
#include <set>

namespace
{
QString missingGridWarning( const QString& keywords, const QString& wellName )
{
    return QString( "No grid case: %1 skipped for well '%2'" ).arg( keywords, wellName );
}

bool shouldEmitKeyword( const Opm::DeckKeyword& keyword )
{
    return keyword.size() > 0 || keyword.isDataKeyword() || RifEventKeywordFormatter::isRecordlessKeyword( keyword );
}

QString exportNameForWell( const RimWellPath& well )
{
    return well.completionSettings() ? well.completionSettings()->wellNameForExport() : well.name();
}

// Export name of the well of an event
QString eventExportName( const RimWellEvent& event )
{
    const RimWellPath* eventWell = event.wellPath();
    return eventWell ? exportNameForWell( *eventWell ) : event.wellName();
}

// Wells in a multilateral group share one export name, so an event on any member applies to the whole group.
bool eventBelongsToWell( const RimWellEvent& event, const RimWellPath& well )
{
    if ( event.wellName() == well.name() ) return true;

    const RimWellPath* eventWell = event.wellPath();
    return eventWell && exportNameForWell( *eventWell ) == exportNameForWell( well );
}

// Settings of a dated spec event type in effect for a well at a date: the latest event at or before the date, otherwise
// the baseline captured by the first event. Returns nullopt when the well has no events of the type.
template <typename EventT, auto currentData>
auto specDataAtDate( const RimWellEventTimeline& timeline, const RimWellPath& well, const QDateTime& date, RimWellEvent::EventType eventType )
    -> std::optional<decltype( std::declval<EventT>().baselineData() )>
{
    const EventT* firstEvent  = nullptr;
    const EventT* latestEvent = nullptr;
    for ( auto* event : timeline.events() )
    {
        if ( event->eventType() != eventType || !eventBelongsToWell( *event, well ) ) continue;

        auto* specEvent = dynamic_cast<EventT*>( event );
        if ( !specEvent ) continue;
        if ( !firstEvent || specEvent->eventDate() < firstEvent->eventDate() ) firstEvent = specEvent;
        if ( specEvent->eventDate() <= date && ( !latestEvent || specEvent->eventDate() >= latestEvent->eventDate() ) )
        {
            latestEvent = specEvent;
        }
    }

    if ( latestEvent ) return ( latestEvent->*currentData )();
    if ( firstEvent ) return firstEvent->baselineData();
    return std::nullopt;
}

std::optional<RimWellSpecData> wellSpecDataAtDate( const RimWellEventTimeline& timeline, const RimWellPath& well, const QDateTime& date )
{
    return specDataAtDate<RimWellEventWellSpec, &RimWellEventWellSpec::wellSpecData>( timeline, well, date, RimWellEvent::EventType::WELLSPEC );
}

// True when the well has SEGMENT or PERFORATION events at or before the date. These events write WELSPECS and define the
// segments and connections referenced by WELSEGS/COMPSEGS.
bool hasSegmentOrPerforationEventsAtDate( const RimWellEventTimeline& timeline, const RimWellPath& well, const QDateTime& date )
{
    return std::ranges::any_of( timeline.events(),
                                [&]( const RimWellEvent* event )
                                {
                                    return ( event->eventType() == RimWellEvent::EventType::SEGMENT ||
                                             event->eventType() == RimWellEvent::EventType::PERF ) &&
                                           event->eventDate() <= date && eventBelongsToWell( *event, well );
                                } );
}

std::optional<RimSegmentSpecData> segmentSpecDataAtDate( const RimWellEventTimeline& timeline, const RimWellPath& well, const QDateTime& date )
{
    return specDataAtDate<RimWellEventSegmentSpec, &RimWellEventSegmentSpec::segmentSpecData>( timeline,
                                                                                               well,
                                                                                               date,
                                                                                               RimWellEvent::EventType::SEGMENTSPEC );
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// A WELSEGS / COMPSEGS block of one well. The export well name places the well's event comments above its block.
//--------------------------------------------------------------------------------------------------
struct RicScheduleDataGenerator::WellKeywordBlock
{
    QString          wellName;
    Opm::DeckKeyword keyword;
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<QString, QString> RicScheduleDataGenerator::generateSchedule( const RimWellEventTimeline&         timeline,
                                                                            RimEclipseCase*                     eclipseCase,
                                                                            const std::vector<RimWellPath*>&    wellPaths,
                                                                            const std::vector<QDateTime>&       dates,
                                                                            const std::set<const RimWellPath*>& mswWells,
                                                                            bool                                firstDateAsComment,
                                                                            bool                                alignColumns )
{
    QString result;

    // Header
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
#ifdef Q_OS_WIN
    QString userName = environment.value( "USERNAME" );
    if ( userName.isEmpty() ) userName = environment.value( "USER", "unknown" );
#else
    QString userName = environment.value( "USER" );
    if ( userName.isEmpty() ) userName = environment.value( "USERNAME", "unknown" );
#endif

    result += "-- Generated by ResInsight\n";
    result += QString( "-- Timestamp: %1\n" ).arg( QDateTime::currentDateTimeUtc().toString( Qt::ISODateWithMs ) );
    result += QString( "-- User: %1\n" ).arg( userName );
    result += "-- Schedule data based on well events\n";
    result += "--\n";

    std::set<QString> warnings;
    QString           body;

    // The incoming well list is ordered by pointer (it originates from a std::set), which makes the
    // per-well keyword records appear in a non-deterministic order. Sort once by the deck export
    // name so every per-well keyword (WELSPECS, COMPDAT, COMPLUMP, WELSEGS/COMPSEGS, WSEGVALV/
    // WSEGAICD, well control) is emitted in a stable, well-name-sorted order.
    auto exportName = []( const RimWellPath* well ) -> QString
    { return well && well->completionSettings() ? well->completionSettings()->wellNameForExport() : QString(); };

    std::vector<RimWellPath*> sortedWellPaths = wellPaths;
    std::stable_sort( sortedWellPaths.begin(),
                      sortedWellPaths.end(),
                      [&exportName]( const RimWellPath* a, const RimWellPath* b )
                      { return QString::compare( exportName( a ), exportName( b ) ) < 0; } );

    std::optional<QDateTime> restartDate;
    for ( const auto* event : timeline.events() )
    {
        if ( event->eventType() != RimWellEvent::EventType::SCHEDULE_KEYWORD ) continue;
        const auto* keywordEvent = dynamic_cast<const RimKeywordEvent*>( event );
        if ( keywordEvent && keywordEvent->keywordName().compare( "RESTART", Qt::CaseInsensitive ) == 0 )
        {
            restartDate = event->eventDate();
            break;
        }
    }

    // Segment layout (WELSEGS + COMPSEGS) last written per export well name, used to detect when a
    // valve-only date changes the segment structure and the segments must be redefined.
    std::map<QString, QString> emittedSegmentLayouts;

    // Generate section for each date. The first retained date may be emitted as a comment instead
    // of a DATES keyword when firstDateAsComment is set. A RESTART marker truncates earlier dates,
    // including dates that only carry an insert-date event.
    bool isFirstDate = true;
    for ( const auto& date : dates )
    {
        if ( restartDate.has_value() && date < *restartDate ) continue;

        auto dateSection = generateDateSection( timeline,
                                                eclipseCase,
                                                sortedWellPaths,
                                                date,
                                                mswWells,
                                                emittedSegmentLayouts,
                                                warnings,
                                                isFirstDate && firstDateAsComment,
                                                alignColumns );
        if ( !dateSection ) return std::unexpected( dateSection.error() );
        body += *dateSection;
        isFirstDate = false;
    }

    for ( const auto& warning : warnings )
    {
        RiaLogging::warning( ( "Schedule generation: " + warning ).toStdString() );
        result += QString( "-- WARNING: %1\n" ).arg( warning );
    }
    if ( !warnings.empty() ) result += "--\n";

    return result + body;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<QDateTime> RicScheduleDataGenerator::collectAllDates( const RimWellEventTimeline&      timeline,
                                                                  const std::vector<RimWellPath*>& wellPaths )
{
    std::set<QDateTime> uniqueDates;

    for ( const auto* well : wellPaths )
    {
        if ( well )
        {
            auto dates = timeline.getAllEventDates();
            for ( const auto& date : dates )
            {
                uniqueDates.insert( date );
            }
        }
    }

    return std::vector<QDateTime>( uniqueDates.begin(), uniqueDates.end() );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<QString, QString> RicScheduleDataGenerator::generateScheduleForTimeline( const RimWellEventTimeline&         timeline,
                                                                                       RimEclipseCase*                     eclipseCase,
                                                                                       const std::set<const RimWellPath*>& mswWells,
                                                                                       bool firstDateAsComment,
                                                                                       bool alignColumns )
{
    // The last applied timestamp (from RimWellEventTimeline::applyEventsUpToDate) limits the
    // schedule to the events that have been materialized.
    const QDateTime lastTimestamp = timeline.lastAppliedTimestamp();

    std::vector<QDateTime>    dates;
    std::vector<RimWellPath*> wellPathsWithEvents;

    if ( lastTimestamp.isValid() )
    {
        dates = timeline.getAllEventDates();
        std::erase_if( dates, [&lastTimestamp]( const QDateTime& date ) { return date > lastTimestamp; } );

        wellPathsWithEvents = timeline.getWellPathsWithEventsUpToDate( lastTimestamp );

        // Insert-date events only force a DATES keyword (e.g. to trigger a summary report), so
        // they are deliberately not filtered by the last applied timestamp.
        std::set<QDateTime> mergedDates( dates.begin(), dates.end() );
        for ( const auto* event : timeline.getEventsByType( RimWellEvent::EventType::INSERT_DATE ) )
        {
            if ( event->eventDate().isValid() ) mergedDates.insert( event->eventDate() );
        }
        dates.assign( mergedDates.begin(), mergedDates.end() );
    }
    else
    {
        // No timestamp set - include all events and wells
        dates               = timeline.getAllEventDates();
        wellPathsWithEvents = timeline.getWellPathsWithEvents();
    }

    if ( dates.empty() )
    {
        return std::unexpected( QString( "No events found in timeline" ) );
    }

    return generateSchedule( timeline, eclipseCase, wellPathsWithEvents, dates, mswWells, firstDateAsComment, alignColumns );
}

//--------------------------------------------------------------------------------------------------
/// Append the records of `kw` into the entry for `name`, creating that entry from a copy of `kw`
/// on first encounter so the accumulated DeckKeyword is bound to the right ParserKeyword.
//--------------------------------------------------------------------------------------------------
void RicScheduleDataGenerator::mergeKeyword( std::map<QString, Opm::DeckKeyword>& acc, const QString& name, Opm::DeckKeyword kw )
{
    if ( !shouldEmitKeyword( kw ) ) return;

    auto it = acc.find( name );
    if ( it == acc.end() )
    {
        acc.emplace( name, std::move( kw ) );
        return;
    }
    for ( const auto& rec : kw )
    {
        it->second.addRecord( Opm::DeckRecord( rec ) );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::expected<QString, QString> RicScheduleDataGenerator::generateDateSection( const RimWellEventTimeline&         timeline,
                                                                               RimEclipseCase*                     eclipseCase,
                                                                               const std::vector<RimWellPath*>&    wellPaths,
                                                                               const QDateTime&                    date,
                                                                               const std::set<const RimWellPath*>& mswWells,
                                                                               std::map<QString, QString>&         emittedSegmentLayouts,
                                                                               std::set<QString>&                  warnings,
                                                                               bool                                dateAsComment,
                                                                               bool                                alignColumns )
{
    // Keyword priority order for output
    static const std::vector<QString> keywordOrder = {
        "END",      "WELSPECS", "COMPORD",  "GRUPTREE", "COMPDAT",  "COMPLUMP", "WELSEGS", "WSEGVALV", "WSEGAICD", "COMPSEGS", "WCONHIST",
        "WCONINJH", "WCONPROD", "WCONINJE", "WRFTPLT",  "GCONPROD", "GCONINJE", "GEFAC",   "TUNING",   "RPTSCHED", "RPTRST",
    };

    QString result;

    auto events = timeline.getEventsAtDate( date );

    std::vector<const RimWellEventRawText*> rawTextEvents;
    for ( const auto* event : events )
    {
        if ( event->eventType() != RimWellEvent::EventType::RAW_TEXT ) continue;
        if ( const auto* rawTextEvent = dynamic_cast<const RimWellEventRawText*>( event ) )
        {
            rawTextEvents.push_back( rawTextEvent );
        }
    }
    std::stable_sort( rawTextEvents.begin(),
                      rawTextEvents.end(),
                      []( const RimWellEventRawText* lhs, const RimWellEventRawText* rhs ) { return lhs->priority() < rhs->priority(); } );

    auto appendRawText = [&]( RimWellEventRawText::Placement placement, const QString& anchorKeyword = QString() )
    {
        for ( const auto* rawTextEvent : rawTextEvents )
        {
            if ( rawTextEvent->placement() != placement ) continue;
            if ( !anchorKeyword.isEmpty() && rawTextEvent->anchorKeyword().compare( anchorKeyword, Qt::CaseInsensitive ) != 0 ) continue;

            result += rawTextEvent->text();
            if ( !result.endsWith( '\n' ) ) result += '\n';
            // Match the blank-line separator appendKeywordText() adds after a keyword block.
            result += '\n';
        }
    };

    auto serializeKeyword = [&]( const Opm::DeckKeyword& kw )
    { return alignColumns ? RimKeywordFactory::deckKeywordToAlignedString( kw ) : RimKeywordFactory::deckKeywordToString( kw ); };

    // Comments from insert-date events describe the date itself, and are emitted directly above it.
    for ( const auto* event : events )
    {
        if ( event->eventType() != RimWellEvent::EventType::INSERT_DATE ) continue;
        if ( event->comment().isEmpty() ) continue;

        for ( QString line : event->comment().split( '\n' ) )
        {
            line.remove( '\r' );
            result += line.isEmpty() ? "--\n" : QString( "-- %1\n" ).arg( line );
        }
    }
    // Generate DATES keyword, or a date comment when requested (e.g. for the first date, which
    // equals the simulation start date and is rejected as a DATES entry by some simulators).
    if ( dateAsComment )
    {
        QLocale locale( QLocale::English );
        QString month   = locale.monthName( date.date().month(), QLocale::ShortFormat ).toUpper();
        QString dateStr = QString( "-- Date: %1 %2 %3" ).arg( date.date().day() ).arg( month ).arg( date.date().year() );

        // Mirror the TIME field emitted in DATES keywords (see RimKeywordFactory::datesKeyword): include the
        // time-of-day in the comment only when the timestamp is not at midnight.
        const QTime time = date.time();
        if ( time.isValid() && ( time.hour() != 0 || time.minute() != 0 || time.second() != 0 || time.msec() != 0 ) )
        {
            dateStr += ( time.msec() != 0 ) ? time.toString( " HH:mm:ss.zzz" ) : time.toString( " HH:mm:ss" );
        }
        result += dateStr + "\n";
    }
    else
    {
        result += serializeKeyword( RimKeywordFactory::datesKeyword( date ) ) + "\n";
    }

    appendRawText( RimWellEventRawText::Placement::AFTER_DATE );

    // Records for each keyword name are accumulated across wells, then serialised once below.
    std::map<QString, Opm::DeckKeyword> keywordBlocks;

    // WELSEGS and COMPSEGS cannot be merged across wells: each block carries a per-well header
    // record followed by that well's segment records, so they are kept as separate per-well blocks
    // (keyed by keyword name, preserving well order) and serialised individually.
    std::map<QString, std::vector<WellKeywordBlock>> unmergedBlocks;

    // Wells sharing an export name (multilateral wells) are one well in the deck, so WELSPECS/COMPORD, COMPDAT and
    // the MSW keywords are generated once per export name. Groups keep the export-name order of wellPaths, and
    // top-level wells come first within a group so that a group is represented by its main well.
    std::vector<std::vector<RimWellPath*>> wellGroups;
    {
        std::map<QString, size_t> groupIndex;
        for ( auto* well : wellPaths )
        {
            if ( !well ) continue;

            auto [it, inserted] = groupIndex.try_emplace( exportNameForWell( *well ), wellGroups.size() );
            if ( inserted ) wellGroups.emplace_back();
            wellGroups[it->second].push_back( well );
        }

        for ( auto& group : wellGroups )
        {
            std::stable_partition( group.begin(), group.end(), []( const RimWellPath* w ) { return w->isTopLevelWellPath(); } );
        }
    }

    for ( const auto& group : wellGroups )
    {
        auto mswIt = std::find_if( group.begin(), group.end(), [&mswWells]( const RimWellPath* w ) { return mswWells.contains( w ); } );
        if ( mswIt != group.end() )
        {
            const RimWellPath* mswRoot = ( *mswIt )->topLevelWellPath();
            // Every COMPDAT connection must belong to the tree mapped by COMPSEGS.
            if ( std::any_of( group.begin(), group.end(), [mswRoot]( const RimWellPath* w ) { return w->topLevelWellPath() != mswRoot; } ) )
            {
                return std::unexpected(
                    QString( "Cannot export MSW for well '%1': the shared export name spans independent well trees. "
                             "Connect the well paths as laterals, use distinct export names, or disable MSW export for this group." )
                        .arg( exportNameForWell( **mswIt ) ) );
            }
        }

        for ( auto* well : group )
        {
            if ( auto welspecs = generateWelspecsForWell( timeline, eclipseCase, *well, date, events, warnings ) )
            {
                mergeKeyword( keywordBlocks, "WELSPECS", std::move( *welspecs ) );
                mergeKeyword( keywordBlocks, "COMPORD", RimKeywordFactory::compordKeyword( exportNameForWell( *well ).toStdString() ) );
                break;
            }
        }

        generateCompletionsForWellGroup( eclipseCase, group, date, events, keywordBlocks, warnings );

        // MSW keywords describe the shared well tree, including all its laterals.
        if ( mswIt != group.end() )
        {
            generateMswForWell( timeline,
                                eclipseCase,
                                *( *mswIt )->topLevelWellPath(),
                                date,
                                events,
                                keywordBlocks,
                                unmergedBlocks,
                                emittedSegmentLayouts,
                                warnings );
        }

        for ( auto* well : group )
        {
            generateWellControlForWell( *well, events, keywordBlocks );
        }
    }

    // Schedule-level keyword events (not tied to a specific well)
    for ( auto* event : events )
    {
        if ( event->eventType() != RimWellEvent::EventType::SCHEDULE_KEYWORD ) continue;
        auto* keywordEvent = dynamic_cast<RimKeywordEvent*>( event );
        if ( !keywordEvent || keywordEvent->keywordName().compare( "RESTART", Qt::CaseInsensitive ) == 0 ) continue;
        if ( auto kw = keywordEvent->generateDeckKeyword( "" ) )
        {
            mergeKeyword( keywordBlocks, keywordEvent->keywordName().toUpper(), std::move( *kw ) );
        }
    }

    // wellName is the export name of the well owning a per-well block (WELSEGS / COMPSEGS), and empty for blocks merged
    // across wells
    auto appendEventComments = [&]( const QString& keywordName, const QString& wellName )
    {
        for ( const auto* event : events )
        {
            if ( event->comment().isEmpty() ) continue;

            bool isRelevant = false;
            if ( event->eventType() == RimWellEvent::EventType::PERF )
            {
                isRelevant = keywordName == "COMPDAT";
            }
            else if ( event->eventType() == RimWellEvent::EventType::SEGMENT || event->eventType() == RimWellEvent::EventType::SEGMENTSPEC )
            {
                // Only above the WELSEGS block of the event's own well. A comment is dropped when the event writes
                // no WELSEGS for its well at this date.
                isRelevant = keywordName == "WELSEGS" && !wellName.isEmpty() && eventExportName( *event ) == wellName;
            }
            else if ( event->eventType() == RimWellEvent::EventType::VALVE )
            {
                isRelevant = keywordName == "WSEGVALV" || keywordName == "WSEGAICD";
            }
            else if ( event->eventType() == RimWellEvent::EventType::WELLSPEC )
            {
                isRelevant = keywordName == "WELSPECS";
            }
            else if ( event->eventType() == RimWellEvent::EventType::SCHEDULE_KEYWORD )
            {
                const auto* keywordEvent = dynamic_cast<const RimKeywordEvent*>( event );
                isRelevant               = keywordEvent && keywordEvent->keywordName().compare( keywordName, Qt::CaseInsensitive ) == 0;
            }
            else if ( event->eventType() == RimWellEvent::EventType::RAW_TEXT || event->eventType() == RimWellEvent::EventType::INSERT_DATE )
            {
                continue;
            }
            else
            {
                auto eventKeyword = RifEventKeywordFormatter::buildWellEvent( event, event->wellName() );
                isRelevant = eventKeyword && QString::fromStdString( eventKeyword->name() ).compare( keywordName, Qt::CaseInsensitive ) == 0;
            }

            if ( !isRelevant ) continue;

            for ( QString line : event->comment().split( '\n' ) )
            {
                line.remove( '\r' );
                result += line.isEmpty() ? "--\n" : QString( "-- %1\n" ).arg( line );
            }
        }
    };

    auto appendKeywordText = [&]( const Opm::DeckKeyword& kw, const QString& wellName )
    {
        if ( !shouldEmitKeyword( kw ) ) return;
        appendEventComments( QString::fromStdString( kw.name() ), wellName );
        result += serializeKeyword( kw );
        result += "\n";
    };

    std::set<QString> availableKeywords;
    for ( const auto& [name, keyword] : keywordBlocks )
    {
        availableKeywords.insert( name );
    }
    for ( const auto& [name, blocks] : unmergedBlocks )
    {
        if ( !blocks.empty() ) availableKeywords.insert( name );
    }

    for ( const auto* rawTextEvent : rawTextEvents )
    {
        if ( rawTextEvent->text().isEmpty() )
        {
            return std::unexpected( QString( "Raw text event at %1 has no text" ).arg( date.toString( Qt::ISODate ) ) );
        }

        const bool anchored = rawTextEvent->placement() == RimWellEventRawText::Placement::BEFORE_KEYWORD ||
                              rawTextEvent->placement() == RimWellEventRawText::Placement::AFTER_KEYWORD;
        if ( anchored && rawTextEvent->anchorKeyword().isEmpty() )
        {
            return std::unexpected( QString( "Raw text event at %1 requires an anchor keyword" ).arg( date.toString( Qt::ISODate ) ) );
        }
        if ( !anchored && !rawTextEvent->anchorKeyword().isEmpty() )
        {
            return std::unexpected(
                QString( "Raw text event at %1 has an anchor keyword for a placement that does not use one" ).arg( date.toString( Qt::ISODate ) ) );
        }
        if ( anchored && !availableKeywords.contains( rawTextEvent->anchorKeyword() ) )
        {
            return std::unexpected( QString( "Raw text event at %1 references keyword '%2', which is not emitted on that date" )
                                        .arg( date.toString( Qt::ISODate ), rawTextEvent->anchorKeyword() ) );
        }
    }

    auto appendKeywordBlocks = [&]( const QString& name )
    {
        if ( !availableKeywords.contains( name ) ) return;

        appendRawText( RimWellEventRawText::Placement::BEFORE_KEYWORD, name );
        if ( auto it = keywordBlocks.find( name ); it != keywordBlocks.end() )
        {
            appendKeywordText( it->second, QString() );
        }
        if ( auto it = unmergedBlocks.find( name ); it != unmergedBlocks.end() )
        {
            for ( const auto& block : it->second )
            {
                appendKeywordText( block.keyword, block.wellName );
            }
        }
        appendRawText( RimWellEventRawText::Placement::AFTER_KEYWORD, name );
    };

    // Output keywords in priority order.
    std::set<QString> emitted;
    for ( const auto& name : keywordOrder )
    {
        appendKeywordBlocks( name );
        emitted.insert( name );
    }

    // Output remaining keywords alphabetically, as before.
    for ( const auto& name : availableKeywords )
    {
        if ( emitted.contains( name ) ) continue;
        appendKeywordBlocks( name );
    }

    appendRawText( RimWellEventRawText::Placement::END_OF_DATE );
    return result;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::optional<Opm::DeckKeyword> RicScheduleDataGenerator::generateWelspecsForWell( const RimWellEventTimeline&       timeline,
                                                                                   RimEclipseCase*                   eclipseCase,
                                                                                   RimWellPath&                      well,
                                                                                   const QDateTime&                  date,
                                                                                   const std::vector<RimWellEvent*>& eventsAtDate,
                                                                                   std::set<QString>&                warnings )
{
    bool hasEvents = false;
    for ( auto* event : eventsAtDate )
    {
        if ( ( event->eventType() == RimWellEvent::EventType::PERF || event->eventType() == RimWellEvent::EventType::SEGMENT ||
               event->eventType() == RimWellEvent::EventType::WELLSPEC ) &&
             eventBelongsToWell( *event, well ) )
        {
            hasEvents = true;
            break;
        }
    }

    if ( !hasEvents ) return std::nullopt;

    // The well head location (HEAD_I/HEAD_J) is computed from the grid.
    if ( !eclipseCase )
    {
        warnings.insert( missingGridWarning( "WELSPECS/COMPORD", exportNameForWell( well ) ) );
        return std::nullopt;
    }

    const auto wellSpecData = wellSpecDataAtDate( timeline, well, date );

    std::string wellGroupName = well.completionSettings()->groupNameForExport().toStdString();
    auto welspecsKw = RimKeywordFactory::welspecsKeyword( wellGroupName, eclipseCase, &well, wellSpecData ? &wellSpecData.value() : nullptr );
    if ( welspecsKw.name().empty() ) return std::nullopt;
    return welspecsKw;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicScheduleDataGenerator::generateCompletionsForWellGroup( RimEclipseCase*                      eclipseCase,
                                                                const std::vector<RimWellPath*>&     wellGroup,
                                                                const QDateTime&                     date,
                                                                const std::vector<RimWellEvent*>&    eventsAtDate,
                                                                std::map<QString, Opm::DeckKeyword>& keywordBlocks,
                                                                std::set<QString>&                   warnings )
{
    if ( wellGroup.empty() ) return;

    const RimWellPath& representative = *wellGroup.front();

    bool hasPerfEvents = false;
    for ( auto* event : eventsAtDate )
    {
        if ( event->eventType() == RimWellEvent::EventType::PERF && eventBelongsToWell( *event, representative ) )
        {
            hasPerfEvents = true;
            break;
        }
    }

    if ( !hasPerfEvents ) return;

    if ( !eclipseCase )
    {
        warnings.insert( missingGridWarning( "COMPDAT/COMPLUMP", exportNameForWell( representative ) ) );
        return;
    }

    // A connection must be exported once per well name. Completion data is computed for every distinct well tree
    // in the group (a top-level well includes its laterals) and combined per cell, so connections shared by several
    // well paths get their contributions combined instead of being duplicated or dropped.
    std::vector<RimWellPath*> topLevelWells;
    for ( auto* well : wellGroup )
    {
        auto* topLevel = well->topLevelWellPath();
        if ( std::find( topLevelWells.begin(), topLevelWells.end(), topLevel ) == topLevelWells.end() ) topLevelWells.push_back( topLevel );
    }

    // Completion data feeds both COMPDAT and COMPLUMP (the latter only emits records whose perforation has a
    // completion number assigned). Both keywords merge across wells. completionDataForWellPaths() already orders
    // mainbore connections before each lateral's (see RicWellPathExportCompletionDataFeatureImpl::completionDataForWellPaths()).
    auto compdata = RicWellPathExportCompletionDataFeatureImpl::completionDataForWellPaths( topLevelWells, eclipseCase, date );

    auto wellName = exportNameForWell( representative ).toStdString();

    mergeKeyword( keywordBlocks, "COMPDAT", RimKeywordFactory::compdatKeyword( compdata, wellName ) );
    mergeKeyword( keywordBlocks, "COMPLUMP", RimKeywordFactory::complumpKeyword( compdata, wellName ) );
}

namespace
{
//--------------------------------------------------------------------------------------------------
/// Appends the connections (if any) belonging to `well` ordered by measured depth along the well, then
/// recurses depth-first into its laterals, so each trajectory is completed before the next.
/// Sibling laterals are visited in tie-in measured depth order: RimWellPath::wellPathLaterals() orders
/// siblings by an internal pointer-based multiset and does not guarantee a stable, well-tree-derived
/// order between them.
//--------------------------------------------------------------------------------------------------
void appendCompletionsDepthFirst( const RimWellPath*                                            well,
                                  std::map<const RimWellPath*, std::vector<RigCompletionData>>& completionsByWell,
                                  std::vector<RigCompletionData>&                               sortedCompdata )
{
    auto it = completionsByWell.find( well );
    if ( it != completionsByWell.end() )
    {
        // Connections along the trajectory, ordered by measured depth on this well path
        std::stable_sort( it->second.begin(),
                          it->second.end(),
                          []( const RigCompletionData& lhs, const RigCompletionData& rhs )
                          {
                              if ( lhs.firstOrderingValue() != rhs.firstOrderingValue() )
                                  return lhs.firstOrderingValue() < rhs.firstOrderingValue();
                              if ( lhs.secondOrderingValue() != rhs.secondOrderingValue() )
                                  return lhs.secondOrderingValue() < rhs.secondOrderingValue();

                              // Connections at the same depth, e.g. all cells of a fracture, are ordered by cell
                              return lhs.completionDataGridCell() < rhs.completionDataGridCell();
                          } );

        for ( const auto& completion : it->second )
            sortedCompdata.push_back( completion );
        completionsByWell.erase( it );
    }

    std::vector<RimWellPath*> laterals = well->wellPathLaterals();
    std::stable_sort( laterals.begin(),
                      laterals.end(),
                      []( const RimWellPath* a, const RimWellPath* b )
                      {
                          double mdA = a->wellPathTieIn() ? a->wellPathTieIn()->tieInMeasuredDepth() : 0.0;
                          double mdB = b->wellPathTieIn() ? b->wellPathTieIn()->tieInMeasuredDepth() : 0.0;
                          return mdA < mdB;
                      } );

    for ( auto* lateral : laterals )
        appendCompletionsDepthFirst( lateral, completionsByWell, sortedCompdata );
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicScheduleDataGenerator::sortCompletionsMainBoreFirst( const std::vector<RimWellPath*>& topLevelWells,
                                                             std::vector<RigCompletionData>&  compdata )
{
    auto wellOf = []( const RigCompletionData& completion ) -> const RimWellPath*
    {
        const caf::PdmObject* sourceObject = completion.sourcePdmObject();
        return sourceObject ? sourceObject->firstAncestorOrThisOfType<RimWellPath>() : nullptr;
    };

    // Group connections by well. Connections whose well cannot be determined end up under the nullptr key.
    std::map<const RimWellPath*, std::vector<RigCompletionData>> completionsByWell;
    for ( const auto& completion : compdata )
    {
        completionsByWell[wellOf( completion )].push_back( completion );
    }

    // Visit wells mainbore-first, depth-first: each top-level well, then its laterals in tie-in
    // measured depth order.
    std::vector<RigCompletionData> sortedCompdata;
    sortedCompdata.reserve( compdata.size() );
    for ( auto* topLevel : topLevelWells )
    {
        appendCompletionsDepthFirst( topLevel, completionsByWell, sortedCompdata );
    }

    // Append any remaining connections (unknown well) last, in their original relative order.
    for ( const auto& [well, completions] : completionsByWell )
    {
        for ( const auto& completion : completions )
            sortedCompdata.push_back( completion );
    }

    compdata = std::move( sortedCompdata );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicScheduleDataGenerator::generateMswForWell( const RimWellEventTimeline&                       timeline,
                                                   RimEclipseCase*                                   eclipseCase,
                                                   RimWellPath&                                      wellPath,
                                                   const QDateTime&                                  date,
                                                   const std::vector<RimWellEvent*>&                 eventsAtDate,
                                                   std::map<QString, Opm::DeckKeyword>&              keywordBlocks,
                                                   std::map<QString, std::vector<WellKeywordBlock>>& unmergedBlocks,
                                                   std::map<QString, QString>&                       emittedSegmentLayouts,
                                                   std::set<QString>&                                warnings )
{
    auto* segmentCollection = wellPath.segmentCollection();
    if ( !segmentCollection )
    {
        return;
    }

    // MSW is generated only when there are valve/segment/perforation/segment spec events at this exact date.
    bool hasValveEvents       = false;
    bool hasGeometryEvents    = false; // segment or perforation changes require WELSEGS/COMPSEGS to be redefined
    bool hasSegmentSpecEvents = false; // settings changes redefine WELSEGS/COMPSEGS when they change the output
    for ( auto* event : eventsAtDate )
    {
        if ( !eventBelongsToWell( *event, wellPath ) ) continue;

        if ( event->eventType() == RimWellEvent::EventType::VALVE )
        {
            hasValveEvents = true;
        }
        else if ( event->eventType() == RimWellEvent::EventType::SEGMENT || event->eventType() == RimWellEvent::EventType::PERF )
        {
            hasGeometryEvents = true;
        }
        else if ( event->eventType() == RimWellEvent::EventType::SEGMENTSPEC )
        {
            hasSegmentSpecEvents = true;
        }
    }

    if ( !hasValveEvents && !hasGeometryEvents && !hasSegmentSpecEvents )
    {
        return;
    }

    // A SEGMENTSPEC event before the well has segments or connections must not write WELSEGS/COMPSEGS for a well that
    // is not defined yet. Its settings are used when the segments are written later.
    const bool onlySegmentSpecEvents = !hasValveEvents && !hasGeometryEvents;
    if ( onlySegmentSpecEvents && !hasSegmentOrPerforationEventsAtDate( timeline, wellPath, date ) )
    {
        return;
    }

    if ( !eclipseCase )
    {
        warnings.insert( missingGridWarning( "WELSEGS/COMPSEGS/WSEGVALV/WSEGAICD", exportNameForWell( wellPath ) ) );
        return;
    }

    // The WELSEGS/COMPSEGS settings are SEGMENTSPEC event settings, so they can change over time.
    bool exportAfterMainBore = true;
    auto mswDataResult       = RicWellPathExportMswTableData::extractSingleWellMswData( eclipseCase,
                                                                                  &wellPath,
                                                                                  exportAfterMainBore,
                                                                                  RicWellPathExportMswTableData::CompletionType::ALL,
                                                                                  date,
                                                                                  segmentSpecDataAtDate( timeline, wellPath, date ) );

    if ( !mswDataResult.has_value() ) return;

    const auto& mswData = mswDataResult.value();

    // WELSEGS and COMPSEGS are not merged across wells (see generateDateSection): each well keeps
    // its own block, appended in well order.
    const QString wellName       = exportNameForWell( wellPath );
    auto          appendUnmerged = [&unmergedBlocks, &wellName]( const QString& name, Opm::DeckKeyword kw )
    {
        if ( kw.size() == 0 && !kw.isDataKeyword() ) return;
        unmergedBlocks[name].push_back( { wellName, std::move( kw ) } );
    };

    int  maxSegments = 0;
    int  maxBranches = 0;
    auto welsegsKw   = RimKeywordFactory::welsegsKeyword( mswData, maxSegments, maxBranches );
    auto compsegsKw  = RimKeywordFactory::compsegsKeyword( mswData );

    // Segment and perforation changes always redefine the segments. A valve event usually only updates
    // WSEGVALV/WSEGAICD, but a valve becoming active adds valve segments and remaps connections, so the
    // segments are also redefined when the layout differs from the one last written for this well.
    const QString segmentLayout = RimKeywordFactory::deckKeywordToString( welsegsKw ) + RimKeywordFactory::deckKeywordToString( compsegsKw );
    auto       layoutIt      = emittedSegmentLayouts.find( wellName );
    const bool layoutChanged = layoutIt == emittedSegmentLayouts.end() || layoutIt->second != segmentLayout;

    // A SEGMENTSPEC event that does not change the output does not redefine the segments
    if ( onlySegmentSpecEvents && !layoutChanged ) return;

    if ( hasGeometryEvents || layoutChanged )
    {
        emittedSegmentLayouts[wellName] = segmentLayout;
        appendUnmerged( "WELSEGS", std::move( welsegsKw ) );
        appendUnmerged( "COMPSEGS", std::move( compsegsKw ) );
    }

    auto wsegvalvKw = RimKeywordFactory::wsegvalvKeyword( mswData );
    mergeKeyword( keywordBlocks, "WSEGVALV", std::move( wsegvalvKw ) );

    auto wsegaicdKw = RimKeywordFactory::wsegaicdKeyword( mswData );
    mergeKeyword( keywordBlocks, "WSEGAICD", std::move( wsegaicdKw ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RicScheduleDataGenerator::generateWellControlForWell( const RimWellPath&                   well,
                                                           const std::vector<RimWellEvent*>&    eventsAtDate,
                                                           std::map<QString, Opm::DeckKeyword>& keywordBlocks )
{
    for ( auto* event : eventsAtDate )
    {
        if ( event->wellName() != well.name() ) continue;

        const QString wellName = well.completionSettings() ? well.completionSettings()->wellNameForExport() : well.name();
        auto          kw       = RifEventKeywordFormatter::buildWellEvent( event, wellName );
        if ( !kw ) continue;

        const QString name = QString::fromStdString( kw->name() );
        if ( name.isEmpty() ) continue;
        mergeKeyword( keywordBlocks, name, std::move( *kw ) );
    }
}
