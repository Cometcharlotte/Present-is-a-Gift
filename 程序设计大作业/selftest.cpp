#include "selftest.h"

#include "model.h"
#include "pet_engine.h"
#include "pet_store.h"
#include "text_utils.h"

#include <chrono>
#include <filesystem>
#include <sstream>
#include <stdexcept>

namespace {

struct CheckBuilder {
    std::vector<SelfTestCheck> checks;

    void add(const std::string& name, bool passed, const std::string& detail) {
        checks.push_back({name, passed, detail});
    }
};

Pet makePet(const std::string& name,
            const std::string& species,
            int hunger,
            int energy,
            int mood,
            BehaviorPolicy policy = BehaviorPolicy::Priority) {
    Pet pet = PetEngine::makeInitialPet(name, species, policy);
    pet.hunger = hunger;
    pet.energy = energy;
    pet.mood = mood;
    pet.state = PetState::Idle;
    pet.turn = 0;
    return pet;
}

bool samePet(const Pet& a, const Pet& b) {
    return a.name == b.name && a.species == b.species &&
           a.hunger == b.hunger && a.energy == b.energy && a.mood == b.mood &&
           a.state == b.state && a.policy == b.policy && a.turn == b.turn;
}

bool sameRecord(const BehaviorRecord& a, const BehaviorRecord& b) {
    return a.turn == b.turn && a.action == b.action && a.policy == b.policy &&
           a.stateBefore == b.stateBefore && a.stateAfter == b.stateAfter &&
           a.hunger == b.hunger && a.energy == b.energy && a.mood == b.mood &&
           a.reason == b.reason;
}

bool sameHistory(const std::vector<BehaviorRecord>& a, const std::vector<BehaviorRecord>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!sameRecord(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

std::string attributesText(const Pet& pet) {
    std::ostringstream out;
    out << pet.hunger << "/" << pet.energy << "/" << pet.mood;
    return out.str();
}

}  // namespace

SelfTestReport runSelfTests() {
    CheckBuilder builder;

    // 1. 初始档案。
    {
        Pet pet = PetEngine::makeInitialPet("测试宠物", "猫");
        builder.add("创建初始宠物",
                    pet.hunger == 40 && pet.energy == 60 && pet.mood == 60 &&
                        pet.state == PetState::Idle && pet.turn == 0 &&
                        pet.policy == BehaviorPolicy::Priority,
                    "初始属性：" + attributesText(pet) + "，状态空闲，回合 0，策略优先级");
    }

    // 2. 单次喂食和状态转换。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        const BehaviorRecord record = engine.perform(ActionType::Feed);
        builder.add("喂食更新属性并进入进食状态",
                    record.stateBefore == PetState::Idle &&
                        record.stateAfter == PetState::Eating &&
                        record.hunger == 12 && record.energy == 61 && record.mood == 63 &&
                        engine.pet().turn == 1 && engine.history().size() == 1,
                    "40/60/60 → 12/61/63，回合 1，状态 Eating");
    }

    // 3. 连续喂食：验证饥饿下限和精力/情绪上限。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        for (int i = 0; i < 5; ++i) {
            engine.perform(ActionType::Feed);
        }
        const BehaviorRecord last = engine.history().back();
        builder.add("连续喂食 5 次",
                    last.hunger == 0 && last.energy == 65 && last.mood == 75 &&
                        last.stateAfter == PetState::Eating && engine.pet().turn == 5,
                    "最终属性：0/65/75，仍为进食状态；饥饿不低于 0");
    }

    // 4. 连续玩耍：验证情绪上限、精力下限和饥饿上限。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        for (int i = 0; i < 5; ++i) {
            engine.perform(ActionType::Play);
        }
        const BehaviorRecord last = engine.history().back();
        builder.add("连续玩耍 5 次",
                    last.hunger == 100 && last.energy == 0 && last.mood == 100 &&
                        last.stateAfter == PetState::Playing,
                    "最终属性：100/0/100，达到上/下限并保持合法");
    }

    // 5. 连续休息：验证精力上限。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        for (int i = 0; i < 3; ++i) {
            engine.perform(ActionType::Rest);
        }
        const BehaviorRecord last = engine.history().back();
        builder.add("连续休息 3 次",
                    last.hunger == 52 && last.energy == 100 && last.mood == 63 &&
                        last.stateAfter == PetState::Sleeping,
                    "最终属性：52/100/63，精力上限被正确截断");
    }

    // 6. 自动策略：没有需求时选择空闲。
    {
        PetEngine priorityEngine(PetEngine::makeInitialPet("测试宠物", "猫"));
        const BehaviorRecord priorityRecord = priorityEngine.perform(ActionType::Auto);
        PetEngine scoreEngine(PetEngine::makeInitialPet("测试宠物", "猫", BehaviorPolicy::Score));
        const BehaviorRecord scoreRecord = scoreEngine.perform(ActionType::Auto);
        builder.add("无需求时自动选择空闲",
                    priorityRecord.stateAfter == PetState::Idle &&
                        scoreRecord.stateAfter == PetState::Idle &&
                        priorityRecord.reason.find("空闲") != std::string::npos,
                    "初始 40/60/60 不触发任何阈值，两种策略都选择 Idle");
    }

    // 7-9. 单一需求在两种策略下均能触发对应行为。
    {
        PetEngine hungry(PetEngine::makeInitialPet("测试宠物", "猫", BehaviorPolicy::Score));
        hungry.adjustAttributes(80, 60, 60);
        const BehaviorRecord record = hungry.perform(ActionType::Auto);
        builder.add("仅饥饿触发进食",
                    record.stateAfter == PetState::Eating &&
                        record.hunger == 52 && record.reason.find("评分") != std::string::npos,
                    "80/60/60 → 进食，最终 52/61/63");
    }
    {
        PetEngine tired(PetEngine::makeInitialPet("测试宠物", "猫"));
        tired.adjustAttributes(40, 20, 60);
        const BehaviorRecord record = tired.perform(ActionType::Auto);
        builder.add("仅低精力触发睡眠",
                    record.stateAfter == PetState::Sleeping &&
                        record.energy == 44 && record.reason.find("优先级") != std::string::npos,
                    "40/20/60 → 睡眠，最终 44/44/61");
    }
    {
        PetEngine bored(PetEngine::makeInitialPet("测试宠物", "猫", BehaviorPolicy::Score));
        bored.adjustAttributes(40, 60, 20);
        const BehaviorRecord record = bored.perform(ActionType::Auto);
        builder.add("仅低情绪触发玩耍",
                    record.stateAfter == PetState::Playing &&
                        record.mood == 34 && record.reason.find("评分") != std::string::npos,
                    "40/60/20 → 玩耍，最终 52/44/34");
    }

    // 10. 又饿又困：优先级策略选择进食。
    Pet priorityHungryTired = makePet("测试宠物", "猫", 80, 20, 60, BehaviorPolicy::Priority);
    PetEngine priorityEngine(priorityHungryTired);
    const BehaviorRecord priorityRecord = priorityEngine.perform(ActionType::Auto);
    builder.add("又饿又困：优先级策略选择进食",
                priorityRecord.stateAfter == PetState::Eating &&
                    priorityRecord.hunger == 52 && priorityRecord.energy == 21 &&
                    priorityRecord.mood == 63 &&
                    priorityRecord.reason.find("触发需求") != std::string::npos &&
                    priorityRecord.reason.find("饥饿") != std::string::npos &&
                    priorityRecord.reason.find("精力") != std::string::npos &&
                    priorityRecord.reason.find("优先级") != std::string::npos,
                "80/20/60 同时满足饥饿和低精力；按优先级 进食>睡眠 选择 Eating");

    // 11. 又饿又困：评分策略选择睡眠。
    Pet scoreHungryTired = makePet("测试宠物", "猫", 80, 20, 60, BehaviorPolicy::Score);
    PetEngine scoreEngine(scoreHungryTired);
    const BehaviorRecord scoreRecord = scoreEngine.perform(ActionType::Auto);
    builder.add("又饿又困：评分策略选择睡眠",
                scoreRecord.stateAfter == PetState::Sleeping &&
                    scoreRecord.hunger == 84 && scoreRecord.energy == 44 &&
                    scoreRecord.mood == 61 &&
                    scoreRecord.reason.find("评分") != std::string::npos &&
                    scoreRecord.reason.find("14.30") != std::string::npos &&
                    scoreRecord.reason.find("11.00") != std::string::npos,
                "同属性评分：睡眠 14.30 > 进食 11.00，选择 Sleeping");

    // 12. 状态转换：进食后执行玩耍，状态链为 Eating → Idle → Playing。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        engine.perform(ActionType::Feed);
        const BehaviorRecord record = engine.perform(ActionType::Play);
        builder.add("回合间状态转换",
                    record.stateBefore == PetState::Eating &&
                        record.stateAfter == PetState::Playing &&
                        record.reason.find("上一回合[进食]结束") != std::string::npos &&
                        record.reason.find("用户指令[玩耍]") != std::string::npos,
                    "状态链：Idle→Eating→Idle→Playing，原因文本明确记录前一行为结束");
    }

    // 13. 属性边界工具。
    builder.add("属性上下限截断",
                PetEngine::clampAttribute(-10) == 0 &&
                    PetEngine::clampAttribute(0) == 0 &&
                    PetEngine::clampAttribute(100) == 100 &&
                    PetEngine::clampAttribute(120) == 100,
                "clamp(-10)=0，clamp(120)=100，合法区间 0..100");

    // 14. 相同初始状态和操作序列的一致性。
    {
        PetEngine first(PetEngine::makeInitialPet("测试宠物", "猫", BehaviorPolicy::Score));
        PetEngine second(PetEngine::makeInitialPet("测试宠物", "猫", BehaviorPolicy::Score));
        const std::vector<ActionType> actions = {
            ActionType::Feed, ActionType::Play, ActionType::Auto,
            ActionType::Rest, ActionType::Auto
        };
        for (ActionType action : actions) {
            first.perform(action);
            second.perform(action);
        }
        builder.add("相同输入的操作结果一致",
                    samePet(first.pet(), second.pet()) &&
                        sameHistory(first.history(), second.history()),
                    "两份独立引擎执行 Feed/Play/Auto/Rest/Auto 后属性和 5 条记录完全相同");
    }

    // 15-16. 保存、重新加载和继续操作。
    {
        std::error_code ec;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::filesystem::path tempDir =
            std::filesystem::temp_directory_path(ec) /
            ("virtual_pet_selftest_" + std::to_string(stamp));
        bool roundTripOk = false;
        bool continueOk = false;
        std::string detail = "临时目录/文件写入失败：" + ec.message();

        if (!ec) {
            std::filesystem::create_directories(tempDir, ec);
        }
        if (!ec) {
            try {
                PetEngine engine(PetEngine::makeInitialPet("存档宠物", "猫"));
                engine.perform(ActionType::Feed);
                engine.perform(ActionType::Auto);
                engine.perform(ActionType::Play);

                PetStore store(tempDir.string());
                store.save(engine.pet(), engine.history());

                Pet loadedPet;
                std::vector<BehaviorRecord> loadedHistory;
                const PetLoadReport report = store.load(loadedPet, loadedHistory);

                roundTripOk = report.petFound && report.historyFound &&
                              report.historyLoaded == 3 &&
                              samePet(loadedPet, engine.pet()) &&
                              sameHistory(loadedHistory, engine.history());

                PetEngine loadedEngine(loadedPet, loadedHistory);
                engine.perform(ActionType::Rest);
                loadedEngine.perform(ActionType::Rest);
                continueOk = samePet(loadedEngine.pet(), engine.pet()) &&
                             sameHistory(loadedEngine.history(), engine.history());

                detail = "3 条记录与属性读回一致；读档后继续执行 Rest，两边结果一致";
            } catch (const std::exception& error) {
                detail = std::string("临时存档测试异常：") + error.what();
            }
            std::filesystem::remove_all(tempDir, ec);
        }

        builder.add("保存后重新加载一致", roundTripOk, detail);
        builder.add("读档后继续操作一致", continueOk, detail);
    }

    // 17. 非法档案/记录校验。
    {
        Pet invalidPet = PetEngine::makeInitialPet("测试宠物", "猫");
        invalidPet.hunger = 101;
        std::string error;
        const bool petRejected = !PetStore::validatePet(invalidPet, error);

        BehaviorRecord invalidRecord;
        invalidRecord.turn = 1;
        invalidRecord.hunger = 40;
        invalidRecord.energy = 60;
        invalidRecord.mood = 60;
        invalidRecord.reason = "";
        const bool recordRejected = !PetStore::validateRecord(invalidRecord, error);

        builder.add("非法档案与记录被拒绝",
                    petRejected && recordRejected,
                    "属性 101 的宠物档案、原因为空的行为记录均被校验器拒绝");
    }

    // 18. 名称校验。
    {
        std::string error;
        const bool emptyRejected = !validatePetName("   ", error);
        const bool tooLongRejected = !validatePetName(std::string(41, 'a'), error);
        const bool validAccepted = validatePetName("豆豆", error);
        builder.add("宠物名称校验",
                    emptyRejected && tooLongRejected && validAccepted,
                    "空名称和超长名称被拒绝，正常中文名称通过");
    }

    // ===== 以下为“效果不理想/已知限制”案例，不计入正确性通过数 =====
    std::vector<SelfTestKnownIssue> knownIssues;

    // 案例 1：饥饿值已经为 0 时仍可继续喂食，且精力和情绪继续上升。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        for (int i = 0; i < 40; ++i) {
            engine.perform(ActionType::Feed);
        }
        std::ostringstream observed;
        observed << "从初始 40/60/60 连续喂食 40 次后属性为 "
                 << engine.pet().hunger << "/" << engine.pet().energy << "/"
                 << engine.pet().mood
                 << "（饥饿 0，精力/情绪达到 100）；饥饿已为 0 的回合仍然可以继续喂食并提升精力和情绪。";
        knownIssues.push_back({
            "过度喂食没有惩罚",
            observed.str(),
            "喂食动作只受上下限截断，不检查饥饿是否已经为 0，也没有超量喂食的负面效果。"
            "这会让玩家可以通过反复喂食把精力和情绪刷到 100，真实感不足。"
            "可在引擎中增加超量喂食惩罚（如情绪下降、健康下降）或限制为饥饿值达到阈值时才有效。"
        });
    }

    // 案例 2：宠物没有被动时间；只有操作才会推进回合。
    knownIssues.push_back({
        "没有被动时间推进",
        "属性只在执行喂食、玩耍、休息或自主活动时变化；查看状态、停留、退出再进入都不会推进回合，"
        "宠物不会因为现实时间过去而自动变饿或掉精力。",
        "这是回合制教学模型的简化，不是后台线程/实时模拟。如果验收要求“放置一段时间后也变化”，"
        "就需要增加计时器、按时间推进的 tick 或显式的“等待一回合”操作。"
    });

    // 案例 3：行为状态只维持一个回合，下一回合开始先回到空闲。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        engine.perform(ActionType::Feed);
        const BehaviorRecord record = engine.perform(ActionType::Play);
        std::ostringstream observed;
        observed << "喂食后状态为 [" << petStateLabel(record.stateBefore)
                 << "]，执行玩耍后状态先回到空闲再进入 [" << petStateLabel(record.stateAfter)
                 << "]；没有“连续睡觉到精力恢复”或“吃到一半继续吃”的持续状态。";
        knownIssues.push_back({
            "行为状态只维持一个回合",
            observed.str(),
            "当前状态机把每个行为视为一个回合的瞬时动作，下一回合开始自动结束上一行为。"
            "优点是状态转换简单、可预测；不足是睡眠/进食/玩耍没有多回合持续性，"
            "需要用户重复操作或让宠物在自主活动时再次选中同一状态。"
            "若要支持持续状态，应增加“继续当前行为”或按能量/饥饿阈值自动保持状态的转移。"
        });
    }

    // 案例 4：双需求下优先级策略与评分策略结论不同。
    {
        Pet priorityPet = makePet("测试宠物", "猫", 80, 20, 60, BehaviorPolicy::Priority);
        Pet scorePet = makePet("测试宠物", "猫", 80, 20, 60, BehaviorPolicy::Score);
        const BehaviorSelection priority = PetEngine::chooseBehavior(priorityPet, BehaviorPolicy::Priority);
        const BehaviorSelection score = PetEngine::chooseBehavior(scorePet, BehaviorPolicy::Score);
        std::ostringstream observed;
        observed << "同一属性 80/20/60 且饥饿、精力同时触发时：优先级策略选择 ["
                 << petStateLabel(priority.state) << "]，评分策略选择 ["
                 << petStateLabel(score.state) << "]。";
        knownIssues.push_back({
            "两种策略在双需求时结论不同",
            observed.str(),
            "优先级策略固定按“进食>睡眠>玩耍>空闲”选择，评分策略按权重计算后选最高分。"
            "评分权重（1.0/1.3/1.1）是手工设定的，没有经过长期行为平衡验证；"
            "因此同一状态下两种策略可能给出不同结论，哪种更“正确”取决于设计目标。"
            "后续可以根据玩家反馈调整权重，或加入互动偏好/历史因子。"
        });
    }

    // 案例 5：人工属性调整不写入历史，当前属性与上一条历史原因可能脱节。
    {
        PetEngine engine(PetEngine::makeInitialPet("测试宠物", "猫"));
        engine.perform(ActionType::Auto);  // 未触发需求，回合 1，历史 1 条
        const int turnBefore = engine.pet().turn;
        engine.adjustAttributes(80, 20, 60);
        const BehaviorSelection afterAdjust = engine.previewAuto();
        std::ostringstream observed;
        observed << "先自主活动（未触发需求，回合 " << turnBefore << "），再通过设置把属性调整为 "
                 << "80/20/60：回合仍为 " << engine.pet().turn << "，历史仍为 "
                 << engine.history().size() << " 条且最后一条原因仍是“未触发需求”，但当前属性已满足饥饿条件，"
                 << "自主活动预览为 [" << petStateLabel(afterAdjust.state) << "]。";
        knownIssues.push_back({
            "人工调整属性不会写入历史",
            observed.str(),
            "“调整属性”被定位为演示/测试工具，不推进回合、不追加行为记录，但会改变当前属性并把状态重置为空闲。"
            "因此当前属性/自动选择可能与上一条历史记录的原因不一致，统计也不包含调整后的数值。"
            "问题在于调试性修改绕过了行为日志；若要严格审计，应把调整作为特殊历史事件，或在正常模式禁用该功能。"
        });
    }

    // 案例 6：档案与历史是两个文件，缺失或部分写入时可能不一致。
    knownIssues.push_back({
        "宠物档案与历史可能不一致",
        "若只剩 pet.csv 而 history.csv 缺失，程序会发出警告但仍加载宠物（例如回合 4、状态空闲）；"
        "继续动作时会从第 5 回合开始记录，历史中缺少前 4 回合。"
        "另外保存时先写 pet.csv 再写 history.csv，若第二步失败，两个文件可能分别来自不同版本。",
        "加载端只对缺失历史、回合数不一致发出警告，不做自动修复；保存端跨文件不是事务，"
        "没有临时文件替换或备份。问题在于两份文件的一致性依赖正常退出和两次写入都成功。"
        "改进方向：原子写（先写临时文件再重命名）、双文件校验与恢复、或把档案和历史合并到一个文件/数据库。"
    });

    SelfTestReport report;
    report.checks = std::move(builder.checks);
    report.knownIssues = std::move(knownIssues);
    report.total = static_cast<int>(report.checks.size());
    for (const SelfTestCheck& check : report.checks) {
        if (check.passed) {
            ++report.passed;
        }
    }
    return report;
}

