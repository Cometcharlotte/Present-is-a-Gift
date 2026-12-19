#include "console_ui.h"

#include "selftest.h"
#include "text_utils.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace {

bool readLineInput(const std::string& prompt, std::string& value) {
    std::cout << prompt;
    std::cout.flush();
    if (!std::getline(std::cin, value)) {
        std::cout << "\n";
        return false;
    }
    if (!value.empty() && value.back() == '\r') {
        value.pop_back();
    }
    return true;
}

bool readIntInput(const std::string& prompt, int& value) {
    while (true) {
        std::string line;
        if (!readLineInput(prompt, line)) {
            return false;
        }
        if (parseIntStrict(line, value)) {
            return true;
        }
        std::cout << "输入无效，请输入整数。\n";
    }
}

bool readIntInRange(const std::string& prompt, int low, int high, int& value) {
    while (true) {
        if (!readIntInput(prompt, value)) {
            return false;
        }
        if (value >= low && value <= high) {
            return true;
        }
        std::cout << "请输入 " << low << ".." << high << " 之间的整数。\n";
    }
}

std::string asciiLower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text;
}

bool confirm(const std::string& prompt) {
    std::string answer;
    if (!readLineInput(prompt, answer)) {
        return false;
    }
    const std::string value = asciiLower(trim(answer));
    return value == "y" || value == "yes" || value == "是" || value == "确认" || value == "1";
}

std::string bar(int value) {
    int filled = value / 10;
    if (filled < 0) {
        filled = 0;
    }
    if (filled > 10) {
        filled = 10;
    }
    return "[" + std::string(static_cast<std::size_t>(filled), '#') +
           std::string(static_cast<std::size_t>(10 - filled), '-') + "]";
}

std::string policySummary(BehaviorPolicy policy) {
    return policy == BehaviorPolicy::Priority ? "优先级" : "评分";
}

bool promptPetName(const std::string& prompt, bool allowCancel, std::string& name) {
    while (true) {
        std::string line;
        if (!readLineInput(prompt, line)) {
            return false;
        }
        name = trim(line);
        if (allowCancel && name == "0") {
            return false;
        }
        std::string error;
        if (validatePetName(name, error)) {
            return true;
        }
        std::cout << "名称无效：" << error << "\n";
    }
}

bool promptSpecies(const std::string& prompt, bool allowCancel, std::string& species) {
    while (true) {
        std::string line;
        if (!readLineInput(prompt, line)) {
            return false;
        }
        species = trim(line);
        if (allowCancel && species == "0") {
            return false;
        }
        std::string error;
        if (validateSpecies(species, error)) {
            return true;
        }
        std::cout << "物种无效：" << error << "\n";
    }
}

bool promptPolicy(bool allowCancel, BehaviorPolicy& policy) {
    std::cout << "\n行为决策策略：\n";
    std::cout << "  1. 优先级（进食 > 睡眠 > 玩耍 > 空闲）\n";
    std::cout << "  2. 评分（按饥饿、精力、情绪计算各行为得分，选最高分）\n";
    if (allowCancel) {
        std::cout << "  0. 取消\n";
    }
    while (true) {
        int choice = 0;
        if (!readIntInput("请选择：", choice)) {
            return false;
        }
        if (choice == 0 && allowCancel) {
            return false;
        }
        if (choice == 1) {
            policy = BehaviorPolicy::Priority;
            return true;
        }
        if (choice == 2) {
            policy = BehaviorPolicy::Score;
            return true;
        }
        std::cout << "请输入有效的策略编号。\n";
    }
}

std::string attributeChangeText(const Pet& before, const Pet& after) {
    std::ostringstream out;
    out << "饥饿 " << before.hunger << "→" << after.hunger
        << "，精力 " << before.energy << "→" << after.energy
        << "，情绪 " << before.mood << "→" << after.mood;
    return out.str();
}

}  // namespace

ConsoleUI::ConsoleUI(std::string dataDir,
                     std::string reportDir,
                     PetStore& store,
                     std::optional<Pet> initialPet,
                     std::vector<BehaviorRecord> history)
    : dataDir_(std::move(dataDir)),
      reportDir_(std::move(reportDir)),
      store_(store) {
    if (initialPet.has_value()) {
        engine_.emplace(*initialPet, std::move(history));
    }
}

