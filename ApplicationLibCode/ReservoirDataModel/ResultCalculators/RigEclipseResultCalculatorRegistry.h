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

#include "RigEclipseResultAddress.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class RigCaseCellResultsData;
class RigEclipseResultCalculator;

//==================================================================================================
/// Registry of the calculators for results computed by ResInsight. A calculator is registered by
/// a static RigEclipseResultCalculatorRegistrar in its .cpp file, and is then taken into account when creating
/// placeholder entries and when loading results, without any change in RigCaseCellResultsData.
//==================================================================================================
class RigEclipseResultCalculatorRegistry
{
public:
    using Factory = std::function<std::unique_ptr<RigEclipseResultCalculator>( RigCaseCellResultsData& )>;

    static RigEclipseResultCalculatorRegistry& instance();

    void registerCalculator( const std::string& name, Factory factory );
    void unregisterCalculator( const std::string& name );

    // One calculator per registration, ordered by name to get a deterministic order
    std::vector<std::unique_ptr<RigEclipseResultCalculator>> createAll( RigCaseCellResultsData& resultsData ) const;

    // The calculator for the address, or nullptr if the address is not computed by a registered calculator
    std::unique_ptr<RigEclipseResultCalculator> createFor( RigCaseCellResultsData& resultsData, const RigEclipseResultAddress& address ) const;

private:
    RigEclipseResultCalculatorRegistry() = default;

    std::map<std::string, Factory> m_factories;
};

//==================================================================================================
/// Registers a calculator for the lifetime of the object. Use it for static registration, or in tests
/// to add a calculator temporarily.
//==================================================================================================
class RigEclipseResultCalculatorRegistration
{
public:
    RigEclipseResultCalculatorRegistration( const std::string& name, RigEclipseResultCalculatorRegistry::Factory factory );
    ~RigEclipseResultCalculatorRegistration();

    RigEclipseResultCalculatorRegistration( const RigEclipseResultCalculatorRegistration& )            = delete;
    RigEclipseResultCalculatorRegistration& operator=( const RigEclipseResultCalculatorRegistration& ) = delete;

private:
    std::string m_name;
};

//==================================================================================================
/// Registers calculator type T for the lifetime of the object. Declare a static instance in the .cpp
/// file of the calculator.
//==================================================================================================
template <typename T>
class RigEclipseResultCalculatorRegistrar : public RigEclipseResultCalculatorRegistration
{
public:
    explicit RigEclipseResultCalculatorRegistrar( const std::string& name )
        : RigEclipseResultCalculatorRegistration( name, []( RigCaseCellResultsData& data ) { return std::make_unique<T>( data ); } )
    {
    }
};
