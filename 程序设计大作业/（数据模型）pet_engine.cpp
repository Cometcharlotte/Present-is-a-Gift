#include "pet_engine.h"

#include "text_utils.h"

#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {

std::string numberText(int value) {
    return std::to_string(value);
}

std::string scoreText(double value) {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out << std::setprecision(2) << value;
    return out.str();
}

std::string joinNeeds(const std::vector<std::string>& needs) {
    std::ostringstream out;
    for (std::size_t i = 0; i < needs.size(); ++i) {
        if (i > 0) {
            out << "、";
        }
        out << needs[i];
    }
    return out.str();
}

void applyNaturalDrift(int& hungerDelta, int& energyDelta, int& moodDelta) {
    hungerDelta += 2;
    energyDelta -= 1;
    moodDelta -= 1;
}

void applyBehaviorEffect(PetState state, int& hungerDelta, int& energyDelta, int& moodDelta) {
    switch (state) {
    case PetState::Eating:
        hungerDelta -= 30;
        energyDelta += 2;
        moodDelta += 4;
        break;
    case PetState::Playing:
        hungerDelta += 10;
        energyDelta -= 15;
        moodDelta += 15;
        break;
    case PetState::Sleeping:
        hungerDelta += 2;
        energyDelta += 25;
        moodDelta += 2;
        break;
    case PetState::Idle:
        break;
    }
}

}  // namespace

PetEngine::PetEngine(Pet pet, std::vector<BehaviorRecord> history)
    : pet_(std::move(pet)), history_(std::move(history)) {}

int PetEngine::clampAttribute(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 100) {
        return 100;
    }
    return value;
}

bool PetEngine::isValidAttribute(int value) {
    return value >= 0 && value <= 100;
}

Pet PetEngine::makeInitialPet(const std::string& name,
                              const std::string& species,
                              BehaviorPolicy policy) {
    std::string error;
    if (!validatePetName(name, error)) {
        throw std::invalid_argument(error);
    }
    if (!validateSpecies(species, error)) {
        throw std::invalid_argument(error);
    }
    Pet pet;
    pet.name = trim(name);
    pet.species = trim(species);
    pet.hunger = kInitialHunger;
    pet.energy = kInitialEnergy;
    pet.mood = kInitialMood;
    pet.state = PetState::Idle;
    pet.policy = policy;
    pet.turn = 0;
    return pet;
}

BehaviorSelection PetEngine::chooseBehavior(const Pet& pet, BehaviorPolicy policy) {
    if (policy == BehaviorPolicy::Priority) {
        return chooseByPriority(pet.hunger, pet.energy, pet.mood);
    }
    return chooseByScore(pet.hunger, pet.energy, pet.mood);
}

BehaviorSelection PetEngine::previewAuto() const {
    return chooseBehavior(pet_, pet_.policy);
}

BehaviorSelection PetEngine::chooseByPriority(int hunger, int energy, int mood) {
    const bool hungry = hunger >= kHungerThreshold;
    const bool tired = energy <= kEnergyThreshold;
    const bool bored = mood <= kMoodThreshold;

    BehaviorSelection selection;
    selection.policy = BehaviorPolicy::Priority;

    std::vector<std::string> needs;
    if (hungry) {
        needs.push_back("饥饿 " + numberText(hunger) + "≥" + numberText(kHungerThreshold));
    }
    if (tired) {
        needs.push_back("精力 " + numberText(energy) + "≤" + numberText(kEnergyThreshold));
    }
    if (bored) {
        needs.push_back("情绪 " + numberText(mood) + "≤" + numberText(kMoodThreshold));
    }

    if (hungry) {
        selection.state = PetState::Eating;
    } else if (tired) {
        selection.state = PetState::Sleeping;
    } else if (bored) {
        selection.state = PetState::Playing;
    } else {
        selection.state = PetState::Idle;
    }

    std::ostringstream out;
    if (needs.empty()) {
        out << "未触发需求（饥饿<" << kHungerThreshold << "、精力>"
            << kEnergyThreshold << "、情绪>" << kMoodThreshold
            << "）；按优先级 → 空闲。";
    } else {
        out << "触发需求：" << joinNeeds(needs)
            << "；按优先级 进食>睡眠>玩耍>空闲 → " << petStateLabel(selection.state) << "。";
    }
    selection.reason = out.str();
    return selection;
}

