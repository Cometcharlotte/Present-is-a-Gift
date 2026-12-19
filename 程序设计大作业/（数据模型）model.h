#pragma once

#include <optional>
#include <string>
#include <vector>

// 有限状态机的四个行为状态。
enum class PetState {
    Idle,
    Eating,
    Playing,
    Sleeping
};

// 每回合可以由用户直接执行的照料动作，或让宠物按策略自主选择行为。
enum class ActionType {
    Feed,
    Play,
    Rest,
    Auto
};

// 自主行为选择策略：固定优先次序或属性评分。
enum class BehaviorPolicy {
    Priority,
    Score
};

std::string petStateCode(PetState state);
std::optional<PetState> petStateFromCode(const std::string& code);
std::string petStateLabel(PetState state);

std::string actionCode(ActionType action);
std::optional<ActionType> actionFromCode(const std::string& code);
std::string actionLabel(ActionType action);

std::string policyCode(BehaviorPolicy policy);
std::optional<BehaviorPolicy> policyFromCode(const std::string& code);
std::string policyLabel(BehaviorPolicy policy);

// 宠物档案。
struct Pet {
    std::string name;
    std::string species;
    int hunger = 40;  // 0..100，越高越饿
    int energy = 60;  // 0..100，越高越有精力
    int mood = 60;    // 0..100，越高越开心
    PetState state = PetState::Idle;
    BehaviorPolicy policy = BehaviorPolicy::Priority;
    int turn = 0;
};

// 一次回合的行为记录。
struct BehaviorRecord {
    int turn = 0;
    ActionType action = ActionType::Auto;
    BehaviorPolicy policy = BehaviorPolicy::Priority;
    PetState stateBefore = PetState::Idle;
    PetState stateAfter = PetState::Idle;
    int hunger = 0;
    int energy = 0;
    int mood = 0;
    std::string reason;
};

// 一次自主行为选择的结果（不修改宠物）。
struct BehaviorSelection {
    PetState state = PetState::Idle;
    BehaviorPolicy policy = BehaviorPolicy::Priority;
    std::string reason;
};
