/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2026- Equinor ASA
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

#include "cafPdmFieldScriptingCapability.h"
#include "cafPdmObject.h"

/// Obsolete fields are kept only to read old project files. They are never written, and hidden in the UI.
/// The naming convention is a "_OBSOLETE" suffix on the member (m_name_OBSOLETE).
/// obsoleteIn is the main release ("YYYY.MM") where the field was made obsolete, as a string literal.
/// The field is removed when the project file compatibility period has passed, see docs/agents/deprecation.md.
///
/// There is one obsolete variant of each CAF_PDM_InitField macro. The scriptable variants keep the scripting
/// capability, so existing scripts that set the field keep working until the field is removed.

// setUiTreeHidden() is required to hide child fields in the project tree
#define RIA_PDM_MarkFieldObsolete( field, obsoleteIn )                                                                               \
    static_assert( sizeof( "" obsoleteIn ) == 8 && ( "" obsoleteIn )[4] == '.', "obsoleteIn must be a \"YYYY.MM\" string literal" ); \
    ( field )->xmlCapability()->setIOWritable( false );                                                                              \
    ( field )->uiCapability()->setUiHidden( true );                                                                                  \
    ( field )->uiCapability()->setUiTreeHidden( true );

#define RIA_PDM_InitObsoleteField( field, keyword, default, obsoleteIn ) \
    {                                                                    \
        CAF_PDM_InitField( field, keyword, default, "" );                \
        RIA_PDM_MarkFieldObsolete( field, obsoleteIn );                  \
    }

#define RIA_PDM_InitObsoleteFieldNoDefault( field, keyword, obsoleteIn ) \
    {                                                                    \
        CAF_PDM_InitFieldNoDefault( field, keyword, "" );                \
        RIA_PDM_MarkFieldObsolete( field, obsoleteIn );                  \
    }

#define RIA_PDM_InitObsoleteScriptableField( field, keyword, default, obsoleteIn ) \
    {                                                                              \
        CAF_PDM_InitScriptableField( field, keyword, default, "" );                \
        RIA_PDM_MarkFieldObsolete( field, obsoleteIn );                            \
    }

#define RIA_PDM_InitObsoleteScriptableFieldNoDefault( field, keyword, obsoleteIn ) \
    {                                                                              \
        CAF_PDM_InitScriptableFieldNoDefault( field, keyword, "" );                \
        RIA_PDM_MarkFieldObsolete( field, obsoleteIn );                            \
    }

#define RIA_PDM_InitObsoleteScriptableFieldWithScriptKeyword( field, keyword, scriptKeyword, default, obsoleteIn ) \
    {                                                                                                              \
        CAF_PDM_InitScriptableFieldWithScriptKeyword( field, keyword, scriptKeyword, default, "" );                \
        RIA_PDM_MarkFieldObsolete( field, obsoleteIn );                                                            \
    }

#define RIA_PDM_InitObsoleteScriptableFieldWithScriptKeywordNoDefault( field, keyword, scriptKeyword, obsoleteIn ) \
    {                                                                                                              \
        CAF_PDM_InitScriptableFieldWithScriptKeywordNoDefault( field, keyword, scriptKeyword, "" );                \
        RIA_PDM_MarkFieldObsolete( field, obsoleteIn );                                                            \
    }
