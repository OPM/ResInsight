/////////////////////////////////////////////////////////////////////////////////
//
//  Copyright (C) 2025 Equinor ASA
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

#include "RimNamedObject.h"

#include "Summary/RiaSummaryDefines.h"

#include "cafPdmField.h"
#include "cafPdmFieldCvfColor.h"
#include "cafPdmObject.h"
#include "cafPdmPointer.h"
#include "cafPdmProxyValueField.h"
#include "cafPdmUiTreeAttributes.h"

#include "cvfColor3.h"

#include <optional>
#include <utility>

//==================================================================================================
///
///
//==================================================================================================
class RimEnsembleFileSet : public RimNamedObject
{
    CAF_PDM_HEADER_INIT;

public:
    caf::Signal<> fileSetChanged;
    caf::Signal<> nameChanged;

public:
    RimEnsembleFileSet();

    QStringList createPaths( const QString& extension ) const;
    void        findAndSetPathPatternAndRangeString( const QStringList& filePaths );

    QString pathPattern() const;
    void    setPathPattern( const QString& pathPattern );

    void                                setNameTemplate( const QString& name );
    void                                updateName( const std::set<QString>& existingEnsembleNames );
    void                                setUsePathKey1( bool useKey1 );
    void                                setUsePathKey2( bool useKey2 );
    std::pair<std::string, std::string> nameKeys() const;
    QString                             nameTemplateText() const;
    void                                setAutoName( bool autoName );

    void                             setGroupingMode( RiaDefines::EnsembleGroupingMode groupingMode );
    RiaDefines::EnsembleGroupingMode groupingMode() const;

    void setRealizationSubSet( QString filterText );

    void reload();

    // The color, only when the custom color is enabled. This is the color the summary plots use for the ensemble.
    std::optional<cvf::Color3f> customColor() const;
    void                        setCustomColor( const cvf::Color3f& color );
    void                        editCustomColor();

private:
    void defineUiOrdering( QString uiConfigName, caf::PdmUiOrdering& uiOrdering ) override;
    void fieldChangedByUi( const caf::PdmFieldHandle* changedField, const QVariant& oldValue, const QVariant& newValue ) override;
    void appendMenuItems( caf::CmdFeatureMenuBuilder& menuBuilder ) const override;
    std::vector<caf::PdmUiTreeViewItemTag> treeItemTags() override;

    void         onCustomColorChanged();
    cvf::Color3f unusedEnsembleColor() const;

    void setRangeString( const QString& rangeString );

    QString ensembleInfo() const;

    void sendFileSetChangedSignal() const;

private:
    caf::PdmField<QString>           m_pathPattern;
    caf::PdmField<QString>           m_realizationSubSet;
    caf::PdmProxyValueField<QString> m_ensembleInfo;

    caf::PdmField<QString> m_nameTemplateString;
    caf::PdmField<bool>    m_autoName;

    caf::PdmField<caf::AppEnum<RiaDefines::EnsembleGroupingMode>> m_groupingMode;

    // The check box enables the use of the color in all plots
    caf::PdmField<std::pair<bool, cvf::Color3f>> m_customColor;

    bool m_useKey1;
    bool m_useKey2;

    mutable QString m_realizationNumbersReadFromFiles;
};
