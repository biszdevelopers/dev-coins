#pragma once

#include <string>
#include <vector>

namespace dcms::application {

struct FeatureDefinition
{
    std::string code;
    std::string label;
    std::string description;
    std::string category;
    bool canDisable{true};
    bool enabledByDefault{true};
    std::vector<std::string> prefixes;
};

const std::vector<FeatureDefinition>& featureDefinitions();
const FeatureDefinition* findFeature(const std::string& code);
const FeatureDefinition* featureForPath(const std::string& path);

}  // namespace dcms::application