void ConsoleUI::saveOnExit() {
    if (!engine_.has_value()) {
        return;
    }
    try {
        store_.save(engine_->pet(), engine_->history());
        std::cout << "退出前已保存宠物档案与行为历史。\n";
    } catch (const std::exception& error) {
        std::cout << "退出前保存失败：" << error.what() << "\n";
    }
}

void ConsoleUI::saveData() {
    if (!engine_.has_value()) {
        std::cout << "尚未创建宠物，没有可保存的数据。\n";
        return;
    }
    store_.save(engine_->pet(), engine_->history());
    std::cout << "已保存 " << dataDir_ << "/pet.csv 和 " << dataDir_ << "/history.csv。\n";
}

void ConsoleUI::printStatusSummary() const {
    if (!engine_.has_value()) {
        std::cout << "宠物：尚未创建\n";
        return;
    }
    const Pet& pet = engine_->pet();
    std::cout << "宠物：" << pet.name << "（" << pet.species << "） | 回合 " << pet.turn
              << " | 状态：" << petStateLabel(pet.state) << " | 策略：" << policyLabel(pet.policy)
              << "\n";
    std::cout << "属性：饥饿 " << pet.hunger << "，精力 " << pet.energy
              << "，情绪 " << pet.mood << "\n";
}

void ConsoleUI::showStatus() const {
    if (!engine_.has_value()) {
        std::cout << "尚未创建宠物。\n";
        return;
    }
    const Pet& pet = engine_->pet();
    const auto& history = engine_->history();

    std::cout << "\n---------- 宠物状态 ----------\n";
    std::cout << "名字：" << pet.name << "；物种：" << pet.species << "\n";
    std::cout << "回合：" << pet.turn << "；当前行为：" << petStateLabel(pet.state)
              << "；决策策略：" << policyLabel(pet.policy) << "\n";
    std::cout << "饥饿 " << bar(pet.hunger) << " " << pet.hunger << "/100（越高越饿）\n";
    std::cout << "精力 " << bar(pet.energy) << " " << pet.energy << "/100\n";
    std::cout << "情绪 " << bar(pet.mood) << " " << pet.mood << "/100\n";

    if (history.empty()) {
        std::cout << "触发原因：初始状态，尚无行为记录。\n";
    } else {
        const BehaviorRecord& last = history.back();
        std::cout << "最近一次行为（第 " << last.turn << " 回合，"
                  << petStateLabel(last.stateAfter) << "）：" << last.reason << "\n";
        if (last.turn != pet.turn || last.stateAfter != pet.state) {
            std::cout << "提示：当前行为与最近行为记录不完全对应（可能来自属性调整或初始状态）。\n";
        }
    }

    const BehaviorSelection preview = engine_->previewAuto();
    std::cout << "若现在执行“自主活动”（当前策略：" << policySummary(pet.policy) << "）："
              << petStateLabel(preview.state) << "\n";
    std::cout << "  原因：" << preview.reason << "\n";
}

bool ConsoleUI::createPetFlow() {
    std::cout << "\n---------- 创建宠物 ----------\n";
    std::string name;
    if (!promptPetName("宠物名称（必填，输入 0 取消）：", true, name)) {
        return false;
    }
    std::string species;
    if (!promptSpecies("宠物物种（如：猫、狗、兔子；输入 0 取消）：", true, species)) {
        return false;
    }
    BehaviorPolicy policy = BehaviorPolicy::Priority;
    if (!promptPolicy(true, policy)) {
        return false;
    }

    PetEngine newEngine(PetEngine::makeInitialPet(name, species, policy));
    store_.save(newEngine.pet(), newEngine.history());
    engine_ = std::move(newEngine);

    std::cout << "宠物创建成功：" << engine_->pet().name << "（" << engine_->pet().species
              << "），初始属性 40/60/60，状态空闲，策略 " << policyLabel(policy) << "。\n";
    return true;
}

