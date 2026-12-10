/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2016-2018 Statoil ASA
//  Copyright (C) 2018-     Equinor ASA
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

#include "RimFracture.h"

class RigWellPath;

namespace caf
{
class PdmFieldHandle;
} // namespace caf

//==================================================================================================
///
///
//==================================================================================================
class RimWellPathFracture : public RimFracture
{
    CAF_PDM_HEADER_INIT;

public:
    RimWellPathFracture();
    ~RimWellPathFracture() override;

    double fractureMD() const override;
    void   setMeasuredDepth( double mdValue );

    void       fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void       updateAzimuthBasedOnWellAzimuthAngle() override;
    cvf::Vec3d computeFractureDirectionNormal() const;

    double     wellAzimuthAtFracturePosition() const override;
    cvf::Mat4d transformForWellPath( const RigWellPath& geometry ) const;
    bool       usesDefaultPlacement( const RigWellPath* wellPathGeometry ) const override;
    cvf::Mat4d transformMatrixAlongWellPath( const RigWellPath* wellPathGeometry ) const override;

    void placeUsingTemplateData() override;

    void loadDataAndUpdate() override;

    std::vector<cvf::Vec3d> perforationLengthCenterLineCoords() const override;

    static bool compareByWellPathNameAndMD( const RimWellPathFracture* lhs, const RimWellPathFracture* rhs );

    bool isEnabled() const override; // RimWellPathCompletionsInterface override

    void triangleGeometry( std::vector<cvf::Vec3f>* nodeCoords, std::vector<cvf::uint>* triangleIndices ) const override;

    void applyOffset( double offsetMD ) override;

protected:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;

private:
    void   updatePositionFromMeasuredDepth();
    double fractureAzimuthForWellAzimuth( double wellAzimuth ) const;

private:
    caf::PdmField<float> m_measuredDepth;
};
