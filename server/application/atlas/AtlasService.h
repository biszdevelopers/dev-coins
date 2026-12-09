#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class AtlasService
{
  public:
    static Json::Value overview(const AuthContext& context);

    static Json::Value completeChapter(const AuthContext& context,
                                       const std::string& chapterCode);

    static Json::Value listChallenges(const AuthContext& context);

    static Json::Value submitChallenge(const AuthContext& context,
                                       const std::string& challengeCode,
                                       const Json::Value& body);

    static Json::Value listSubmissions(const AuthContext& context,
                                       bool mineOnly,
                                       int limit);

    static Json::Value reviewSubmission(const AuthContext& context,
                                        const std::string& submissionId,
                                        const Json::Value& body);

    static Json::Value authoring(const AuthContext& context);
    static Json::Value saveRegion(const AuthContext& context,
                                  const Json::Value& body);
    static Json::Value saveChallenge(const AuthContext& context,
                                     const Json::Value& body);
    static Json::Value saveChapter(const AuthContext& context,
                                   const Json::Value& body);
    static Json::Value publish(const AuthContext& context,
                               const std::string& contentType,
                               const std::string& code);
};

}  // namespace dcms::application
