#include "gtest/gtest.h"

#include "Histogram/RimHistogramPlot.h"

#include "RimPlotAxisProperties.h"

#include "cafAppEnum.h"
#include "cafPdmDefaultObjectFactory.h"
#include "cafPdmField.h"
#include "cafPdmUiFieldHandle.h"
#include "cafPdmXmlObjectHandle.h"

#include <memory>

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
TEST( RimHistogramPlotTest, OrientationSwapsAxes )
{
    RimHistogramPlot plot;

    EXPECT_EQ( RiaDefines::Orientation::VERTICAL, plot.orientation() );
    EXPECT_EQ( RiuPlotAxis::defaultLeft(), plot.primaryFrequencyAxis() );
    EXPECT_EQ( RiuPlotAxis::defaultBottom(), plot.binAxis() );

    auto* frequencyAxis = dynamic_cast<RimPlotAxisProperties*>( plot.axisPropertiesForPlotAxis( RiuPlotAxis::defaultLeft() ) );
    ASSERT_TRUE( frequencyAxis != nullptr );
    frequencyAxis->setLogarithmicScaleEnabled( true );

    auto* orientationField =
        dynamic_cast<caf::PdmField<caf::AppEnum<RiaDefines::Orientation>>*>( plot.findField( "HistogramOrientation" ) );
    ASSERT_TRUE( orientationField != nullptr );

    auto setOrientation = [&]( RiaDefines::Orientation orientation )
    {
        const auto oldIndex = orientationField->uiCapability()->toUiBasedQVariant();
        orientationField->setValue( orientation );
        orientationField->uiCapability()->notifyFieldChanged( oldIndex, orientationField->uiCapability()->toUiBasedQVariant() );
    };

    setOrientation( RiaDefines::Orientation::HORIZONTAL );

    EXPECT_TRUE( plot.isHorizontal() );
    EXPECT_EQ( RiuPlotAxis::defaultBottom(), plot.primaryFrequencyAxis() );
    EXPECT_EQ( RiuPlotAxis::defaultLeft(), plot.binAxis() );

    // The settings follow the data to the other side
    EXPECT_EQ( RiuPlotAxis::defaultBottom(), frequencyAxis->plotAxis() );
    EXPECT_TRUE( frequencyAxis->isLogarithmicScaleEnabled() );
    EXPECT_EQ( frequencyAxis, plot.axisPropertiesForPlotAxis( RiuPlotAxis::defaultBottom() ) );

    setOrientation( RiaDefines::Orientation::VERTICAL );
    EXPECT_EQ( RiuPlotAxis::defaultLeft(), frequencyAxis->plotAxis() );
}

namespace
{
using OrientationField = caf::PdmField<caf::AppEnum<RiaDefines::Orientation>>;

void setOrientationFromUi( RimHistogramPlot& plot, RiaDefines::Orientation orientation )
{
    auto* field = dynamic_cast<OrientationField*>( plot.findField( "HistogramOrientation" ) );
    ASSERT_TRUE( field != nullptr );

    const auto oldValue = field->uiCapability()->toUiBasedQVariant();
    field->setValue( orientation );
    field->uiCapability()->notifyFieldChanged( oldValue, field->uiCapability()->toUiBasedQVariant() );
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// A plot stored as horizontal must not have its axes swapped again when read, and switching it
/// back to vertical must move the axes back to the vertical layout.
//--------------------------------------------------------------------------------------------------
TEST( RimHistogramPlotTest, OrientationAfterReadFromXml )
{
    RimHistogramPlot plot;
    setOrientationFromUi( plot, RiaDefines::Orientation::HORIZONTAL );

    const QString xml = plot.writeObjectToXmlString();

    std::unique_ptr<caf::PdmObjectHandle> readObject(
        caf::PdmXmlObjectHandle::readUnknownObjectFromXmlString( xml, caf::PdmDefaultObjectFactory::instance(), false ) );
    auto* readPlot = dynamic_cast<RimHistogramPlot*>( readObject.get() );
    ASSERT_TRUE( readPlot != nullptr );
    readPlot->xmlCapability()->initAfterReadRecursively();

    EXPECT_TRUE( readPlot->isHorizontal() );
    auto* frequencyAxis = dynamic_cast<RimPlotAxisProperties*>( readPlot->axisPropertiesForPlotAxis( RiuPlotAxis::defaultBottom() ) );
    ASSERT_TRUE( frequencyAxis != nullptr );
    EXPECT_EQ( QString( "Bottom" ), frequencyAxis->objectName() );

    setOrientationFromUi( *readPlot, RiaDefines::Orientation::VERTICAL );

    EXPECT_EQ( RiuPlotAxis::defaultLeft(), frequencyAxis->plotAxis() );
    EXPECT_EQ( QString( "Left" ), frequencyAxis->objectName() );
    EXPECT_EQ( frequencyAxis, readPlot->axisPropertiesForPlotAxis( RiuPlotAxis::defaultLeft() ) );
}
