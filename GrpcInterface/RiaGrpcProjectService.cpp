#include "RiaGrpcProjectService.h"

#include "RiaApplication.h"
#include "RiaGrpcCallbacks.h"
#include "RiaProjectCaseTools.h"

#include "GeoMech/RimGeoMechCase.h"
#include "RimCase.h"
#include "RimProject.h"

#include "Case.grpc.pb.h"

using grpc::ServerCompletionQueue;
using grpc::ServerContext;
using grpc::Status;

using namespace rips;

namespace
{
void addCaseInfos( rips::CaseInfoArray* reply, const std::vector<RimCase*>& cases )
{
    for ( const RiaCaseInfo& info : RiaProjectCaseTools::caseInfos( cases ) )
    {
        rips::CaseInfo* caseInfo = reply->add_data();
        caseInfo->set_id( info.id );
        caseInfo->set_group_id( info.groupId );
        caseInfo->set_name( info.name.toStdString() );
        caseInfo->set_type( info.type.toStdString() );
    }
}
} // namespace

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Status RiaGrpcProjectService::GetCurrentCase( ServerContext* context, const rips::Empty* request, rips::CaseRequest* reply )
{
    if ( const auto caseId = RiaProjectCaseTools::currentCaseId() )
    {
        reply->set_id( *caseId );
        return Status::OK;
    }

    return Status( grpc::NOT_FOUND, "No current case found" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
Status RiaGrpcProjectService::GetSelectedCases( ServerContext* context, const rips::Empty* request, rips::CaseInfoArray* reply )
{
    const auto cases = RiaProjectCaseTools::selectedCases();
    if ( cases.empty() )
    {
        return Status( grpc::NOT_FOUND, "No cases selected" );
    }

    addCaseInfos( reply, cases );
    return Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcProjectService::GetAllCaseGroups( grpc::ServerContext* context,
                                                      const rips::Empty*   request,
                                                      rips::CaseGroups*    reply )
{
    if ( const auto groups = RiaProjectCaseTools::caseGroups() )
    {
        for ( const RiaCaseGroupInfo& group : *groups )
        {
            rips::CaseGroup* caseGroup = reply->add_case_groups();
            caseGroup->set_id( group.id );
            caseGroup->set_name( group.name.toStdString() );
        }
        return Status::OK;
    }
    return Status( grpc::NOT_FOUND, "No case groups found" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcProjectService::GetAllCases( grpc::ServerContext* context,
                                                 const rips::Empty*   request,
                                                 rips::CaseInfoArray* reply )
{
    const auto cases = RiaProjectCaseTools::allCases();
    if ( cases.empty() )
    {
        return Status( grpc::NOT_FOUND, "No cases found" );
    }

    addCaseInfos( reply, cases );
    return Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status RiaGrpcProjectService::GetCasesInGroup( grpc::ServerContext*   context,
                                                     const rips::CaseGroup* request,
                                                     rips::CaseInfoArray*   reply )
{
    const auto cases = RiaProjectCaseTools::casesInGroup( request->id() );
    if ( cases.empty() )
    {
        return Status( grpc::NOT_FOUND, "No cases found" );
    }

    addCaseInfos( reply, cases );
    return Status::OK;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
grpc::Status
    RiaGrpcProjectService::GetPdmObject( grpc::ServerContext* context, const rips::Empty* request, rips::PdmObject* reply )
{
    RimProject* project = RimProject::current();
    if ( project )
    {
        copyPdmObjectFromCafToRips( project, reply );
        return grpc::Status::OK;
    }
    return grpc::Status( grpc::NOT_FOUND, "No active project" );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
std::vector<RiaGrpcCallbackInterface*> RiaGrpcProjectService::createCallbacks()
{
    using Self = RiaGrpcProjectService;

    return { new RiaGrpcUnaryCallback<Self, Empty, CaseRequest>( this, &Self::GetCurrentCase, &Self::RequestGetCurrentCase ),
             new RiaGrpcUnaryCallback<Self, Empty, CaseInfoArray>( this,
                                                                   &Self::GetSelectedCases,
                                                                   &Self::RequestGetSelectedCases ),
             new RiaGrpcUnaryCallback<Self, Empty, CaseGroups>( this, &Self::GetAllCaseGroups, &Self::RequestGetAllCaseGroups ),
             new RiaGrpcUnaryCallback<Self, Empty, CaseInfoArray>( this, &Self::GetAllCases, &Self::RequestGetAllCases ),
             new RiaGrpcUnaryCallback<Self, CaseGroup, CaseInfoArray>( this,
                                                                       &Self::GetCasesInGroup,
                                                                       &Self::RequestGetCasesInGroup ),
             new RiaGrpcUnaryCallback<Self, Empty, PdmObject>( this, &Self::GetPdmObject, &Self::RequestGetPdmObject ) };
}

static bool RiaGrpcProjectService_init = RiaGrpcServiceFactory::instance()->registerCreator<RiaGrpcProjectService>(
    typeid( RiaGrpcProjectService ).hash_code() );