int ConsoleUI::run() {
    if (!engine_.has_value()) {
        if (!createPetFlow()) {
            std::cout << "未创建宠物，程序结束。\n";
            return 0;
        }
    }

    while (true) {
        std::cout << "\n========================================\n";
        std::cout << "虚拟宠物系统（第 05 题）\n";
        std::cout << "数据目录：" << dataDir_ << "\n";
        printStatusSummary();
        std::cout << "  1. 喂食（推进一回合）\n";
        std::cout << "  2. 玩耍（推进一回合）\n";
        std::cout << "  3. 休息（推进一回合）\n";
        std::cout << "  4. 让宠物自主活动（推进一回合）\n";
        std::cout << "  5. 查看状态与触发原因\n";
        std::cout << "  6. 行为记录查询\n";
        std::cout << "  7. 统计\n";
        std::cout << "  8. 宠物设置（改名/物种/策略/属性/重新领养）\n";
        std::cout << "  9. 保存数据\n";
        std::cout << " 10. 规则自测\n";
        std::cout << "  0. 退出\n";

        int choice = 0;
        if (!readIntInput("请选择：", choice)) {
            std::cout << "输入结束，退出程序。\n";
            saveOnExit();
            return 0;
        }
        if (choice == 0) {
            saveOnExit();
            std::cout << "再见。\n";
            return 0;
        }
        try {
            switch (choice) {
            case 1:
                performAction(ActionType::Feed);
                break;
            case 2:
                performAction(ActionType::Play);
                break;
            case 3:
                performAction(ActionType::Rest);
                break;
            case 4:
                performAction(ActionType::Auto);
                break;
            case 5:
                showStatus();
                break;
            case 6:
                historyMenu();
                break;
            case 7:
                showStats();
                break;
            case 8:
                settingsMenu();
                break;
            case 9:
                saveData();
                break;
            case 10:
                runSelfTestTool();
                break;
            default:
                std::cout << "没有这个选项，请重新选择。\n";
                break;
            }
        } catch (const std::exception& error) {
            std::cout << "操作失败：" << error.what() << "\n";
            std::cout << "提示：文件可能未写入；请检查权限后使用“保存数据”。\n";
        }
    }
}

void ConsoleUI::performAction(ActionType action) {
    if (!engine_.has_value()) {
        std::cout << "尚未创建宠物。\n";
        return;
    }

    const Pet before = engine_->pet();
    const BehaviorRecord record = engine_->perform(action);
    const Pet& after = engine_->pet();

    std::cout << "\n---------- 第 " << record.turn << " 回合 ----------\n";
    std::cout << "动作：" << actionLabel(action) << "；策略：" << policyLabel(record.policy) << "\n";
    std::cout << "当前行为：" << petStateLabel(record.stateBefore) << " → "
              << petStateLabel(record.stateAfter) << "\n";
    if (record.action == ActionType::Auto) {
        std::cout << "行为选择（" << policyLabel(record.policy) << "）："
                  << petStateLabel(record.stateAfter) << "\n";
    }
    std::cout << "触发原因：" << record.reason << "\n";
    std::cout << "属性变化：" << attributeChangeText(before, after) << "\n";
    std::cout << "当前属性：饥饿 " << after.hunger << "，精力 " << after.energy
              << "，情绪 " << after.mood << "\n";

    store_.save(after, engine_->history());
    std::cout << "行为记录与宠物状态已保存（第 " << record.turn << " 回合）。\n";
}

void ConsoleUI::printHistoryRecord(const BehaviorRecord& record) const {
    std::cout << "#" << record.turn << " | 动作：" << actionLabel(record.action)
              << " | 策略：" << policyLabel(record.policy)
              << " | 状态：" << petStateLabel(record.stateBefore) << "→"
              << petStateLabel(record.stateAfter)
              << " | 属性：" << record.hunger << "/" << record.energy << "/" << record.mood
              << "\n    原因：" << record.reason << "\n";
}

void ConsoleUI::listHistory(const std::vector<const BehaviorRecord*>& records,
                            const std::string& title) const {
    if (records.empty()) {
        std::cout << "没有符合条件的行为记录。\n";
        return;
    }
    std::cout << "\n" << title << "（共 " << records.size() << " 条）：\n";
    for (const BehaviorRecord* record : records) {
        printHistoryRecord(*record);
    }
}

