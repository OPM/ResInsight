/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2015-     Statoil ASA
//  Copyright (C) 2015-     Ceetron Solutions AS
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

#include "RiuResultQwtPlot.h"

#include "RiaApplication.h"
#include "RiaCurveDataTools.h"
#include "RiaPreferences.h"
#include "RiaQDateTimeTools.h"

#include "RimCase.h"
#include "RimContextCommandBuilder.h"

#include "RiuQwtPlotCurve.h"
#include "RiuQwtPlotTools.h"
#include "RiuTextDialog.h"

#include "cafCmdFeatureMenuBuilder.h"

#include "cvfColor3.h"

#include "qwt_axis_id.h"
#include "qwt_date_scale_draw.h"
#include "qwt_date_scale_engine.h"
#include "qwt_legend.h"
#include "qwt_plot_curve.h"
#include "qwt_plot_grid.h"
#include "qwt_plot_layout.h"
#include "qwt_plot_marker.h"
#include "qwt_scale_draw.h"
#include "qwt_scale_engine.h"
#include "qwt_text.h"

#include <QContextMenuEvent>
#include <QMenu>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

//--------------------------------------------------------------------------------------------------
/// Shows the label of the time step at integer positions on the axis
//--------------------------------------------------------------------------------------------------
class StepLabelScaleDraw : public QwtScaleDraw
{
public:
    explicit StepLabelScaleDraw( const QStringList& labels )
        : m_labels( labels )
    {
    }

    QwtText label( double value ) const override
    {
        const double index = std::round( value );
        if ( std::abs( value - index ) > 1.0e-6 || index < 0.0 || index >= m_labels.size() ) return QwtText();

        return QwtText( m_labels[static_cast<int>( index )] );
    }

private:
    QStringList m_labels;
};

//--------------------------------------------------------------------------------------------------
/// Geomech step names typically end with a fraction in parentheses, e.g. "Date_2019-10-01 (0.000000)".
/// Remove the fraction if the labels are still unique without it, otherwise write it in a compact form.
//--------------------------------------------------------------------------------------------------
static QStringList shortenedStepLabels( const QStringList& stepLabels )
{
    // Matches a label ending with a number in parentheses, e.g. "Date_2019-10-01 (0.000000)"
    //   ^(.*\S)       group 1: the label text, ending with a non-space character
    //   \s*           optional whitespace between the text and the parenthesis
    //   \(            opening parenthesis
    //   ([-+]?[0-9.]+(?:[eE][-+]?[0-9]+)?)  group 2: the number, with optional sign, decimals and exponent (e.g. 1.5e-3)
    //   \)$           closing parenthesis at the end of the label
    const QRegularExpression regExp( "^(.*\\S)\\s*\\(([-+]?[0-9.]+(?:[eE][-+]?[0-9]+)?)\\)$" );

    QStringList withoutValue;
    QStringList withCompactValue;
    for ( const QString& label : stepLabels )
    {
        const QRegularExpressionMatch match = regExp.match( label );
        if ( !match.hasMatch() )
        {
            withoutValue.push_back( label );
            withCompactValue.push_back( label );
            continue;
        }

        withoutValue.push_back( match.captured( 1 ) );
        withCompactValue.push_back( match.captured( 1 ) + " (" + QString::number( match.captured( 2 ).toDouble(), 'g', 6 ) + ")" );
    }

    if ( QSet<QString>( withoutValue.begin(), withoutValue.end() ).size() == withoutValue.size() ) return withoutValue;
    if ( QSet<QString>( withCompactValue.begin(), withCompactValue.end() ).size() == withCompactValue.size() ) return withCompactValue;

    return stepLabels;
}

