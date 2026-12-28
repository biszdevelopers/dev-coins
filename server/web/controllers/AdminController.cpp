#include "web/controllers/AdminController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <string>

#include "application/admin/AdminService.h"
#include "application/member/MemberLifecycleService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void AdminController::listMembers(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminService::listMembers(context));
        });
    callback(response);
}

namespace {

bool requestsPrivilegedRole(const Json::Value& body)
{
    if (!body.isMember("roles"))
        return false;
    const Json::Value& roles = body["roles"];
    if (!roles.isArray())
        return true;
    for (const auto& role : roles)
    {
        if (!role.isString() || role.asString() != "MEMBER")
            return true;
    }
    return false;
}

}  // namespace

void AdminController::createMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            if (requestsPrivilegedRole(body))
                requireVerifiedMfa(context);
            return jsonResponse(
                application::AdminService::createMember(context, body), 201);
        });
    callback(response);
}

void AdminController::listDisclosures(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guardedPublic([&]() -> drogon::HttpResponsePtr {
        return jsonResponse(application::AdminService::listDisclosures());
    });
    callback(response);
}

void AdminController::publishDisclosure(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireVerifiedMfa(context);
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            return jsonResponse(
                application::AdminService::publishDisclosure(context, body),
                201);
        });
    callback(response);
}

void AdminController::fileComplaint(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            return jsonResponse(
                application::AdminService::fileComplaint(context, body), 201);
        });
    callback(response);
}

void AdminController::listComplaints(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminService::listComplaints(
                context, limitParameter(request), offsetParameter(request)));
        });
    callback(response);
}

void AdminController::resolveComplaint(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireVerifiedMfa(context);
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            const std::string complaintId = pathParameter(request, "id");
            return jsonResponse(
                application::AdminService::resolveComplaint(
                    context, complaintId, body));
        });
    callback(response);
}

void AdminController::suspendMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminService::updateMemberState(
                context, pathParameter(request, "id"), "SUSPEND", Json::Value{}));
        });
    callback(response);
}

void AdminController::reactivateMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminService::updateMemberState(
                context, pathParameter(request, "id"), "REACTIVATE",
                Json::Value{}));
        });
    callback(response);
}

void AdminController::revokeSessions(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireVerifiedMfa(context);
            return jsonResponse(application::AdminService::updateMemberState(
                context, pathParameter(request, "id"), "REVOKE_SESSIONS",
                Json::Value{}));
        });
    callback(response);
}

void AdminController::anonymizeMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireVerifiedMfa(context);
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            return jsonResponse(application::AdminService::updateMemberState(
                context, pathParameter(request, "id"), "ANONYMIZE", body));
        });
    callback(response);
}

void AdminController::listInvitations(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(
                application::MemberLifecycleService::listInvitations(context));
        });
    callback(response);
}

void AdminController::createInvitation(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            if (requestsPrivilegedRole(body))
                requireVerifiedMfa(context);
            return jsonResponse(
                application::MemberLifecycleService::createInvitation(context,
                                                                      body),
                201);
        });
    callback(response);
}

void AdminController::revokeInvitation(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(
                application::MemberLifecycleService::revokeInvitation(
                    context, pathParameter(request, "id")));
        });
    callback(response);
}

void AdminController::createRecovery(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            return jsonResponse(
                application::MemberLifecycleService::createRecovery(
                    context, pathParameter(request, "id"), body),
                201);
        });
    callback(response);
}

void AdminController::resetMemberPassword(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            Json::Value body(Json::objectValue);
            if (!request->body().empty())
            {
                requireJsonContentType(request);
                body = jsonBody(request);
            }
            return jsonResponse(
                application::MemberLifecycleService::resetMemberPassword(
                    context, pathParameter(request, "id"), body),
                201);
        });
    callback(response);
}

}  // namespace dcms::web
