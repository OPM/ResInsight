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

#include "Components/RimCheckComponent.h"

#include <cafPdmField.h>
#include <cafPdmObject.h>

//==================================================================================================
///
///
//==================================================================================================
class RimCheckableObject : public caf::PdmObject
{
    CAF_PDM_HEADER_INIT;

public:
    RimCheckableObject();
    ~RimCheckableObject() override;

    bool isChecked() const;
    void setCheckState( bool checkState );

protected:
    caf::PdmFieldHandle* objectToggleField() override;

    // To be used from derived objects when manipulating visibility and ui ordering
    caf::PdmFieldHandle* isCheckedField();

private:
    RimCheckComponent m_checkComponent;
};