BehaviorSelection PetEngine::chooseByScore(int hunger, int energy, int mood) {
    const double eatingScore = hunger >= kHungerThreshold
                                   ? static_cast<double>(hunger - kHungerThreshold + 1) * 1.0
                                   : 0.0;
    const double sleepingScore = energy <= kEnergyThreshold
                                     ? static_cast<double>(kEnergyThreshold - energy + 1) * 1.3
                                     : 0.0;
    const double playingScore = mood <= kMoodThreshold
                                    ? static_cast<double>(kMoodThreshold - mood + 1) * 1.1
                                    : 0.0;
    const double idleScore = 0.5;

    BehaviorSelection selection;
    selection.policy = BehaviorPolicy::Score;
    selection.state = PetState::Idle;
    double bestScore = idleScore;

    // 先检查 Eating、Sleeping、Playing，严格大于才替换；
    // 同分时自然保留优先级较高的状态。
    if (eatingScore > bestScore) {
        bestScore = eatingScore;
        selection.state = PetState::Eating;
    }
    if (sleepingScore > bestScore) {
        bestScore = sleepingScore;
        selection.state = PetState::Sleeping;
    }
    if (playingScore > bestScore) {
        bestScore = playingScore;
        selection.state = PetState::Playing;
    }

    std::ostringstream out;
    out << "评分：进食 " << scoreText(eatingScore)
        << "，睡眠 " << scoreText(sleepingScore)
        << "，玩耍 " << scoreText(playingScore)
        << "，空闲 " << scoreText(idleScore)
        << "；选最高 → " << petStateLabel(selection.state) << "。";
    selection.reason = out.str();
    return selection;
}

BehaviorRecord PetEngine::perform(ActionType action) {
    const PetState oldState = pet_.state;
    pet_.state = PetState::Idle;

    std::ostringstream reason;
    if (oldState != PetState::Idle) {
        reason << "上一回合[" << petStateLabel(oldState) << "]结束→空闲；";
    }

    PetState newState = PetState::Idle;
    switch (action) {
    case ActionType::Feed:
        newState = PetState::Eating;
        reason << "用户指令[喂食]→进食。";
        break;
    case ActionType::Play:
        newState = PetState::Playing;
        reason << "用户指令[玩耍]→玩耍。";
        break;
    case ActionType::Rest:
        newState = PetState::Sleeping;
        reason << "用户指令[休息]→睡眠。";
        break;
    case ActionType::Auto: {
        const BehaviorSelection selection = previewAuto();
        newState = selection.state;
        reason << selection.reason;
        break;
    }
    }

    int hungerDelta = 0;
    int energyDelta = 0;
    int moodDelta = 0;
    applyNaturalDrift(hungerDelta, energyDelta, moodDelta);
    applyBehaviorEffect(newState, hungerDelta, energyDelta, moodDelta);

    pet_.hunger = clampAttribute(pet_.hunger + hungerDelta);
    pet_.energy = clampAttribute(pet_.energy + energyDelta);
    pet_.mood = clampAttribute(pet_.mood + moodDelta);
    pet_.state = newState;
    ++pet_.turn;

    BehaviorRecord record;
    record.turn = pet_.turn;
    record.action = action;
    record.policy = pet_.policy;
    record.stateBefore = oldState;
    record.stateAfter = newState;
    record.hunger = pet_.hunger;
    record.energy = pet_.energy;
    record.mood = pet_.mood;
    record.reason = reason.str();
    history_.push_back(record);
    return record;
}

void PetEngine::setPolicy(BehaviorPolicy policy) {
    pet_.policy = policy;
}

void PetEngine::rename(const std::string& newName) {
    std::string error;
    if (!validatePetName(newName, error)) {
        throw std::invalid_argument(error);
    }
    pet_.name = trim(newName);
}

void PetEngine::setSpecies(const std::string& newSpecies) {
    std::string error;
    if (!validateSpecies(newSpecies, error)) {
        throw std::invalid_argument(error);
    }
    pet_.species = trim(newSpecies);
}

void PetEngine::adjustAttributes(int hunger, int energy, int mood) {
    if (!isValidAttribute(hunger) || !isValidAttribute(energy) || !isValidAttribute(mood)) {
        throw std::invalid_argument("属性必须在 0..100 之间");
    }
    pet_.hunger = hunger;
    pet_.energy = energy;
    pet_.mood = mood;
    // 人工调整属性不是行为回合；当前行为重置为空闲，避免显示与属性不一致的旧状态。
    pet_.state = PetState::Idle;
}