void ConsoleUI::historyMenu() {
    if (!engine_.has_value()) {
        std::cout << "尚未创建宠物。\n";
        return;
    }
    while (true) {
        std::cout << "\n---------- 行为记录查询 ----------\n";
        std::cout << "  1. 列出全部行为记录\n";
        std::cout << "  2. 按回合编号查询\n";
        std::cout << "  3. 按动作筛选\n";
        std::cout << "  4. 按结果状态筛选\n";
        std::cout << "  5. 查看最近 N 条\n";
        std::cout << "  0. 返回\n";
        int choice = 0;
        if (!readIntInput("请选择：", choice)) {
            return;
        }
        if (choice == 0) {
            return;
        }
        if (engine_->history().empty()) {
            std::cout << "尚无行为记录。\n";
            continue;
        }
        switch (choice) {
        case 1: {
            std::vector<const BehaviorRecord*> all;
            for (const BehaviorRecord& record : engine_->history()) {
                all.push_back(&record);
            }
            listHistory(all, "全部行为记录");
            break;
        }
        case 2:
            queryHistoryByTurn();
            break;
        case 3:
            filterHistoryByAction();
            break;
        case 4:
            filterHistoryByState();
            break;
        case 5:
            showRecentHistory();
            break;
        default:
            std::cout << "没有这个选项。\n";
            break;
        }
    }
}

void ConsoleUI::queryHistoryByTurn() const {
    int turn = 0;
    if (!readIntInput("请输入回合编号（0 取消）：", turn)) {
        return;
    }
    if (turn == 0) {
        return;
    }
    for (const BehaviorRecord& record : engine_->history()) {
        if (record.turn == turn) {
            printHistoryRecord(record);
            return;
        }
    }
    std::cout << "未找到第 " << turn << " 回合的记录。\n";
}

void ConsoleUI::filterHistoryByAction() const {
    std::cout << "动作筛选：1 喂食 / 2 玩耍 / 3 休息 / 4 自主活动 / 0 取消\n";
    int choice = 0;
    if (!readIntInRange("请选择：", 0, 4, choice) || choice == 0) {
        return;
    }
    const ActionType action = choice == 1 ? ActionType::Feed :
                              (choice == 2 ? ActionType::Play :
                               (choice == 3 ? ActionType::Rest : ActionType::Auto));
    std::vector<const BehaviorRecord*> matches;
    for (const BehaviorRecord& record : engine_->history()) {
        if (record.action == action) {
            matches.push_back(&record);
        }
    }
    listHistory(matches, "动作[" + actionLabel(action) + "]的记录");
}

void ConsoleUI::filterHistoryByState() const {
    std::cout << "结果状态筛选：1 空闲 / 2 进食 / 3 玩耍 / 4 睡眠 / 0 取消\n";
    int choice = 0;
    if (!readIntInRange("请选择：", 0, 4, choice) || choice == 0) {
        return;
    }
    const PetState state = choice == 1 ? PetState::Idle :
                           (choice == 2 ? PetState::Eating :
                            (choice == 3 ? PetState::Playing : PetState::Sleeping));
    std::vector<const BehaviorRecord*> matches;
    for (const BehaviorRecord& record : engine_->history()) {
        if (record.stateAfter == state) {
            matches.push_back(&record);
        }
    }
    listHistory(matches, "结果状态[" + petStateLabel(state) + "]的记录");
}

void ConsoleUI::showRecentHistory() const {
    int count = 0;
    if (!readIntInRange("请输入最近 N 条（1..1000）：", 1, 1000, count)) {
        return;
    }
    const auto& history = engine_->history();
    const std::size_t start = history.size() > static_cast<std::size_t>(count)
                                  ? history.size() - static_cast<std::size_t>(count)
                                  : 0;
    std::vector<const BehaviorRecord*> recent;
    for (std::size_t i = start; i < history.size(); ++i) {
        recent.push_back(&history[i]);
    }
    listHistory(recent, "最近 " + std::to_string(recent.size()) + " 条行为记录");
}

