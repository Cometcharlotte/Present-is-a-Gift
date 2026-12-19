#include "model.h"

std::string petStateCode(PetState state) {
    switch (state) {
    case PetState::Idle:
        return "idle";
    case PetState::Eating:
        return "eating";
    case PetState::Playing:
        return "playing";
    case PetState::Sleeping:
        return "sleeping";
    }
    return "idle";
}

std::optional<PetState> petStateFromCode(const std::string& code) {
    if (code == "idle" || code == "IDLE") {
        return PetState::Idle;
    }
    if (code == "eating" || code == "EATING") {
        return PetState::Eating;
    }
    if (code == "playing" || code == "PLAYING") {
        return PetState::Playing;
    }
    if (code == "sleeping" || code == "SLEEPING") {
        return PetState::Sleeping;
    }
    return std::nullopt;
}

std::string petStateLabel(PetState state) {
    switch (state) {
    case PetState::Idle:
        return "空闲";
    case PetState::Eating:
        return "进食";
    case PetState::Playing:
        return "玩耍";
    case PetState::Sleeping:
        return "睡眠";
    }
    return "空闲";
}

std::string actionCode(ActionType action) {
    switch (action) {
    case ActionType::Feed:
        return "feed";
    case ActionType::Play:
        return "play";
    case ActionType::Rest:
        return "rest";
    case ActionType::Auto:
        return "auto";
    }
    return "auto";
}

std::optional<ActionType> actionFromCode(const std::string& code) {
    if (code == "feed" || code == "FEED") {
        return ActionType::Feed;
    }
    if (code == "play" || code == "PLAY") {
        return ActionType::Play;
    }
    if (code == "rest" || code == "REST") {
        return ActionType::Rest;
    }
    if (code == "auto" || code == "AUTO") {
        return ActionType::Auto;
    }
    return std::nullopt;
}

std::string actionLabel(ActionType action) {
    switch (action) {
    case ActionType::Feed:
        return "喂食";
    case ActionType::Play:
        return "玩耍";
    case ActionType::Rest:
        return "休息";
    case ActionType::Auto:
        return "自主活动";
    }
    return "自主活动";
}

std::string policyCode(BehaviorPolicy policy) {
    switch (policy) {
    case BehaviorPolicy::Priority:
        return "priority";
    case BehaviorPolicy::Score:
        return "score";
    }
    return "priority";
}

std::optional<BehaviorPolicy> policyFromCode(const std::string& code) {
    if (code == "priority" || code == "PRIORITY") {
        return BehaviorPolicy::Priority;
    }
    if (code == "score" || code == "SCORE") {
        return BehaviorPolicy::Score;
    }
    return std::nullopt;
}

std::string policyLabel(BehaviorPolicy policy) {
    switch (policy) {
    case BehaviorPolicy::Priority:
        return "优先级";
    case BehaviorPolicy::Score:
        return "评分";
    }
    return "优先级";
}
