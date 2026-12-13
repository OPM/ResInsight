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

#include "cafAssert.h"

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
RigEclipseResultCalculatorRegistry::RigEclipseResultCalculatorRegistry() = default;

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculatorRegistry::~RigEclipseResultCalculatorRegistry() = default;

//--------------------------------------------------------------------------------------------------
/// Replacing an existing calculator would remove it for good when the second registration is destroyed
//--------------------------------------------------------------------------------------------------
bool RigEclipseResultCalculatorRegistry::registerCalculator( const std::string& name, std::unique_ptr<RigEclipseResultCalculator> calculator )
{
    const bool isNameAvailable = !m_calculators.contains( name );
    CAF_ASSERT( isNameAvailable && "A result calculator is already registered with this name" );
    if ( !isNameAvailable ) return false;

    m_calculators[name] = std::move( calculator );

    return true;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void RigEclipseResultCalculatorRegistry::unregisterCalculator( const std::string& name )
{
    m_calculators.erase( name );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<const RigEclipseResultCalculator*> RigEclipseResultCalculatorRegistry::calculators() const
{
    std::vector<const RigEclipseResultCalculator*> calculators;
    calculators.reserve( m_calculators.size() );

    for ( const auto& [name, calculator] : m_calculators )
    {
        calculators.push_back( calculator.get() );
    }

    return calculators;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
const RigEclipseResultCalculator* RigEclipseResultCalculatorRegistry::findCalculator( const RigCaseCellResultsData&  resultsData,
                                                                                      const RigEclipseResultAddress& address ) const
{
    for ( const auto& [name, calculator] : m_calculators )
    {
        if ( calculator->isMatching( resultsData, address ) ) return calculator.get();
    }

    return nullptr;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculatorRegistration::RigEclipseResultCalculatorRegistration( const std::string&                          name,
                                                                                std::unique_ptr<RigEclipseResultCalculator> calculator )
    : m_name( name )
    , m_isRegistered( RigEclipseResultCalculatorRegistry::instance().registerCalculator( name, std::move( calculator ) ) )
{
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
RigEclipseResultCalculatorRegistration::~RigEclipseResultCalculatorRegistration()
{
    if ( m_isRegistered ) RigEclipseResultCalculatorRegistry::instance().unregisterCalculator( m_name );
}
