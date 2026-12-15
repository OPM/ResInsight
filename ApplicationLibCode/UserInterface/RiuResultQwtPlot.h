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

#pragma once

#include "RiuDockedQwtPlot.h"

#include <QString>
#include <QStringList>
#include <map>
#include <vector>

class RimCase;
class QwtPlotCurve;
class QwtPlotGrid;
class QwtPlotMarker;

namespace cvf
{
class Color3f;
}

//==================================================================================================
//
//
//
//==================================================================================================
class RiuResultQwtPlot : public RiuDockedQwtPlot
{
    Q_OBJECT

public:
    explicit RiuResultQwtPlot( QWidget* parent = nullptr );
    ~RiuResultQwtPlot() override;

    void addCurve( const RimCase*                rimCase,
                   const QString&                curveName,
                   const cvf::Color3f&           curveColor,
                   const std::vector<QDateTime>& dateTimes,
                   const std::vector<double>&    timeHistoryValues );
    // Used when the time steps are not dates. The step labels are shown on the x-axis.
    void addCurve( const RimCase*             rimCase,
                   const QString&             curveName,
                   const cvf::Color3f&        curveColor,
                   const QStringList&         stepLabels,
                   const std::vector<double>& timeHistoryValues );

    void showTimeStep( const QDateTime& dateTime );
    void showTimeStepIndex( const RimCase* rimCase, int timeStepIndex );

    void deleteAllCurves();

protected:
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void  contextMenuEvent( QContextMenuEvent* ) override;
    void  resizeEvent( QResizeEvent* ) override;

private:
    enum class XAxisMode
    {
        DATE,
        STEP_LABELS
    };

    void setDefaults();
    void setXAxisMode( XAxisMode mode );
    void ensureMarker();
    void updateStepLabelAxisScale();

    QString asciiDataForUiSelectedCurves() const;

private slots:
    void slotCurrentPlotDataInTextDialog();

private:
    std::vector<QwtPlotItem*> m_plotItems;
    QwtPlotMarker*            m_timeMarker;
    XAxisMode                 m_xAxisMode;
    QStringList               m_currentStepLabels;
    std::pair<int, int>       m_appliedStepAxis = { -1, -1 }; // last index and step size of the step label axis scale

    std::map<int, QString>                          m_caseNames;
    std::map<int, std::vector<QDateTime>>           m_timeSteps;
    std::map<int, QStringList>                      m_stepLabels;
    std::map<int, std::vector<std::vector<double>>> m_curveData;
    std::map<int, std::vector<QString>>             m_curveNames;
};