void ConsoleUI::showStats() const {
    if (!engine_.has_value()) {
        std::cout << "尚未创建宠物。\n";
        return;
    }
    const Pet& pet = engine_->pet();
    const auto& history = engine_->history();

    std::array<int, 4> actionCounts = {0, 0, 0, 0};
    std::array<int, 4> stateCounts = {0, 0, 0, 0};
    std::array<int, 3> minValues = {101, 101, 101};
    std::array<int, 3> maxValues = {-1, -1, -1};
    std::array<int, 3> lowCounts = {0, 0, 0};
    std::array<int, 3> highCounts = {0, 0, 0};

    for (const BehaviorRecord& record : history) {
        const int actionIndex = record.action == ActionType::Feed ? 0 :
                                (record.action == ActionType::Play ? 1 :
                                 (record.action == ActionType::Rest ? 2 : 3));
        const int stateIndex = record.stateAfter == PetState::Idle ? 0 :
                               (record.stateAfter == PetState::Eating ? 1 :
                                (record.stateAfter == PetState::Playing ? 2 : 3));
        ++actionCounts[static_cast<std::size_t>(actionIndex)];
        ++stateCounts[static_cast<std::size_t>(stateIndex)];

        const int values[3] = {record.hunger, record.energy, record.mood};
        for (int i = 0; i < 3; ++i) {
            minValues[static_cast<std::size_t>(i)] =
                std::min(minValues[static_cast<std::size_t>(i)], values[i]);
            maxValues[static_cast<std::size_t>(i)] =
                std::max(maxValues[static_cast<std::size_t>(i)], values[i]);
            if (values[i] == 0) {
                ++lowCounts[static_cast<std::size_t>(i)];
            }
            if (values[i] == 100) {
                ++highCounts[static_cast<std::size_t>(i)];
            }
        }
    }

    std::cout << "\n[总体统计]\n";
    std::cout << "宠物：" << pet.name << "（" << pet.species << "），当前回合 " << pet.turn
              << "，当前状态 " << petStateLabel(pet.state) << "，策略 "
              << policyLabel(pet.policy) << "\n";
    std::cout << "行为记录：" << history.size() << " 条；当前属性：" << pet.hunger << "/"
              << pet.energy << "/" << pet.mood << "\n";
    if (history.empty()) {
        std::cout << "尚无行为历史，统计数据只有当前宠物档案。\n";
        return;
    }

    std::cout << "\n[动作次数]\n";
    std::cout << "喂食 " << actionCounts[0] << " 次；玩耍 " << actionCounts[1]
              << " 次；休息 " << actionCounts[2] << " 次；自主活动 " << actionCounts[3]
              << " 次。\n";
    std::cout << "\n[结果状态次数]\n";
    std::cout << "空闲 " << stateCounts[0] << " 次；进食 " << stateCounts[1]
              << " 次；玩耍 " << stateCounts[2] << " 次；睡眠 " << stateCounts[3]
              << " 次。\n";

    const char* names[3] = {"饥饿", "精力", "情绪"};
    std::cout << "\n[属性范围（行为历史）]\n";
    for (int i = 0; i < 3; ++i) {
        std::cout << names[i] << "：最低 " << minValues[static_cast<std::size_t>(i)]
                  << "，最高 " << maxValues[static_cast<std::size_t>(i)]
                  << "；触底(0) " << lowCounts[static_cast<std::size_t>(i)]
                  << " 次，触顶(100) " << highCounts[static_cast<std::size_t>(i)]
                  << " 次\n";
    }
    std::cout << "说明：统计基于行为历史；设置中的“调整属性”不推进回合、不写入历史，"
                 "因此不会进入上述范围统计。\n";
}

void ConsoleUI::changePolicy() {
    if (!engine_.has_value()) {
        return;
    }
    std::cout << "当前策略：" << policyLabel(engine_->pet().policy) << "。\n";
    BehaviorPolicy policy = engine_->pet().policy;
    if (!promptPolicy(true, policy)) {
        std::cout << "已取消。\n";
        return;
    }
    engine_->setPolicy(policy);
    store_.save(engine_->pet(), engine_->history());
    std::cout << "行为决策策略已切换为：" << policyLabel(policy)
              << "（不推进回合）。\n";
    comparePolicies();
}

void ConsoleUI::comparePolicies() const {
    if (!engine_.has_value()) {
        return;
    }
    const Pet& pet = engine_->pet();
    const BehaviorSelection priority = PetEngine::chooseBehavior(pet, BehaviorPolicy::Priority);
    const BehaviorSelection score = PetEngine::chooseBehavior(pet, BehaviorPolicy::Score);
    std::cout << "\n当前属性 " << pet.hunger << "/" << pet.energy << "/" << pet.mood
              << " 下，两种策略的自主行为选择：\n";
    std::cout << "  优先级：" << petStateLabel(priority.state) << "\n    原因："
              << priority.reason << "\n";
    std::cout << "  评分　：" << petStateLabel(score.state) << "\n    原因："
              << score.reason << "\n";
}