std::string formatSelfTestReport(const SelfTestReport& report) {
    std::ostringstream out;
    out << "虚拟宠物系统自测报告\n";
    out << "========================================\n";
    out << "结果：" << report.passed << "/" << report.total << " 项正确性自测通过\n";
    out << "另附：" << report.knownIssues.size()
        << " 个效果不理想或已知限制案例（不计入上面的通过数，见文末）\n";
    out << "用例类型：初始档案、连续喂食、属性上下限、状态转换、优先级/评分策略、确定性、存档读档\n\n";

    for (const SelfTestCheck& check : report.checks) {
        out << (check.passed ? "[通过] " : "[失败] ") << check.name;
        if (!check.detail.empty()) {
            out << " —— " << check.detail;
        }
        out << "\n";
    }
    out << "\n";

    if (!report.knownIssues.empty()) {
        out << "[效果不理想 / 易出错案例]（以下不是正确性自测失败）\n";
        out << "这些案例记录当前实现或策略的局限，问题所在和可复现现象一并列出：\n\n";
        for (std::size_t i = 0; i < report.knownIssues.size(); ++i) {
            const SelfTestKnownIssue& issue = report.knownIssues[i];
            out << (i + 1) << ". " << issue.title << "\n";
            out << "   现象：" << issue.observed << "\n";
            out << "   问题所在：" << issue.problem << "\n\n";
        }
    }

    if (report.passed == report.total) {
        out << "结论：正确性自测全部通过；上述效果不理想案例和已知限制仍需在报告中说明，"
               "不等于系统没有任何局限。\n";
    } else {
        out << "结论：存在正确性自测失败用例，请检查状态机、属性结算或文件读写。\n";
    }
    return out.str();
}
