#include "gtest/gtest.h"

#include "RifEclipseSummaryAddress.h"
#include "RifEclipseSummaryAddressQMetaType.h"

#include "RimEnsembleCurveFilter.h"
#include "RimEnsembleCurveFilterCollection.h"
#include "RimEnsembleCurveSet.h"
#include "RimSummaryAddressSelector.h"

#include "cafPdmUiCommandSystemProxy.h"
#include "cafPdmUiEditorHandle.h"
#include "cafPdmUiFieldHandle.h"
#include "cafPdmUiObjectHandle.h"

#include <memory>

namespace
{
//--------------------------------------------------------------------------------------------------
/// Counts how many times the PDM object it is bound to has asked its editors to update
//--------------------------------------------------------------------------------------------------
class UpdateCountingEditor : public caf::PdmUiEditorHandle
{
public:
    explicit UpdateCountingEditor( caf::PdmUiItem* item ) { bindToPdmItem( item ); }
    ~UpdateCountingEditor() override { bindToPdmItem( nullptr ); }

    int updateCount = 0;

protected:
    void configureAndUpdateUi( const QString& ) override { updateCount++; }
};

//--------------------------------------------------------------------------------------------------
/// Emulates the user picking a new vector in the selector's vector field
//--------------------------------------------------------------------------------------------------
void setAddressFromUi( RimSummaryAddressSelector* selector, const RifEclipseSummaryAddress& address )
{
    auto* field = selector->findField( "summaryAddressUiField" );
    ASSERT_TRUE( field != nullptr );
    caf::PdmUiCommandSystemProxy::instance()->setUiValueToField( field->uiCapability(), QVariant::fromValue( address ) );
}
} // namespace

//--------------------------------------------------------------------------------------------------
/// Regression test for #15291: changing the x address of an ensemble curve set must update the
/// address and refresh the editors of the curve set, which show the selected vector
//--------------------------------------------------------------------------------------------------
TEST( RimSummaryAddressSelector, EnsembleCurveSetXAddressChangeUpdatesEditors )
{
    auto curveSet  = std::make_unique<RimEnsembleCurveSet>();
    auto selectors = curveSet->descendantsOfType<RimSummaryAddressSelector>();
    ASSERT_EQ( size_t( 1 ), selectors.size() );
    auto* selector = selectors.front();

    UpdateCountingEditor curveSetEditor( curveSet->uiCapability() );

    auto address = RifEclipseSummaryAddress::fieldAddress( "FOPT" );
    setAddressFromUi( selector, address );

    EXPECT_EQ( address, selector->summaryAddress() );
    EXPECT_GE( curveSetEditor.updateCount, 1 );
}

//--------------------------------------------------------------------------------------------------
/// Regression test for #15291: changing the address of an ensemble curve filter must refresh the
/// editors of the filter and of its collection
//--------------------------------------------------------------------------------------------------
TEST( RimSummaryAddressSelector, EnsembleCurveFilterAddressChangeUpdatesEditors )
{
    auto  curveSet = std::make_unique<RimEnsembleCurveSet>();
    auto* filter   = curveSet->filterCollection()->addFilter();

    auto selectors = filter->descendantsOfType<RimSummaryAddressSelector>();
    ASSERT_EQ( size_t( 1 ), selectors.size() );

    UpdateCountingEditor filterEditor( filter->uiCapability() );
    UpdateCountingEditor collectionEditor( curveSet->filterCollection()->uiCapability() );

    auto address = RifEclipseSummaryAddress::fieldAddress( "FOPR" );
    setAddressFromUi( selectors.front(), address );

    EXPECT_EQ( address, selectors.front()->summaryAddress() );
    EXPECT_GE( filterEditor.updateCount, 1 );
    EXPECT_GE( collectionEditor.updateCount, 1 );
}
