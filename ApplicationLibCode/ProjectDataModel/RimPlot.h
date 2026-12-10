/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2019-     Equinor ASA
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

#include "RiaReportDataProducer.h"
#include "RimPlotWindow.h"

#include "RiuPlotAxis.h"

#include "cafAppEnum.h"
#include "cafPdmChildArrayField.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"

#include <QObject>
#include <QPointer>

#include <any>

class QPaintDevice;
class QWheelEvent;
class RiuPlotWidget;
class RiuPlotCurve;
class RiuPlotItem;
class RimPlotCurve;

//==================================================================================================
///
///
//==================================================================================================
class RimPlot : public QObject, public RimPlotWindow, public RiaReportDataProducer
{
    Q_OBJECT;
    CAF_PDM_HEADER_INIT;

public:
    enum RowOrColSpan
    {
        UNLIMITED = -1,
        ONE       = 1,
        TWO       = 2,
        THREE     = 3,
        FOUR      = 4,
        FIVE      = 5,
        SIX       = 6
    };
    using RowOrColSpanEnum = caf::AppEnum<RowOrColSpan>;

public:
    RimPlot();
    ~RimPlot() override;

    QWidget*     createPlotWidget( QWidget* parent = nullptr );
    RowOrColSpan rowSpan() const;
    RowOrColSpan colSpan() const;
    void         setRowSpan( RowOrColSpan rowSpan );
    void         setColSpan( RowOrColSpan colSpan );
    void         removeFromDockAreaAndCollection();
    void         updateAfterInsertingIntoMultiPlot();

    // Pure virtual interface methods
    virtual void setAutoScaleXEnabled( bool enabled ) = 0;
    virtual void setAutoScaleYEnabled( bool enabled ) = 0;
    virtual void updateAxes()                         = 0;

    virtual void updateLegend() = 0;

    virtual void reattachAllCurves() = 0;
    virtual void detachAllCurves()   = 0;

    void onChildDeleted( caf::PdmChildArrayFieldHandle* childArray, std::vector<caf::PdmObjectHandle*>& referringObjects ) override;

    template <typename PlotWindowType = RimPlotWindow>
    bool isSubPlot() const
    {
        auto parentPlotWindow = firstAncestorOfType<PlotWindowType>();
        return parentPlotWindow != nullptr;
    }

    virtual RiuPlotWidget* plotWidget() = 0;

    virtual void updatePlotWidgetFromAxisRanges();
    virtual void updateAxisRangesFromPlotWidget();

    virtual void handleDroppedObjects( const std::vector<caf::PdmObjectHandle*>& objects );

    virtual std::vector<RimPlotCurve*> visibleCurvesForLegend();
    virtual bool                       isCurveHighlightSupported() const;

    virtual std::any valueForKey( std::string key ) const;

    virtual void zoomAllForMultiPlot();

    // The closest containing window owning the selection of its sub plots (e.g. a report), or nullptr. When a plot in such a window is
    // clicked, the current selection is kept if it is part of that window, otherwise the window is selected.
    RimViewWindow* selectionRootOnClick() const;
    // Returns false if the plot has no selection root object, and the default selection behavior should be used
    bool selectRootObjectOnClick();

protected:
    virtual RiuPlotWidget* doCreatePlotViewWidget( QWidget* parent ) = 0;

    QWidget* createViewWidget( QWidget* parent = nullptr ) override;

    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;

    void updateFonts() override;
    void doRenderWindowContent( QPaintDevice* paintDevice ) override;

    virtual void handleKeyPressEvent( QKeyEvent* event );
    virtual void handleWheelEvent( QWheelEvent* event );

private slots:
    virtual void onAxisSelected( RiuPlotAxis axis, bool toggle );
    virtual void onPlotItemSelected( std::shared_ptr<RiuPlotItem> selectedItem, bool toggleItem, int sampleIndex );
    void         onPlotSelected( bool toggle );
    void         onViewerDestroyed();
    void         onKeyPressEvent( QKeyEvent* event );
    void         onWheelEvent( QWheelEvent* event );

protected:
    caf::PdmField<RowOrColSpanEnum> m_rowSpan;
    caf::PdmField<RowOrColSpanEnum> m_colSpan;
};
