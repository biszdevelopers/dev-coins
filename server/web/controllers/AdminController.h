#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AdminController : public drogon::HttpController<AdminController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AdminController::listMembers,
                  "/api/v1/members",
                  drogon::Get);
    ADD_METHOD_TO(AdminController::createMember,
                  "/api/v1/members",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::listDisclosures,
                  "/api/v1/disclosures",
                  drogon::Get);
    ADD_METHOD_TO(AdminController::publishDisclosure,
                  "/api/v1/disclosures",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::fileComplaint,
                  "/api/v1/complaints",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::listComplaints,
                  "/api/v1/complaints",
                  drogon::Get);
    ADD_METHOD_TO(AdminController::resolveComplaint,
                  "/api/v1/complaints/{id}/resolve",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::suspendMember,
                  "/api/v1/members/{id}/suspend",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::reactivateMember,
                  "/api/v1/members/{id}/reactivate",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::revokeSessions,
                  "/api/v1/members/{id}/revoke-sessions",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::anonymizeMember,
                  "/api/v1/members/{id}/anonymize",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::listInvitations,
                  "/api/v1/members/invitations",
                  drogon::Get);
    ADD_METHOD_TO(AdminController::createInvitation,
                  "/api/v1/members/invitations",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::revokeInvitation,
                  "/api/v1/members/invitations/{id}/revoke",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::createRecovery,
                  "/api/v1/members/{id}/recovery",
                  drogon::Post);
    ADD_METHOD_TO(AdminController::resetMemberPassword,
                  "/api/v1/members/{id}/password-reset",
                  drogon::Post);
    METHOD_LIST_END

    void listMembers(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void createMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void listDisclosures(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void publishDisclosure(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void fileComplaint(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void listComplaints(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void resolveComplaint(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void suspendMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void reactivateMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void revokeSessions(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void anonymizeMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void listInvitations(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void createInvitation(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void revokeInvitation(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void createRecovery(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void resetMemberPassword(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
