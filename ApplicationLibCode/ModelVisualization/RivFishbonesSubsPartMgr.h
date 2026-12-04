/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2017 Statoil ASA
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

#include "cafPdmPointer.h"

#include "cvfObject.h"

#include "cvfCollection.h"

namespace cvf
{
class ModelBasicList;
class DrawableGeo;
class Part;
class Transform;
} // namespace cvf

namespace caf
{
class DisplayCoordTransform;
}

class RigWellPath;
class RimFishbones;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
class RivFishbonesSubsPartMgr : public cvf::Object
{
public:
    RivFishbonesSubsPartMgr( RimFishbones* subs );
    ~RivFishbonesSubsPartMgr() override;

    void appendGeometryPartsToModel( cvf::ModelBasicList*              model,
                                     const caf::DisplayCoordTransform* displayCoordTransform,
                                     double                            characteristicCellSize,
                                     const RigWellPath&                geometry );
    void clearGeometryCache();

private:
    void buildParts( const caf::DisplayCoordTransform* displayCoordTransform, double characteristicCellSize, const RigWellPath& geometry );

private:
    caf::PdmPointer<RimFishbones> m_rimFishbonesSubs;
    cvf::Collection<cvf::Part>    m_parts;
};
