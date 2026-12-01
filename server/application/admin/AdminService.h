#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

class AdminService
{
  public:
    static Json::Value listMembers(const AuthContext& context);

    static Json::Value createMember(const AuthContext& context,
                                    const Json::Value& body);

    static Json::Value updateMemberState(const AuthContext& context,
                                         const std::string& memberId,
                                         const std::string& action,
                                         const Json::Value& body);

    static Json::Value listDisclosures();

    static Json::Value publishDisclosure(const AuthContext& context,
                                         const Json::Value& body);

    static Json::Value fileComplaint(const AuthContext& context,
                                     const Json::Value& body);

    static Json::Value listComplaints(const AuthContext& context,
                                      int limit,
                                      int offset);

    static Json::Value resolveComplaint(const AuthContext& context,
                                        const std::string& complaintId,
                                        const Json::Value& body);
};

}  // namespace dcms::application
