/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2011-     Statoil ASA
//  Copyright (C) 2013-     Ceetron Solutions AS
//  Copyright (C) 2011-2012 Ceetron AS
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

#include "cafPdmChildArrayField.h"
#include "cafPdmField.h"
#include "cafPdmObject.h"
#include "cafPdmPointer.h"

#include "cvfObject.h"

class RigEclipseCaseData;
class RigGridManager;
class RigMainGrid;
class RimEclipseCase;
class RimIdenticalGridCaseGroup;
class RimWellPathCollection;
class RimEclipseCaseEnsemble;
class RimReservoirGridEnsemble;

//==================================================================================================
///
///
//==================================================================================================
class RimEclipseCaseCollection : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RimEclipseCaseCollection();
    ~RimEclipseCaseCollection() override;

    caf::PdmChildArrayField<RimEclipseCase*>            cases;
    caf::PdmChildArrayField<RimIdenticalGridCaseGroup*> caseGroups;
    caf::PdmChildArrayField<RimEclipseCaseEnsemble*>    caseEnsembles;
    caf::PdmChildArrayField<RimReservoirGridEnsemble*>  reservoirGridEnsembles;

    void close();

    RimIdenticalGridCaseGroup* createIdenticalCaseGroupFromMainCase( RimEclipseCase* mainCase );
    void                       insertCaseInCaseGroup( RimIdenticalGridCaseGroup* caseGroup, RimEclipseCase* rimReservoir );
    void                       removeCaseFromAllGroups( RimEclipseCase* rimReservoir );

    void recomputeStatisticsForAllCaseGroups();

    static QStringList importMenuFeatureNames();

private:
    void appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const override;
    void onChildDeleted( caf::PdmChildArrayFieldHandle* childArray, std::vector<caf::PdmObjectHandle*>& referringObjects ) override;

private:
    RigMainGrid*             registerCaseInGridCollection( RimEclipseCase* rimEclipseCase );
    cvf::ref<RigGridManager> m_gridCollection;
};
