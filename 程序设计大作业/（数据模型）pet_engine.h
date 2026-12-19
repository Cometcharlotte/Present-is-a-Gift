#pragma once

#include "model.h"

#include <string>
#include <vector>

// 虚拟宠物的有限状态机与每回合行为结算。
//
// 状态：Idle（空闲）、Eating（进食）、Playing（玩耍）、Sleeping（睡眠）。
// 每个照料动作或“自主活动”都推进一个回合：
//   1. 上一回合的非空闲行为结束，状态先回到 Idle；
//   2. 用户直接动作强制进入对应状态；“自主活动”按优先级或评分策略选择状态；
//   3. 应用自然变化与行为效果，数值限制在 0..100；
//   4. 回合数 +1，生成一条行为记录。
class PetEngine {
public:
    static constexpr int kInitialHunger = 40;
    static constexpr int kInitialEnergy = 60;
    static constexpr int kInitialMood = 60;
    static constexpr int kHungerThreshold = 70;   // 饥饿值 >= 70 需要进食
    static constexpr int kEnergyThreshold = 30;   // 精力 <= 30 需要睡眠
    static constexpr int kMoodThreshold = 35;     // 情绪 <= 35 需要玩耍

    PetEngine(Pet pet, std::vector<BehaviorRecord> history = {});

    const Pet& pet() const { return pet_; }
    const std::vector<BehaviorRecord>& history() const { return history_; }

    static Pet makeInitialPet(const std::string& name,
                              const std::string& species,
                              BehaviorPolicy policy = BehaviorPolicy::Priority);

    // 执行一个回合。action 为 Feed/Play/Rest 时是用户指令；Auto 时按当前策略选行为。
    BehaviorRecord perform(ActionType action);

    // 仅预览当前属性在指定策略下会选什么行为，不修改宠物。
    static BehaviorSelection chooseBehavior(const Pet& pet, BehaviorPolicy policy);
    BehaviorSelection previewAuto() const;

    void setPolicy(BehaviorPolicy policy);
    void rename(const std::string& newName);
    void setSpecies(const std::string& newSpecies);
    void adjustAttributes(int hunger, int energy, int mood);

    static int clampAttribute(int value);
    static bool isValidAttribute(int value);

private:
    Pet pet_;
    std::vector<BehaviorRecord> history_;

    static BehaviorSelection chooseByPriority(int hunger, int energy, int mood);
    static BehaviorSelection chooseByScore(int hunger, int energy, int mood);
};
