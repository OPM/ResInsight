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

#include "gtest/gtest.h"

#include "RiaDefines.h"
#include "RiaPreferencesGrid.h"
#include "RiaTestDataDirectory.h"

#include "ExportCommands/RicExportLgrFeature.h"
#include "RicCreateTemporaryLgrFeature.h"

#include "RifReaderSettings.h"

#include "RigActiveCellGrid.h"
#include "RigActiveCellInfo.h"
#include "RigCaseCellResultsData.h"
#include "RigEclipseCaseData.h"
#include "RigEclipseResultAddress.h"

#include "RimEclipseResultCase.h"

#include <QDir>

#include <memory>
#include <optional>

namespace
{
std::unique_ptr<RimEclipseResultCase> openWithOnlyActiveCells()
{
    auto              resultCase = std::make_unique<RimEclipseResultCase>();
    RifReaderSettings readerSettings;
    resultCase->setReaderSettings( readerSettings );
    resultCase->setCaseInfo( "lgr", QDir( TEST_MODEL_DIR ).absoluteFilePath( "TEST10K_FLT_LGR_NNC/TEST10K_FLT_LGR_NNC.EGRID" ) );

    // The reader is selected from the preferences when the case is opened
    auto preferences         = RiaPreferencesGrid::current();
    auto onlyLoadActiveCells = dynamic_cast<caf::PdmField<bool>*>( preferences->findField( "onlyLoadActiveCells" ) );
    if ( !onlyLoadActiveCells ) return nullptr;

    const bool previousOnlyLoadActiveCells = onlyLoadActiveCells->value();
    const auto previousReaderOverride      = preferences->gridModelReaderOverride();

    onlyLoadActiveCells->setValue( true );
    preferences->setGridModelReaderOverride( RiaDefines::GridModelReader::OPM_COMMON );

    const bool isOpen = resultCase->openReservoirCase();

    onlyLoadActiveCells->setValue( previousOnlyLoadActiveCells );
    preferences->setGridModelReaderOverride( previousReaderOverride );

    return isOpen ? std::move( resultCase ) : nullptr;
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// The LGR covers one active and one inactive main grid cell
//--------------------------------------------------------------------------------------------------
TEST( RicCreateTemporaryLgrFeatureTest, GridWithOnlyActiveCells )
{
    auto resultCase = openWithOnlyActiveCells();
    ASSERT_TRUE( resultCase != nullptr );

    RigEclipseCaseData* caseData = resultCase->eclipseCaseData();
    RigMainGrid*        mainGrid = caseData->mainGrid();
    ASSERT_TRUE( dynamic_cast<RigActiveCellGrid*>( mainGrid ) != nullptr );

    std::optional<caf::VecIjk0> startCell;
    for ( size_t k = 0; k + 1 < mainGrid->cellCountK() && !startCell; k++ )
    {
        for ( size_t j = 0; j < mainGrid->cellCountJ() && !startCell; j++ )
        {
            for ( size_t i = 0; i < mainGrid->cellCountI() && !startCell; i++ )
            {
                const RigCell& upper = mainGrid->cell( mainGrid->cellIndexFromIJK( i, j, k ) );
                const RigCell& lower = mainGrid->cell( mainGrid->cellIndexFromIJK( i, j, k + 1 ) );
                if ( !upper.isInvalid() && !upper.subGrid() && lower.isInvalid() ) startCell = caf::VecIjk0( i, j, k );
            }
        }
    }
    ASSERT_TRUE( startCell.has_value() );

    const size_t cellCountBefore = mainGrid->totalCellCount();

    const caf::VecIjk0 endCell( startCell->i(), startCell->j(), startCell->k() + 1 );
    const LgrInfo lgrInfo( static_cast<int>( mainGrid->gridCount() ), "TEMP_LGR", "well", cvf::Vec3st( 2, 2, 1 ), *startCell, endCell );

    RigGridBase* lgr = RicCreateTemporaryLgrFeature::createLgr( lgrInfo, caseData );
    mainGrid->computeCachedData();

    EXPECT_EQ( cellCountBefore + 8, mainGrid->totalCellCount() );

    const auto* activeInfo = caseData->activeCellInfo( RiaDefines::PorosityModelType::MATRIX_MODEL );
    ASSERT_EQ( mainGrid->totalCellCount(), activeInfo->reservoirCellCount() );

    // Loading a result assigns values from the main grid cells to the temporary LGR cells
    auto*                         results = caseData->results( RiaDefines::PorosityModelType::MATRIX_MODEL );
    const RigEclipseResultAddress poro( RiaDefines::ResultCatType::STATIC_NATIVE, "PORO" );
    ASSERT_TRUE( results->ensureKnownResultLoaded( poro ) );

    const std::vector<double>& values = results->cellScalarResults( poro, 0 );

    for ( size_t localIndex = 0; localIndex < lgr->cellCount(); localIndex++ )
    {
        const RigCell& cell = lgr->cell( localIndex );
        EXPECT_EQ( &cell, &mainGrid->cell( cellCountBefore + localIndex ) );
        EXPECT_EQ( localIndex, cell.gridLocalCellIndex() );

        // The four first cells are in the active parent cell, the four last in the inactive one
        const bool isInActiveParent = localIndex < 4;
        EXPECT_EQ( !isInActiveParent, cell.isInvalid() );

        const ReservoirCellIndex cellIndex( cellCountBefore + localIndex );
        EXPECT_EQ( isInActiveParent, activeInfo->isActive( cellIndex ) );

        if ( isInActiveParent )
        {
            const size_t parentResultIndex = activeInfo->cellResultIndex( ReservoirCellIndex( cell.parentCellIndex() ) ).value();
            EXPECT_EQ( parentResultIndex, activeInfo->cellResultIndex( cellIndex ).value() );
            EXPECT_LT( parentResultIndex, values.size() );
        }
    }
}
