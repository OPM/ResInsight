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

#pragma once

#include "Rim3dPropertiesInterface.h"
#include "RimCheckableNamedObject.h"
#include "RimWellPathComponentInterface.h"

#include "RiaDefines.h"

#include "cafPdmChildArrayField.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmPtrField.h"

#include <QDate>

class RimCellFilter;
class RimDataFilterCollection;
class RimWellPathValve;

//==================================================================================================
///
//==================================================================================================
class RimPerforationInterval : public RimCheckableNamedObject, public Rim3dPropertiesInterface, public RimWellPathComponentInterface
{
    CAF_PDM_HEADER_INIT;

public:
    RimPerforationInterval();
    ~RimPerforationInterval() override;

    void setStartAndEndMD( double startMD, double endMD );

    void enableCustomStartDate( bool enable );
    void setCustomStartDate( const QDate& date );

    void setCustomEndDate( const QDate& date );

    void   setDiameter( double diameter );
    void   setSkinFactor( double skinFactor );
    void   setCompletionNumber( int number );
    double diameter( RiaDefines::EclipseUnitSystem unitSystem ) const;
    double skinFactor() const;
    int    completionNumber() const;

    bool isActiveOnDate( const QDateTime& date ) const;

    cvf::BoundingBox boundingBoxInDomainCoords() const override;

    void setUnitSystemSpecificDefaults();

    void                           addValve( RimWellPathValve* valve );
    std::vector<RimWellPathValve*> valves() const;
    void                           updateAllReferringTracks();

    RimCellFilter* cellFilter() const;
    void           setCellFilter( RimCellFilter* filter );
    bool           showOnlyFilteredParts() const;
    void           setShowOnlyFilteredParts( bool show );

    // Deleting a cell filter clears the reference to it without notifying the perforation. The filter marks the
    // perforations referring to it when deleted. resetIfCellFilterDeleted() returns true if the filter has been
    // deleted since the last call, and resets the settings depending on the filter.
    void markCellFilterDeleted();
    bool resetIfCellFilterDeleted();

    // Resets all perforations of the project whose cell filter has been deleted, and schedules recomputation of the
    // completions and redraw of the views. Call after deleting filters, also when deleting the case owning them.
    // Returns true if any perforation was reset.
    static bool resetAllWithDeletedCellFilter();

    // Updates the perforations after a change to the data filters of a case or a grid ensemble: filters added, removed,
    // combined or deleted. Perforations with a deleted filter are reset, and the views are redrawn if a perforation
    // shows only the parts filtered by the collection.
    static void updateAfterDataFiltersChanged( const RimDataFilterCollection* collection );

    // Recomputes the completion type results and virtual perforation transmissibilities if a perforation uses the
    // changed data filter
    static void updateAfterDataFilterChanged( const RimCellFilter* filter );

    // RimWellPathCompletionInterface overrides
    bool                              isEnabled() const override;
    RiaDefines::WellPathComponentType componentType() const override;
    QString                           componentLabel() const override;
    QString                           componentTypeLabel() const override;
    cvf::Color3f                      defaultComponentColor() const override;
    double                            startMD() const override;
    double                            endMD() const override;
    void                              applyOffset( double offsetMD ) override;

protected:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void defineUiTreeOrdering( caf::PdmUiTreeOrdering& uiTreeOrdering, QString uiConfigName = "" ) override;
    void initAfterRead() override;
    QList<caf::PdmOptionItemInfo> calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions ) override;

private:
    caf::PdmField<double> m_startMD;
    caf::PdmField<double> m_endMD;
    caf::PdmField<double> m_diameter;
    caf::PdmField<double> m_skinFactor;
    caf::PdmField<int>    m_completionNumber;

    caf::PdmField<bool>      m_useCustomStartDate;
    caf::PdmField<QDateTime> m_startDate;

    caf::PdmField<bool>      m_useCustomEndDate;
    caf::PdmField<QDateTime> m_endDate;

    caf::PdmChildArrayField<RimWellPathValve*> m_valves;

    caf::PdmPtrField<RimCellFilter*> m_cellFilter;
    caf::PdmField<bool>              m_showOnlyFilteredParts;
    bool                             m_cellFilterDeleted = false;

    caf::PdmField<bool> m_startOfHistory_OBSOLETE;
};
