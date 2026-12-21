/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026-     Equinor ASA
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

#include "RimModeledWellPath.h"

#include "cafAppEnum.h"
#include "cafPdmField.h"
#include "cafPdmPointer.h"
#include "cafPdmPtrField.h"

#include "cvfObject.h"
#include "cvfVector3.h"

#include <QString>
#include <QTimer>

#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <vector>

class RigEclipseCaseData;
class RigMainGrid;
class RigWellPath;
class RimCellFilter;
class RimDataFilterCollection;
class RimEclipseCase;
class RimPerforationInterval;
class RimReservoirGridEnsemble;
class RimSurface;

//==================================================================================================
/// A modeled well path for a reservoir grid ensemble. The well targets are the default trajectory.
/// For each realization of the ensemble, the targets inside the grid are moved vertically to a
/// fraction of a zone, see realizationGeometry(). The zone is defined by the placement type: a cell filter
/// evaluated on the realization, two surfaces, or one surface and a depth offset. A target is inside the grid
/// when it is inside the bounding box of the main grid, including depth. Targets above or below the grid
/// are not moved, so the default targets in the reservoir must be placed at reservoir depth. A target inside
/// the grid where the vertical line through the target does not hit the zone is not moved either.
//==================================================================================================
class RimWellPathEnsemble : public RimModeledWellPath
{
    CAF_PDM_HEADER_INIT;

public:
    enum class PlacementType
    {
        CELL_FILTER,
        TWO_SURFACES,
        SURFACE_AND_OFFSET
    };

public:
    RimWellPathEnsemble();
    ~RimWellPathEnsemble() override;

    void                      setGridEnsemble( RimReservoirGridEnsemble* gridEnsemble );
    RimReservoirGridEnsemble* gridEnsemble() const;
    void                      setDefaults();

    // Fails if the geometry could not be computed for any realization. Failures for some of the realizations are logged.
    std::expected<void, QString> compute();
    bool                         isComputed() const;

    const RigWellPath* realizationGeometry( const RimEclipseCase* eclipseCase ) const;

    // The reason the default trajectory is used for a realization of the ensemble, or nullopt if the realization
    // geometry is used or the case is not a realization
    std::optional<QString> defaultGeometryReason( const RimEclipseCase* eclipseCase ) const;

protected:
    void updateGeometry( bool fullUpdate ) override;
    void initAfterRead() override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    QList<caf::PdmOptionItemInfo> calculateValueOptions( const caf::PdmFieldHandle* fieldNeedingOptions ) override;

private:
    std::expected<void, QString>                  validateInput() const;
    std::expected<cvf::ref<RigWellPath>, QString> computeGeometryForRealization( const RimEclipseCase* eclipseCase ) const;

    using ZAdjuster = std::function<std::expected<double, QString>( const cvf::Vec3d& point )>;
    std::expected<ZAdjuster, QString> createZAdjuster( const RimEclipseCase* eclipseCase ) const;
    std::expected<void, QString>      loadSurfaces() const;
    std::vector<RimSurface*>          placementSurfaces() const;

    bool                     usesCellFilter() const;
    bool                     isRealization( const RimEclipseCase* eclipseCase ) const;
    bool                     isFilterInEnsemble( RimCellFilter* filter ) const;
    bool                     isSurfaceInProject( RimSurface* surface ) const;
    RimDataFilterCollection* dataFilterCollection() const;

    void storeRealizationGeometry( const RimEclipseCase* eclipseCase, cvf::ref<RigWellPath> geometry, const QString& error = {} ) const;
    void updateVisualizationAfterCompute();
    void connectPlacementSignals();
    void onCellFilterChanged( const caf::SignalEmitter* emitter );
    void onDataFiltersChanged( const caf::SignalEmitter* emitter );
    void onSurfacesDeleted();

    void updatePerforationInterval();
    void includeInPerforationInterval( const RigWellPath& geometry ) const;
    void onPerforationIntervalExtended();
    void scheduleRecompute();
    void clearRealizationGeometries() const;

private:
    caf::PdmPtrField<RimReservoirGridEnsemble*> m_gridEnsemble;
    caf::PdmField<caf::AppEnum<PlacementType>>  m_placementType;
    caf::PdmPtrField<RimCellFilter*>            m_cellFilter;
    caf::PdmPtrField<RimSurface*>               m_topSurface;
    caf::PdmPtrField<RimSurface*>               m_bottomSurface;
    caf::PdmField<double>                       m_depthOffset;
    caf::PdmField<double>                       m_fraction;
    caf::PdmField<int>                          m_timeStep;
    caf::PdmPtrField<RimCellFilter*>            m_perforationFilter;
    caf::PdmPtrField<RimPerforationInterval*>   m_perforationInterval;
    caf::PdmField<bool>                         m_isComputed;

    caf::SignalObserver                      m_surfaceObserver;
    caf::PdmPointer<RimCellFilter>           m_connectedCellFilter;
    caf::PdmPointer<RimDataFilterCollection> m_connectedFilterCollection;
    QTimer                                   m_recomputeTimer;
    mutable QTimer                           m_perforationIntervalExtendedTimer;

    // Computed on demand. A null geometry marks a realization where the computation failed. The case, its data and
    // a fingerprint of the grid are stored to detect a deleted case whose address is reused, and a reloaded grid
    // (also when the new data is allocated at the address of the old data).
    struct RealizationGeometry
    {
        caf::PdmPointer<RimEclipseCase> eclipseCase;
        const RigEclipseCaseData*       caseData      = nullptr;
        const RigMainGrid*              mainGrid      = nullptr;
        size_t                          gridCellCount = 0;
        cvf::Vec3d                      gridMin       = cvf::Vec3d::UNDEFINED;
        cvf::Vec3d                      gridMax       = cvf::Vec3d::UNDEFINED;
        cvf::ref<RigWellPath>           geometry;
        QString                         error;

        bool isValidFor( const RimEclipseCase* eclipseCase ) const;
    };
    mutable std::map<const RimEclipseCase*, RealizationGeometry> m_realizationGeometries;
};
