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

#include "cafPdmField.h"
#include "cafPdmObjectHandle.h"
#include "cafPdmObjectMethod.h"

#include <QString>

//==================================================================================================
///
//==================================================================================================
class RimcTriangulatedSurface_setGeometryFromKeys : public caf::PdmVoidObjectMethod
{
    CAF_PDM_HEADER_INIT;

public:
    RimcTriangulatedSurface_setGeometryFromKeys( caf::PdmObjectHandle* self );

    std::expected<caf::PdmObjectHandle*, QString> execute() override;

private:
    caf::PdmField<QString> m_verticesKey;
    caf::PdmField<QString> m_trianglesKey;
};

//==================================================================================================
///
//==================================================================================================
class RimcTriangulatedSurface_getGeometryToKeys : public caf::PdmVoidObjectMethod
{
    CAF_PDM_HEADER_INIT;

public:
    RimcTriangulatedSurface_getGeometryToKeys( caf::PdmObjectHandle* self );

    std::expected<caf::PdmObjectHandle*, QString> execute() override;

private:
    caf::PdmField<QString> m_verticesKey;
    caf::PdmField<QString> m_trianglesKey;
};

//==================================================================================================
///
//==================================================================================================
class RimcTriangulatedSurface_setPropertyFromKey : public caf::PdmVoidObjectMethod
{
    CAF_PDM_HEADER_INIT;

public:
    RimcTriangulatedSurface_setPropertyFromKey( caf::PdmObjectHandle* self );

    std::expected<caf::PdmObjectHandle*, QString> execute() override;

private:
    caf::PdmField<QString> m_name;
    caf::PdmField<QString> m_valueKey;
};

//==================================================================================================
///
//==================================================================================================
class RimcTriangulatedSurface_getPropertyToKey : public caf::PdmVoidObjectMethod
{
    CAF_PDM_HEADER_INIT;

public:
    RimcTriangulatedSurface_getPropertyToKey( caf::PdmObjectHandle* self );

    std::expected<caf::PdmObjectHandle*, QString> execute() override;

private:
    caf::PdmField<QString> m_name;
    caf::PdmField<QString> m_valueKey;
};

//==================================================================================================
///
//==================================================================================================
class RimcTriangulatedSurface_propertyNames : public caf::PdmObjectMethod
{
    CAF_PDM_HEADER_INIT;

public:
    RimcTriangulatedSurface_propertyNames( caf::PdmObjectHandle* self );

    std::expected<caf::PdmObjectHandle*, QString> execute() override;
    QString                                       classKeywordReturnedType() const override;
};
