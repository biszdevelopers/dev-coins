#include <gtest/gtest.h>

#include "domain/game/BuildLab.h"

#include <string>
#include <vector>

namespace {

Json::Value scenario()
{
    Json::Value value;
    value["rules"]["max_turns"] = 6;
    value["rules"]["action_points"] = 3;
    value["rules"]["hand_size"] = 4;
    value["initial"]["stability"] = 60;
    value["initial"]["technical_debt"] = 1;
    value["initial"]["test_coverage"] = 20;
    value["initial"]["compute"] = 8;
    value["initial"]["memory"] = 8;
    value["initial"]["insight"] = 0;
    Json::Value component;
    component["id"] = "api";
    component["name"] = "API";
    component["stability"] = 60;
    component["critical"] = true;
    value["components"].append(component);
    Json::Value defect;
    defect["id"] = "race";
    defect["component"] = "api";
    defect["kind"] = "BUG";
    defect["name"] = "Shared counter race";
    defect["critical"] = true;
    value["defects"].append(defect);
    Json::Value objective;
    objective["id"] = "stability";
    objective["text"] = "Restore stability";
    objective["type"] = "STABILITY_AT_LEAST";
    objective["value"] = 80;
    objective["points"] = 50;
    objective["required"] = true;
    value["objectives"].append(objective);
    Json::Value discover;
    discover["id"] = "cause";
    discover["text"] = "Find the race";
    discover["type"] = "DISCOVER_CRITICAL";
    discover["points"] = 25;
    discover["required"] = true;
    value["objectives"].append(discover);
    Json::Value verify;
    verify["id"] = "verify";
    verify["text"] = "Verify the fix";
    verify["type"] = "VERIFY_FIX";
    verify["points"] = 25;
    verify["required"] = true;
    value["objectives"].append(verify);
    return value;
}

std::vector<std::string> deck()
{
    return {"debugger", "patch", "regression_test", "load_balancer",
            "code_review", "refactor", "backup", "pair_programming",
            "integration_test", "profiler", "threat_model", "documentation"};
}

}  // namespace

TEST(BuildLabTest, StartsWithHandAndActionPoints)
{
    auto state = dcms::domain::newSessionState(
        scenario(), deck(), {"member-1"}, 42);
    EXPECT_EQ(state["turn"].asInt(), 1);
    EXPECT_EQ(state["action_points"].asInt(), 3);
    EXPECT_EQ(state["hand"].size(), 4);
    EXPECT_EQ(state["deck"].size(), 8);
    EXPECT_FALSE(state["completed"].asBool());
}

TEST(BuildLabTest, PublicStateHidesUndiscoveredDefects)
{
    auto state = dcms::domain::newSessionState(
        scenario(), deck(), {"member-1"}, 42);
    const auto visible = dcms::domain::publicState(state);
    EXPECT_EQ(visible["defects"].size(), 0);
    EXPECT_EQ(visible["hidden_defects"].asInt(), 1);

    std::string error;
    ASSERT_TRUE(dcms::domain::applyCard(state, "debugger", "api", error));
    const auto revealed = dcms::domain::publicState(state);
    EXPECT_EQ(revealed["defects"].size(), 1);
    EXPECT_EQ(revealed["hidden_defects"].asInt(), 0);
}

TEST(BuildLabTest, DiagnoseRepairAndVerifyCompletesScenario)
{
    auto state = dcms::domain::newSessionState(
        scenario(), deck(), {"member-1"}, 42);
    std::string error;

    ASSERT_TRUE(dcms::domain::applyCard(state, "debugger", "api", error));
    ASSERT_TRUE(dcms::domain::applyCard(state, "patch", "race", error));
    ASSERT_TRUE(dcms::domain::applyCard(state, "regression_test", "race", error));
    EXPECT_TRUE(state["defects"][0]["fixed"].asBool());
    EXPECT_TRUE(state["defects"][0]["verified"].asBool());
    EXPECT_EQ(state["action_points"].asInt(), 0);

    dcms::domain::endTurn(state);
    EXPECT_EQ(state["turn"].asInt(), 2);
    ASSERT_TRUE(dcms::domain::applyCard(state, "load_balancer", "", error));
    EXPECT_TRUE(state["completed"].asBool());
    EXPECT_EQ(state["score"].asInt(), 100);
}

TEST(BuildLabTest, RejectsCardsOutsideTheHand)
{
    auto state = dcms::domain::newSessionState(
        scenario(), deck(), {"member-1"}, 42);
    std::string error;
    EXPECT_FALSE(dcms::domain::applyCard(state, "optimization", "", error));
    EXPECT_FALSE(error.empty());
}

TEST(BuildLabTest, EndTurnDrawsAndAdvances)
{
    auto state = dcms::domain::newSessionState(
        scenario(), deck(), {"member-1"}, 42);
    const auto handBefore = state["hand"].size();
    dcms::domain::endTurn(state);
    EXPECT_EQ(state["turn"].asInt(), 2);
    EXPECT_EQ(state["action_points"].asInt(), 3);
    EXPECT_EQ(state["hand"].size(), handBefore + 1);
}
