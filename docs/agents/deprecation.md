# Obsolete PDM Fields

Fields that exist only to read old project files are obsolete. They must follow the conventions below, so
they are easy to find and remove when the compatibility period has passed.

## Naming

Obsolete fields are named with the suffix `_OBSOLETE`:

```cpp
caf::PdmField<double>                       m_name_OBSOLETE;
caf::PdmChildArrayField<RimPolylineTarget*> m_targets_OBSOLETE;
```

Do not use other forms like `m_OBSOLETE_name`, `obsoleteField_name` or `nameObsolete`.

## Declaring

Use the macros in `RiaObsoleteFieldMacros.h` (`#include "RiaObsoleteFieldMacros.h"`) instead of the
`CAF_PDM_InitField*` macros:

```cpp
RIA_PDM_InitObsoleteField( &m_name_OBSOLETE, "Name", 0.0, "2026.11" );
RIA_PDM_InitObsoleteFieldNoDefault( &m_items_OBSOLETE, "Items", "2026.11" );
RIA_PDM_InitObsoleteScriptableField( &m_size_OBSOLETE, "Size", 0.0, "2026.11" );
```

There is an obsolete variant of each field init macro:

| Obsolete macro                                                 | Replaces                                              |
| -------------------------------------------------------------- | ----------------------------------------------------- |
| `RIA_PDM_InitObsoleteField`                                    | `CAF_PDM_InitField`                                   |
| `RIA_PDM_InitObsoleteFieldNoDefault`                           | `CAF_PDM_InitFieldNoDefault`                          |
| `RIA_PDM_InitObsoleteScriptableField`                          | `CAF_PDM_InitScriptableField`                         |
| `RIA_PDM_InitObsoleteScriptableFieldNoDefault`                 | `CAF_PDM_InitScriptableFieldNoDefault`                |
| `RIA_PDM_InitObsoleteScriptableFieldWithScriptKeyword`         | `CAF_PDM_InitScriptableFieldWithScriptKeyword`        |
| `RIA_PDM_InitObsoleteScriptableFieldWithScriptKeywordNoDefault` | `CAF_PDM_InitScriptableFieldWithScriptKeywordNoDefault` |

The scriptable variants keep the scripting capability, so existing scripts continue to work until the field
is removed.

The last argument is the main release ("YYYY.MM") where the field became obsolete, as a string literal; the
format is checked at compile time. Use the version in `ResInsightVersion.cmake` at the time the field is made
obsolete. The macros make the field read-only (never written to project files) and hidden in the UI, including
child fields in the project tree.

Obsolete fields are still read from project files. When an existing field is converted to these macros, check that
a previously disabled read (`disableIO()`) does not change how old projects are loaded.
