#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class EvidenceService
{
  public:
    static Json::Value createUpload(const AuthContext& context,
                                    const Json::Value& body);

    static Json::Value uploadChunk(const AuthContext& context,
                                   const std::string& uploadId,
                                   int index,
                                   const std::string& bytes);

    static Json::Value completeUpload(const AuthContext& context,
                                      const std::string& uploadId);

    static Json::Value cancelUpload(const AuthContext& context,
                                    const std::string& uploadId);

    static Json::Value list(const AuthContext& context,
                            const std::string& associationType,
                            const std::string& associationId,
                            int limit);

    struct Download
    {
        std::string filename;
        std::string contentType;
        std::string bytes;
    };

    static Download download(const AuthContext& context,
                             const std::string& evidenceId);

    static Json::Value review(const AuthContext& context,
                              const std::string& evidenceId,
                              const Json::Value& body);

    static Json::Value setRetention(const AuthContext& context,
                                    const std::string& evidenceId,
                                    const Json::Value& body);

    static int scanPending(const std::string& command, int limit = 20);

    static Json::Value collectGarbage();
};

}  // namespace dcms::application