//--------------------------------------------------------------------------------------------------
/// Break labels into several lines to make them narrower: "Temperature@Date_2019-10-01 (0)" is shown as
/// "Temperature", "Date_2019-10-01" and "(0)" on separate lines
//--------------------------------------------------------------------------------------------------
static QStringList wrappedStepLabels( const QStringList& stepLabels )
{
    QStringList wrapped;
    for ( QString label : stepLabels )
    {
        label.replace( '@', '\n' );
        label.replace( " (", "\n(" );
        wrapped.push_back( label );
    }

    return wrapped;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuResultQwtPlot::RiuResultQwtPlot( QWidget* parent )
    : RiuDockedQwtPlot( parent )
    , m_timeMarker( nullptr )
    , m_xAxisMode( XAxisMode::DATE )
{
    setAutoFillBackground( true );
    setDefaults();
    setAxisVisible( QwtAxis::XBottom, false );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RiuResultQwtPlot::~RiuResultQwtPlot()
{
    deleteAllCurves();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::addCurve( const RimCase*                rimCase,
                                 const QString&                curveName,
                                 const cvf::Color3f&           curveColor,
                                 const std::vector<QDateTime>& dateTimes,
                                 const std::vector<double>&    timeHistoryValues )
{
    if ( dateTimes.empty() || timeHistoryValues.empty() )
    {
        return;
    }

    setXAxisMode( XAxisMode::DATE );

    auto plotCurve = new RiuQwtPlotCurve( nullptr, "Curve 1" );

    plotCurve->setSamplesFromDatesAndYValues( dateTimes, timeHistoryValues, false );
    plotCurve->setTitle( curveName );

    plotCurve->setPen( QPen( QColor( curveColor.rByte(), curveColor.gByte(), curveColor.bByte() ) ) );

    plotCurve->attach( this );
    m_plotItems.push_back( plotCurve );

    setAxisScale( QwtAxis::XTop, QwtDate::toDouble( dateTimes.front() ), QwtDate::toDouble( dateTimes.back() ) );
    applyFontSizes( false );

    setAxisVisible( QwtAxis::XBottom, true );

    replot();

    int caseId = rimCase->caseId();

    m_caseNames[caseId] = rimCase->caseUserDescription();
    m_curveNames[caseId].push_back( curveName );
    m_curveData[caseId].push_back( timeHistoryValues );
    m_timeSteps[caseId] = dateTimes;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::addCurve( const RimCase*             rimCase,
                                 const QString&             curveName,
                                 const cvf::Color3f&        curveColor,
                                 const QStringList&         stepLabels,
                                 const std::vector<double>& timeHistoryValues )
{
    if ( stepLabels.isEmpty() || timeHistoryValues.empty() )
    {
        return;
    }

    // Keep the number of labels equal to the number of samples. This assumes that frames without result values are
    // missing at the end, as the samples carry no information about which frames were skipped.
    QStringList alignedLabels = stepLabels.mid( 0, static_cast<int>( timeHistoryValues.size() ) );
    while ( alignedLabels.size() < static_cast<int>( timeHistoryValues.size() ) )
    {
        alignedLabels.push_back( QString::number( alignedLabels.size() ) );
    }

    setXAxisMode( XAxisMode::STEP_LABELS );

    // All curves share the x-axis, so curves with other step labels can not be shown together with this one
    const bool hasOtherLabels =
        std::any_of( m_stepLabels.begin(), m_stepLabels.end(), [&]( const auto& entry ) { return entry.second != alignedLabels; } );
    if ( hasOtherLabels ) deleteAllCurves();

    std::vector<double> stepIndices;
    for ( size_t i = 0; i < timeHistoryValues.size(); i++ )
    {
        stepIndices.push_back( static_cast<double>( i ) );
    }

    auto plotCurve = new RiuQwtPlotCurve( nullptr, "Curve 1" );
    plotCurve->setSamples( stepIndices.data(), timeHistoryValues.data(), static_cast<int>( stepIndices.size() ) );
    plotCurve->setTitle( curveName );
    plotCurve->setPen( QPen( QColor( curveColor.rByte(), curveColor.gByte(), curveColor.bByte() ) ) );
    plotCurve->attach( this );
    m_plotItems.push_back( plotCurve );

    m_currentStepLabels = wrappedStepLabels( shortenedStepLabels( alignedLabels ) );
    setAxisScaleDraw( QwtAxis::XBottom, new StepLabelScaleDraw( m_currentStepLabels ) );
    applyFontSizes( false );
    updateStepLabelAxisScale();

    setAxisVisible( QwtAxis::XBottom, true );

    replot();

    int caseId = rimCase->caseId();

    m_caseNames[caseId] = rimCase->caseUserDescription();
    m_curveNames[caseId].push_back( curveName );
    m_curveData[caseId].push_back( timeHistoryValues );
    m_stepLabels[caseId] = alignedLabels;
}

//--------------------------------------------------------------------------------------------------
/// Show only as many step labels as there is room for without overlapping
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::updateStepLabelAxisScale()
{
    if ( m_xAxisMode != XAxisMode::STEP_LABELS || m_currentStepLabels.isEmpty() ) return;

    const QFontMetrics fontMetrics( axisFont( QwtAxis::XBottom ) );
    int                maxLabelWidth = 1;
    for ( const QString& label : m_currentStepLabels )
    {
        for ( const QString& line : label.split( '\n' ) )
        {
            maxLabelWidth = std::max( maxLabelWidth, fontMetrics.horizontalAdvance( line ) );
        }
    }

    const int lastIndex     = static_cast<int>( m_currentStepLabels.size() ) - 1;
    const int labelSpacing  = 20;
    const int plotWidth     = canvas() ? canvas()->width() : width();
    const int maxLabelCount = std::max( 1, plotWidth / ( maxLabelWidth + labelSpacing ) );
    const int stepSize      = std::max( 1, maxLabelCount > 1 ? ( lastIndex + maxLabelCount - 2 ) / ( maxLabelCount - 1 ) : lastIndex + 1 );

    // Re-applying the scale resets any zoom, so only do it when the scale actually changes
    if ( m_appliedStepAxis == std::make_pair( lastIndex, stepSize ) ) return;
    m_appliedStepAxis = { lastIndex, stepSize };

    setAxisScale( QwtAxis::XBottom, 0.0, std::max( 1, lastIndex ), stepSize );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::resizeEvent( QResizeEvent* event )
{
    RiuDockedQwtPlot::resizeEvent( event );

    if ( m_xAxisMode == XAxisMode::STEP_LABELS )
    {
        updateStepLabelAxisScale();
        replot();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::ensureMarker()
{
    if ( m_timeMarker != nullptr ) return;

    m_timeMarker = new QwtPlotMarker();
    QPen pen;
    pen.setStyle( Qt::DashLine );
    m_timeMarker->setLinePen( pen );
    m_timeMarker->setLineStyle( QwtPlotMarker::VLine );
    m_timeMarker->setLabel( QString( "Time Step" ) );
    m_timeMarker->setLabelAlignment( Qt::AlignTop | Qt::AlignRight );
    m_timeMarker->setLabelOrientation( Qt::Vertical );
    m_timeMarker->attach( this );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::setXAxisMode( XAxisMode mode )
{
    if ( mode == m_xAxisMode ) return;

    // Curves using the previous x-axis type can not be shown together with the new ones
    deleteAllCurves();

    // The marker position is in the unit of the previous x-axis
    if ( m_timeMarker )
    {
        m_timeMarker->detach();
        delete m_timeMarker;
        m_timeMarker = nullptr;
    }

    m_xAxisMode = mode;

    if ( mode == XAxisMode::DATE )
    {
        QString dateFormat = RiaPreferences::current()->dateFormat();
        QString timeFormat = RiaPreferences::current()->timeFormat();
        RiuQwtPlotTools::enableDateBasedBottomXAxis( this, dateFormat, timeFormat );
        setAxisAutoScale( QwtAxis::XBottom, true );
    }
    else
    {
        setAxisScaleEngine( QwtAxis::XBottom, new QwtLinearScaleEngine() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::showTimeStepIndex( const RimCase* rimCase, int timeStepIndex )
{
    if ( m_xAxisMode != XAxisMode::STEP_LABELS || timeStepIndex < 0 || !rimCase ) return;

    // The time step index is only meaningful for the case it belongs to
    auto it = m_stepLabels.find( rimCase->caseId() );
    if ( it == m_stepLabels.end() || timeStepIndex >= it->second.size() ) return;

    ensureMarker();
    m_timeMarker->setXValue( timeStepIndex );
    replot();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::showTimeStep( const QDateTime& dateTime )
{
    if ( !dateTime.isValid() || m_xAxisMode != XAxisMode::DATE ) return;

    ensureMarker();
    m_timeMarker->setXValue( QwtDate::toDouble( dateTime ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::deleteAllCurves()
{
    for ( size_t i = 0; i < m_plotItems.size(); i++ )
    {
        m_plotItems[i]->detach();
        delete m_plotItems[i];
    }

    m_plotItems.clear();

    m_caseNames.clear();
    m_curveNames.clear();
    m_curveData.clear();
    m_timeSteps.clear();
    m_stepLabels.clear();
    m_currentStepLabels.clear();
    m_appliedStepAxis = { -1, -1 };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QSize RiuResultQwtPlot::sizeHint() const
{
    return QSize( 100, 100 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QSize RiuResultQwtPlot::minimumSizeHint() const
{
    return QSize( 0, 0 );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::contextMenuEvent( QContextMenuEvent* event )
{
    QMenu                      menu;
    caf::CmdFeatureMenuBuilder menuBuilder;

    menuBuilder << "RicNewGridTimeHistoryCurveFeature";

    const int curveCount = itemList( QwtPlotItem::Rtti_PlotCurve ).count();

    QAction* act = menu.addAction( "Show Plot Data", this, SLOT( slotCurrentPlotDataInTextDialog() ) );
    act->setEnabled( curveCount > 0 );

    menuBuilder.appendToMenu( &menu );

    if ( !menu.actions().empty() )
    {
        menu.exec( event->globalPos() );
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::setDefaults()
{
    RiuQwtPlotTools::setCommonPlotBehaviour( this );

    setAxesCount( QwtAxis::XBottom, 1 );
    setAxesCount( QwtAxis::YLeft, 1 );

    QString dateFormat = RiaPreferences::current()->dateFormat();
    QString timeFormat = RiaPreferences::current()->timeFormat();

    RiuQwtPlotTools::enableDateBasedBottomXAxis( this, dateFormat, timeFormat );

    setAxisMaxMinor( QwtAxis::XBottom, 2 );
    setAxisMaxMinor( QwtAxis::YLeft, 3 );

    applyFontSizes( false );

    // The legend will be deleted in the destructor of the plot or when
    // another legend is inserted.
    QwtLegend* legend = new QwtLegend( this );
    insertLegend( legend, BottomLegend );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString RiuResultQwtPlot::asciiDataForUiSelectedCurves() const
{
    QString out;

    for ( std::pair<int, QString> caseIdAndName : m_caseNames )
    {
        int caseId = caseIdAndName.first;
        out += "Case: " + caseIdAndName.second;
        out += "\n";

        const bool usesStepLabels = m_xAxisMode == XAxisMode::STEP_LABELS;
        const auto stepCount = usesStepLabels ? static_cast<size_t>( m_stepLabels.at( caseId ).size() ) : m_timeSteps.at( caseId ).size();

        for ( size_t i = 0; i < stepCount; i++ ) // time steps & data points
        {
            if ( i == 0 )
            {
                out += usesStepLabels ? "Time step" : "Date and time";
                for ( QString curveName : m_curveNames.at( caseId ) )
                {
                    out += "\t" + curveName;
                }
            }
            out += "\n";

            QString dateString =
                usesStepLabels ? m_stepLabels.at( caseId )[static_cast<int>( i )]
                               : RiaQDateTimeTools::toStringUsingApplicationLocale( m_timeSteps.at( caseId )[i], "yyyy-MM-dd hh:mm:ss " );

            out += dateString;

            for ( size_t j = 0; j < m_curveData.at( caseId ).size(); j++ ) // curves
            {
                out += "\t" + QString::number( m_curveData.at( caseId )[j][i], 'g', 6 );
            }
        }
        out += "\n\n";
    }

    return out;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RiuResultQwtPlot::slotCurrentPlotDataInTextDialog()
{
    QString outTxt = asciiDataForUiSelectedCurves();

    RiuTextDialog* textDialog = new RiuTextDialog( this );
    textDialog->setMinimumSize( 400, 600 );
    textDialog->setWindowTitle( "Result Plot Data" );
    textDialog->setText( outTxt );
    textDialog->show();
}
