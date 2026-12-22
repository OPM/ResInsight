/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025-     Equinor ASA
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

#include "RifRmsWellPathReader.h"

#include "RiaFilePathTools.h"
#include "RiaLogging.h"
#include "RiaQStringFormatter.h"
#include "RiaStringEncodingTools.h"

#include "RifWellPathImporter.h"
#include "Well/RigWellPathGeometryTools.h"

#include "well.hpp"

#include <fstream>

namespace
{
//--------------------------------------------------------------------------------------------------
/// The second line of the file header states the unit system. NRLib reads the line, but does not expose it.
//--------------------------------------------------------------------------------------------------
RiaDefines::EclipseUnitSystem readUnitSystem( const QString& filePath )
{
    std::ifstream stream( RiaFilePathTools::toFilesystemPath( filePath ) );

    std::string line;
    std::getline( stream, line );
    if ( std::getline( stream, line ) )
    {
        const QString unitText = QString::fromStdString( line ).trimmed();

        if ( unitText.compare( "METRIC", Qt::CaseInsensitive ) == 0 ) return RiaDefines::EclipseUnitSystem::UNITS_METRIC;
        if ( unitText.compare( "FIELD", Qt::CaseInsensitive ) == 0 ) return RiaDefines::EclipseUnitSystem::UNITS_FIELD;
    }

    return RiaDefines::EclipseUnitSystem::UNITS_UNKNOWN;
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RifWellPathImporter::WellData RifRmsWellPathReader::readWellData( const QString& filePath )
{
    try
    {
        int wellFormat = NRLib::Well::RMS;

        std::unique_ptr<NRLib::Well> well( NRLib::Well::ReadWell( RiaStringEncodingTools::toNativeEncoded( filePath ).data(), wellFormat ) );

        if ( well )
        {
            const std::map<std::string, std::vector<double>>& contLogs = well->GetContLog();

            std::vector<double> x;
            std::vector<double> y;
            std::vector<double> z;
            std::vector<double> md;
            for ( const auto& [name, values] : contLogs )
            {
                QString logName = QString::fromStdString( name ).toUpper();
                if ( logName == "X" )
                    x = values;
                else if ( logName == "Y" )
                    y = values;
                else if ( logName == "Z" )
                    z = values;
                else if ( logName == "MDEPTH" )
                    md = values;
            }

            if ( !x.empty() && x.size() == y.size() && x.size() == z.size() && md.empty() )
            {
                std::vector<cvf::Vec3d> points;
                points.resize( x.size() );
                for ( size_t i = 0; i < x.size(); i++ )
                {
                    points[i] = cvf::Vec3d( x[i], y[i], z[i] );
                }
                md = RigWellPathGeometryTools::calculateMeasuredDepth( points );
            }

            if ( !x.empty() && x.size() == y.size() && x.size() == z.size() && x.size() == md.size() )
            {
                auto wellData = RifWellPathImporter::WellData();

                wellData.m_name             = QString::fromStdString( well->GetWellName() );
                wellData.m_unitSystem       = readUnitSystem( filePath );
                wellData.m_wellPathGeometry = new RigWellPath;
                wellData.m_wellPathGeometry->setDatumElevation( well->GetRkb() );
                for ( size_t i = 0; i < x.size(); i++ )
                {
                    cvf::Vec3d position( x[i], y[i], -z[i] );
                    double     measuredDepth = md[i];
                    wellData.m_wellPathGeometry->addWellPathPoint( position, measuredDepth );
                }

                return wellData;
            }
        }
    }
    catch ( std::exception& e )
    {
        if ( e.what() )
        {
            RiaLogging::error( std::format( "Failed to import RMS well path: {}. Error: {}", filePath, e.what() ) );
        }
    }

    RiaLogging::error( std::format( "Failed to import RMS well path: {}.", filePath ) );
    return RifWellPathImporter::WellData();
}
