/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2020 Equinor ASA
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

#include <QString>

#include <expected>
#include <map>
#include <vector>

class RimColorLegend;
class RimStimPlanModelTemplate;

namespace cvf
{
class Color3f;
}

//==================================================================================================
///
//==================================================================================================
class RicFaciesPropertiesImportTools
{
public:
    static std::expected<std::map<int, QString>, QString> readFaciesCodeNames( const QString& filePath );

    static void importFaciesPropertiesFromFile( const QString&            filePath,
                                                RimStimPlanModelTemplate* stimPlanModelTemplate,
                                                bool                      createColorLegend = false );

    // Import code names already read with readFaciesCodeNames()
    static void importFaciesProperties( const QString&                filePath,
                                        const std::map<int, QString>& codeNames,
                                        RimStimPlanModelTemplate*     stimPlanModelTemplate,
                                        bool                          createColorLegend = false );

    static RimColorLegend* createColorLegendMatchDefaultRockColors( const std::map<int, QString>& codeNames );

    static std::vector<cvf::Color3f> matchDefaultRockColors( const std::map<int, QString>& codeNames );

private:
    static int  computeEditDistance( const QString& a, const QString& b );
    static bool matchByName( const QString& name, RimColorLegend* colorLegend, cvf::Color3f& color );
    static bool predefinedColorMatch( const QString& name, RimColorLegend* colorLegend, cvf::Color3f& color );
};
