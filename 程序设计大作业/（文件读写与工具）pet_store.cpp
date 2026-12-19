#include "pet_store.h"

#include "pet_engine.h"
#include "text_utils.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>

namespace {

const std::vector<std::string> kPetHeader = {
    "name", "species", "hunger", "energy", "mood", "state", "policy", "turn"
};

const std::vector<std::string> kHistoryHeader = {
    "turn", "action", "policy", "state_before", "state_after",
    "hunger", "energy", "mood", "reason"
};

bool headerMatches(const std::vector<std::string>& row, const std::vector<std::string>& expected) {
    if (row.size() < expected.size()) {
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (row[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

}  // namespace

PetStore::PetStore(std::string dataDir) : dataDir_(std::move(dataDir)) {}

bool PetStore::validatePet(const Pet& pet, std::string& error) {
    error.clear();
    if (!validatePetName(pet.name, error)) {
        return false;
    }
    if (!validateSpecies(pet.species, error)) {
        return false;
    }
    if (!PetEngine::isValidAttribute(pet.hunger) ||
        !PetEngine::isValidAttribute(pet.energy) ||
        !PetEngine::isValidAttribute(pet.mood)) {
        error = "宠物属性必须在 0..100 之间";
        return false;
    }
    if (pet.turn < 0) {
        error = "回合数不能为负数";
        return false;
    }
    return true;
}

bool PetStore::validateRecord(const BehaviorRecord& record, std::string& error) {
    error.clear();
    if (record.turn <= 0) {
        error = "行为记录的回合号必须为正整数";
        return false;
    }
    if (!PetEngine::isValidAttribute(record.hunger) ||
        !PetEngine::isValidAttribute(record.energy) ||
        !PetEngine::isValidAttribute(record.mood)) {
        error = "行为记录的属性必须在 0..100 之间";
        return false;
    }
    if (record.reason.empty()) {
        error = "行为记录的触发原因为空";
        return false;
    }
    return true;
}

PetLoadReport PetStore::load(Pet& pet, std::vector<BehaviorRecord>& history) const {
    PetLoadReport report;
    history.clear();

    const std::filesystem::path dir(dataDir_);
    const std::filesystem::path petPath = dir / "pet.csv";
    const std::filesystem::path historyPath = dir / "history.csv";

    std::vector<std::vector<std::string>> rows;
    std::string error;
    bool found = false;

    // ----- pet.csv -----
    if (!readCsvFile(petPath.string(), rows, error, found)) {
        throw std::runtime_error("读取宠物档案失败：" + error);
    }
    report.petFound = found;
    if (found) {
        if (rows.empty()) {
            report.warnings.push_back("宠物档案文件为空");
            report.petFound = false;
        } else if (rows.size() < 2) {
            report.warnings.push_back("宠物档案缺少数据行");
            report.petFound = false;
        } else {
            if (!headerMatches(rows[0], kPetHeader)) {
                report.warnings.push_back("宠物档案表头不符合预期");
            }
            if (rows.size() > 2) {
                report.warnings.push_back("宠物档案包含多行数据，仅读取第一行");
            }

            const auto& row = rows[1];
            if (row.size() < kPetHeader.size()) {
                throw std::runtime_error("宠物档案列数不足");
            }
            pet.name = trim(row[0]);
            pet.species = trim(row[1]);
            if (!parseIntStrict(row[2], pet.hunger) ||
                !parseIntStrict(row[3], pet.energy) ||
                !parseIntStrict(row[4], pet.mood)) {
                throw std::runtime_error("宠物档案属性不是合法整数");
            }
            const auto state = petStateFromCode(trim(row[5]));
            const auto policy = policyFromCode(trim(row[6]));
            if (!state.has_value() || !policy.has_value() ||
                !parseIntStrict(row[7], pet.turn)) {
                throw std::runtime_error("宠物档案的状态、策略或回合数非法");
            }
            pet.state = *state;
            pet.policy = *policy;

            std::string validationError;
            if (!validatePet(pet, validationError)) {
                throw std::runtime_error("宠物档案无效：" + validationError);
            }
        }
    }

    // ----- history.csv -----
    rows.clear();
    error.clear();
    found = false;
    if (!readCsvFile(historyPath.string(), rows, error, found)) {
        throw std::runtime_error("读取行为历史失败：" + error);
    }
    report.historyFound = found;

    if (!found) {
        if (report.petFound) {
            report.warnings.push_back("未找到 history.csv，行为历史为空");
        }
        return report;
    }
    if (rows.empty()) {
        report.warnings.push_back("行为历史文件为空");
        return report;
    }
    if (!headerMatches(rows[0], kHistoryHeader)) {
        report.warnings.push_back("行为历史表头不符合预期");
    }
    if (!report.petFound) {
        report.warnings.push_back("找到历史文件但缺少宠物档案，历史记录暂不加载");
        return report;
    }

    for (std::size_t i = 1; i < rows.size(); ++i) {
        const auto& row = rows[i];
        if (row.size() < kHistoryHeader.size()) {
            report.warnings.push_back("行为历史第 " + std::to_string(i + 1) +
                                      " 行列数不足，已跳过");
            ++report.historySkipped;
            continue;
        }

        BehaviorRecord record;
        if (!parseIntStrict(row[0], record.turn) || record.turn <= 0) {
            report.warnings.push_back("行为历史第 " + std::to_string(i + 1) +
                                      " 行回合号非法，已跳过");
            ++report.historySkipped;
            continue;
        }
        const auto action = actionFromCode(trim(row[1]));
        const auto policy = policyFromCode(trim(row[2]));
        const auto stateBefore = petStateFromCode(trim(row[3]));
        const auto stateAfter = petStateFromCode(trim(row[4]));
        if (!action.has_value() || !policy.has_value() || !stateBefore.has_value() ||
            !stateAfter.has_value()) {
            report.warnings.push_back("行为历史第 " + std::to_string(i + 1) +
                                      " 行动作、策略或状态非法，已跳过");
            ++report.historySkipped;
            continue;
        }
        record.action = *action;
        record.policy = *policy;
        record.stateBefore = *stateBefore;
        record.stateAfter = *stateAfter;
        if (!parseIntStrict(row[5], record.hunger) ||
            !parseIntStrict(row[6], record.energy) ||
            !parseIntStrict(row[7], record.mood)) {
            report.warnings.push_back("行为历史第 " + std::to_string(i + 1) +
                                      " 行属性不是合法整数，已跳过");
            ++report.historySkipped;
            continue;
        }
        record.reason = row[8];
        std::string validationError;
        if (!validateRecord(record, validationError)) {
            report.warnings.push_back("行为历史第 " + std::to_string(i + 1) + " 行无效（" +
                                      validationError + "），已跳过");
            ++report.historySkipped;
            continue;
        }

        bool duplicate = false;
        for (const BehaviorRecord& existing : history) {
            if (existing.turn == record.turn) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            report.warnings.push_back("行为历史第 " + std::to_string(i + 1) +
                                      " 行回合号重复，已跳过");
            ++report.historySkipped;
            continue;
        }
        history.push_back(std::move(record));
        ++report.historyLoaded;
    }

    std::sort(history.begin(), history.end(), [](const BehaviorRecord& a, const BehaviorRecord& b) {
        return a.turn < b.turn;
    });

    if (report.petFound && report.historyLoaded > 0) {
        if (history.back().turn != pet.turn) {
            report.warnings.push_back("行为历史最后回合与宠物档案回合数不一致，请留意数据完整性");
        }
    } else if (report.petFound && report.historyLoaded == 0 && pet.turn > 0) {
        report.warnings.push_back("宠物档案回合数大于 0，但没有可用的行为历史");
    }
    return report;
}

void PetStore::save(const Pet& pet, const std::vector<BehaviorRecord>& history) const {
    std::string validationError;
    if (!validatePet(pet, validationError)) {
        throw std::runtime_error("宠物档案无效：" + validationError);
    }
    for (const BehaviorRecord& record : history) {
        if (!validateRecord(record, validationError)) {
            throw std::runtime_error("行为记录无效：" + validationError);
        }
    }

    const std::filesystem::path dir(dataDir_);
    std::string error;

    std::vector<std::vector<std::string>> petRows;
    petRows.push_back(kPetHeader);
    petRows.push_back({
        trim(pet.name),
        trim(pet.species),
        std::to_string(pet.hunger),
        std::to_string(pet.energy),
        std::to_string(pet.mood),
        petStateCode(pet.state),
        policyCode(pet.policy),
        std::to_string(pet.turn)
    });
    if (!writeCsvFile((dir / "pet.csv").string(), petRows, error)) {
        throw std::runtime_error(error);
    }

    std::vector<std::vector<std::string>> historyRows;
    historyRows.push_back(kHistoryHeader);
    for (const BehaviorRecord& record : history) {
        historyRows.push_back({
            std::to_string(record.turn),
            actionCode(record.action),
            policyCode(record.policy),
            petStateCode(record.stateBefore),
            petStateCode(record.stateAfter),
            std::to_string(record.hunger),
            std::to_string(record.energy),
            std::to_string(record.mood),
            record.reason
        });
    }
    if (!writeCsvFile((dir / "history.csv").string(), historyRows, error)) {
        throw std::runtime_error(error);
    }
}
