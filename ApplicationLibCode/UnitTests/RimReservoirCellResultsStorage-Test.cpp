/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026     Equinor ASA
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

#include "RiaDefines.h"
#include "gtest/gtest.h"

#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"

#include "RimProject.h"
#include "RimReservoirCellResultsStorage.h"

#include "cafPdmXmlObjectHandle.h"

#include <QFile>
#include <QTemporaryDir>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Sets the file name of the project, and restores the original file name when leaving the scope
//--------------------------------------------------------------------------------------------------
class ScopedProjectFileName
{
public:
    ScopedProjectFileName( RimProject* project, const QString& fileName )
        : m_project( project )
        , m_originalFileName( project->fileName() )
    {
        m_project->setFileName( fileName );
    }

    ~ScopedProjectFileName() { m_project->setFileName( m_originalFileName ); }

    ScopedProjectFileName( const ScopedProjectFileName& )            = delete;
    ScopedProjectFileName& operator=( const ScopedProjectFileName& ) = delete;

private:
    RimProject* m_project;
    QString     m_originalFileName;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// An alias with the same name as an existing result hides the result info of that result. Saving
/// the results to the cache file must skip such a result.
//--------------------------------------------------------------------------------------------------
TEST( RimReservoirCellResultsStorage, SaveSkipsResultWithoutResultInfo )
{
    auto project = RimProject::current();
    ASSERT_NE( nullptr, project );

    QTemporaryDir tempDir;
    ASSERT_TRUE( tempDir.isValid() );

    // The cache file is written next to the project file
    const QString projectFileName = tempDir.filePath( "project.rsp" );
    {
        QFile projectFile( projectFileName );
        ASSERT_TRUE( projectFile.open( QIODevice::WriteOnly ) );
    }

    ScopedProjectFileName scopedProjectFileName( project, projectFileName );

    cvf::ref<RigEclipseCaseData> caseData    = new RigEclipseCaseData( nullptr );
    RigCaseCellResultsData*      cellResults = caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL );

    const RigEclipseResultAddress storedAddress( RiaDefines::ResultCatType::GENERATED, "STORED" );
    const RigEclipseResultAddress hiddenAddress( RiaDefines::ResultCatType::GENERATED, "HIDDEN" );
    for ( const auto& address : { storedAddress, hiddenAddress } )
    {
        cellResults->createResultEntry( address, true );

        auto timeSteps = cellResults->modifiableCellScalarResultTimesteps( address );
        timeSteps->resize( 1 );
        ( *timeSteps )[0].assign( 8, 1.0 );
    }

    cellResults->addResultAlias( "MISSING", "HIDDEN" );
    ASSERT_EQ( nullptr, cellResults->resultInfo( hiddenAddress ) );

    RimReservoirCellResultsStorage storage;
    storage.setCellResults( cellResults );
    storage.xmlCapability()->setupBeforeSaveRecursively();

    EXPECT_EQ( 1u, storage.storedResultsCount() );
}
