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

#include "RiaPerformanceTestTools.h"

#include "cafPdmChildArrayField.h"
#include "cafPdmObjectHandle.h"
#include "cafSignal.h"

#include <algorithm>
#include <limits>

namespace
{
class SignalSourceObject : public caf::PdmObjectHandle
{
public:
    caf::Signal<> changed;

    SignalSourceObject()
        : changed( this )
    {
    }
};

class SignalObserverContainer : public caf::PdmObjectHandle
{
public:
    SignalObserverContainer() { addField( &children, "Children" ); }

    void onChanged( const caf::SignalEmitter* ) {}

    void addChild()
    {
        auto* child = new SignalSourceObject;
        child->changed.connect( this, &SignalObserverContainer::onChanged );
        children.push_back( child );
    }

    caf::PdmChildArrayField<SignalSourceObject*> children;
};
} // namespace

//--------------------------------------------------------------------------------------------------
/// Deleting objects that are connected to the same observer, like the curves of a plot, unregisters each signal from
/// the observer. The unregistering must not scan all the signals of the observer, as the time to delete the objects is
/// then quadratic in the number of objects.
//--------------------------------------------------------------------------------------------------
TEST( SignalObserverPerformance, DISABLED_Perf_DeleteObjectsConnectedToSameObserver )
{
    constexpr size_t objectCount = 100000;
    constexpr int    runCount    = 3;

    double bestSeconds = std::numeric_limits<double>::infinity();
    for ( int run = 0; run < runCount; ++run )
    {
        SignalObserverContainer container;
        for ( size_t i = 0; i < objectCount; ++i )
        {
            container.addChild();
        }
        ASSERT_EQ( objectCount, container.observedSignals().size() );

        const double seconds = RiaPerformanceTestTools::measureSeconds( [&]() { container.children.deleteChildren(); } );
        bestSeconds          = std::min( bestSeconds, seconds );

        EXPECT_EQ( size_t( 0 ), container.observedSignals().size() );
    }

    RiaPerformanceTestTools::recordSeconds( "delete_objects", bestSeconds );
}
