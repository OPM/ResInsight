/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026 Equinor ASA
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

#include "RiaProjectCaseTools.h"

#include "RimEclipseInputCase.h"
#include "RimEclipseResultCase.h"

//--------------------------------------------------------------------------------------------------
/// A case outside any case group has group id -1 and a type given by its class
//--------------------------------------------------------------------------------------------------
TEST( RiaProjectCaseTools, DescribesCasesOutsideCaseGroups )
{
    RimEclipseResultCase resultCase;
    resultCase.setCaseUserDescription( "result" );

    const RiaCaseInfo resultInfo = RiaProjectCaseTools::caseInfo( &resultCase );
    EXPECT_EQ( "ResultCase", resultInfo.type.toStdString() );
    EXPECT_EQ( "result", resultInfo.name.toStdString() );
    EXPECT_EQ( -1, resultInfo.groupId );
    EXPECT_EQ( resultCase.caseId(), resultInfo.id );

    RimEclipseInputCase inputCase;
    EXPECT_EQ( "InputCase", RiaProjectCaseTools::caseInfo( &inputCase ).type.toStdString() );
}
