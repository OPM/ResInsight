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

#include "RigEclipseResultCalculatorRegistry.h"

#include "RigEclipseResultCalculator.h"

//--------------------------------------------------------------------------------------------------
/// Function-local static to avoid problems with the order of static initialization, as calculators
/// register themselves from static objects in other translation units
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculatorRegistry& RigEclipseResultCalculatorRegistry::instance()
{
    static RigEclipseResultCalculatorRegistry registry;
    return registry;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigEclipseResultCalculatorRegistry::registerCalculator( const std::string& name, Factory factory )
{
    m_factories[name] = std::move( factory );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigEclipseResultCalculatorRegistry::unregisterCalculator( const std::string& name )
{
    m_factories.erase( name );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<std::unique_ptr<RigEclipseResultCalculator>> RigEclipseResultCalculatorRegistry::createAll( RigCaseCellResultsData& resultsData ) const
{
    std::vector<std::unique_ptr<RigEclipseResultCalculator>> calculators;
    for ( const auto& [name, factory] : m_factories )
    {
        calculators.push_back( factory( resultsData ) );
    }

    return calculators;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::unique_ptr<RigEclipseResultCalculator> RigEclipseResultCalculatorRegistry::createFor( RigCaseCellResultsData&        resultsData,
                                                                                           const RigEclipseResultAddress& address ) const
{
    for ( const auto& [name, factory] : m_factories )
    {
        auto calculator = factory( resultsData );
        if ( calculator->isMatching( address ) ) return calculator;
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculatorRegistration::RigEclipseResultCalculatorRegistration( const std::string&                          name,
                                                                                RigEclipseResultCalculatorRegistry::Factory factory )
    : m_name( name )
{
    RigEclipseResultCalculatorRegistry::instance().registerCalculator( m_name, std::move( factory ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculatorRegistration::~RigEclipseResultCalculatorRegistration()
{
    RigEclipseResultCalculatorRegistry::instance().unregisterCalculator( m_name );
}
