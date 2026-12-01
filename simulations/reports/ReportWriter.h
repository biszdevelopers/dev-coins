#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <json/json.h>

#include "simulations/model/Economy.h"

namespace dcms::sim {

class ReportWriter
{
public:
    static bool writeScenario(const SimulationResult& result,
                              const std::string& directory,
                              std::string& error);

    static bool writeSummary(const std::vector<SimulationResult>& results,
                             std::uint64_t seed,
                             const std::string& directory,
                             std::string& error);

    static std::string scenarioMarkdown(const SimulationResult& result);
    static std::string summaryMarkdown(
        const std::vector<SimulationResult>& results,
        std::uint64_t seed);

    static Json::Value scenarioJson(const SimulationResult& result);
    static Json::Value summaryJson(
        const std::vector<SimulationResult>& results,
        std::uint64_t seed);

    static std::string scenarioBaseName(const SimulationResult& result);
};

}  // namespace dcms::sim
