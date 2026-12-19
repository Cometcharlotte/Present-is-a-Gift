#pragma once

#include "model.h"

#include <string>
#include <vector>

struct PetLoadReport {
    bool petFound = false;
    bool historyFound = false;
    int historyLoaded = 0;
    int historySkipped = 0;
    std::vector<std::string> warnings;
};

// 宠物档案与行为历史的文件读写。
// 宠物档案：data/pet.csv；行为历史：data/history.csv。
class PetStore {
public:
    explicit PetStore(std::string dataDir);

    // 读取档案与历史。文件不存在不算错误；格式硬错误抛出 std::runtime_error，
    // 避免在未正确读取旧数据时覆盖文件。历史中的坏行跳过并记警告。
    PetLoadReport load(Pet& pet, std::vector<BehaviorRecord>& history) const;

    // 保存档案与历史。失败时抛出 std::runtime_error。
    void save(const Pet& pet, const std::vector<BehaviorRecord>& history) const;

    static bool validatePet(const Pet& pet, std::string& error);
    static bool validateRecord(const BehaviorRecord& record, std::string& error);

    const std::string& dataDir() const { return dataDir_; }

private:
    std::string dataDir_;
};
