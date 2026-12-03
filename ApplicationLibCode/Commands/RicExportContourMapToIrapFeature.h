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

#include "cafCmdFeature.h"

#include <expected>

#include <QString>

class Rim3dView;

//==================================================================================================
///
//==================================================================================================
class RicExportContourMapToIrapFeature : public caf::CmdFeature
{
    CAF_CMD_HEADER_INIT;

public:
    /// Export the contour map of the given view (an Eclipse or GeoMech contour map view) to an IRAP file. The file
    /// format is selected by the file extension: ".gri" gives IRAP binary, anything else gives IRAP classic (ASCII).
    /// Undefined values in the contour map are written as undefined values in the IRAP file.
    static std::expected<void, QString> exportContourMapToIrap( Rim3dView* view, const QString& exportFileName );

protected:
    bool isCommandEnabled() const override;
    void onActionTriggered( bool isChecked ) override;
    void setupActionLook( QAction* actionToSetup ) override;
};
