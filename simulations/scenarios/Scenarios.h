#pragma once

#include <string>
#include <vector>

#include "simulations/model/Economy.h"

namespace dcms::sim {

struct ScenarioDefinition
{
    std::string name;
    std::string summary;
    EconomyConfig config;
};

std::vector<ScenarioDefinition> buildScenarios();
bool findScenario(const std::string& name, ScenarioDefinition& out);
std::vector<std::string> scenarioNames();

}  // namespace dcms::sim