void ConsoleUI::renamePet() {
    if (!engine_.has_value()) {
        return;
    }
    std::cout << "当前名称：" << engine_->pet().name << "\n";
    std::string name;
    if (!promptPetName("新宠物名称（输入 0 取消）：", true, name)) {
        std::cout << "已取消。\n";
        return;
    }
    engine_->rename(name);
    store_.save(engine_->pet(), engine_->history());
    std::cout << "宠物名称已修改为：" << engine_->pet().name << "\n";
}

void ConsoleUI::changeSpecies() {
    if (!engine_.has_value()) {
        return;
    }
    std::cout << "当前物种：" << engine_->pet().species << "\n";
    std::string species;
    if (!promptSpecies("新物种（输入 0 取消）：", true, species)) {
        std::cout << "已取消。\n";
        return;
    }
    engine_->setSpecies(species);
    store_.save(engine_->pet(), engine_->history());
    std::cout << "宠物物种已修改为：" << engine_->pet().species << "\n";
}

void ConsoleUI::adjustAttributes() {
    if (!engine_.has_value()) {
        return;
    }
    const Pet& pet = engine_->pet();
    std::cout << "当前属性：饥饿 " << pet.hunger << "，精力 " << pet.energy
              << "，情绪 " << pet.mood << "\n";
    int hunger = 0;
    int energy = 0;
    int mood = 0;
    if (!readIntInRange("新饥饿值（0..100，0 最不饿）：", 0, 100, hunger) ||
        !readIntInRange("新精力值（0..100）：", 0, 100, energy) ||
        !readIntInRange("新情绪值（0..100）：", 0, 100, mood)) {
        return;
    }
    std::cout << "将把属性调整为 " << hunger << "/" << energy << "/" << mood
              << "；这会重置当前行为为空闲，不推进回合，也不写入行为历史。\n";
    if (!confirm("确认调整？(y/N)：")) {
        std::cout << "已取消。\n";
        return;
    }
    engine_->adjustAttributes(hunger, energy, mood);
    store_.save(engine_->pet(), engine_->history());
    std::cout << "属性已调整，当前行为已重置为空闲，回合数仍为 " << engine_->pet().turn << "。\n";
    comparePolicies();
}

void ConsoleUI::readoptPet() {
    if (!engine_.has_value()) {
        return;
    }
    std::cout << "重新领养会清空当前宠物档案和全部行为历史，且无法撤销。\n";
    if (!confirm("确认重新领养？(y/N)：")) {
        std::cout << "已取消。\n";
        return;
    }
    if (!createPetFlow()) {
        std::cout << "已取消，原宠物保持不变。\n";
    }
}

void ConsoleUI::settingsMenu() {
    while (true) {
        std::cout << "\n---------- 宠物设置 ----------\n";
        std::cout << "  1. 修改宠物名字\n";
        std::cout << "  2. 修改物种\n";
        std::cout << "  3. 切换行为决策策略\n";
        std::cout << "  4. 对比两种策略（当前属性）\n";
        std::cout << "  5. 调整属性（演示/测试用）\n";
        std::cout << "  6. 重新领养（清空记录）\n";
        std::cout << "  0. 返回\n";
        int choice = 0;
        if (!readIntInput("请选择：", choice)) {
            return;
        }
        switch (choice) {
        case 1:
            renamePet();
            break;
        case 2:
            changeSpecies();
            break;
        case 3:
            changePolicy();
            break;
        case 4:
            comparePolicies();
            break;
        case 5:
            adjustAttributes();
            break;
        case 6:
            readoptPet();
            break;
        case 0:
            return;
        default:
            std::cout << "没有这个选项。\n";
            break;
        }
    }
}

void ConsoleUI::runSelfTestTool() {
    std::cout << "\n正在运行规则与行为自测，请稍候...\n";
    std::cout.flush();
    const SelfTestReport report = runSelfTests();
    const std::string content = formatSelfTestReport(report);
    std::cout << "\n" << content;
    const std::filesystem::path path =
        std::filesystem::path(reportDir_) / "self_test.txt";
    std::string error;
    if (writeTextFile(path.string(), content, error)) {
        std::cout << "自测报告已保存：" << path.string() << "\n";
    } else {
        std::cout << "自测报告保存失败：" << error << "\n";
    }
}
