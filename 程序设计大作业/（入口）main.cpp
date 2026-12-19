#include "console_ui.h"
#include "model.h"
#include "pet_engine.h"
#include "pet_store.h"
#include "selftest.h"
#include "text_utils.h"

#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

void configureConsoleEncoding() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

void printUsage() {
    std::cout << "虚拟宠物系统（第 05 题）\n\n";
    std::cout << "用法：\n";
    std::cout << "  virtual_pet                       启动交互式菜单\n";
    std::cout << "  virtual_pet --self-test           运行规则与行为自测并写入报告\n";
    std::cout << "  virtual_pet --data-dir <目录>     指定数据目录（默认自动查找 data 或 ../data）\n";
    std::cout << "  virtual_pet --help                显示帮助\n\n";
    std::cout << "示例：\n";
    std::cout << "  virtual_pet\n";
    std::cout << "  virtual_pet --self-test\n";
}

std::string detectDataDir() {
    std::error_code ec;
    if (std::filesystem::is_directory("data", ec) && !ec) {
        return "data";
    }
    ec.clear();
    if (std::filesystem::is_directory("../data", ec) && !ec) {
        return "../data";
    }
    return {};
}

std::string reportDirFor(const std::string& dataDir) {
    const std::filesystem::path dataPath(dataDir);
    std::filesystem::path reportPath = dataPath.parent_path() / "reports";
    if (reportPath.empty()) {
        reportPath = "reports";
    }
    return reportPath.string();
}

int runSelfTestCommand(const std::string& reportDir) {
    const SelfTestReport report = runSelfTests();
    const std::string content = formatSelfTestReport(report);
    std::cout << content;

    const std::filesystem::path path =
        std::filesystem::path(reportDir) / "self_test.txt";
    std::string error;
    if (!writeTextFile(path.string(), content, error)) {
        std::cerr << "保存自测报告失败：" << error << "\n";
        return 1;
    }
    std::cout << "\n自测报告已保存：" << path.string() << "\n";
    return report.passed == report.total ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    configureConsoleEncoding();

    std::string dataDirOption;
    bool selfTestMode = false;
    bool showHelp = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            showHelp = true;
        } else if (arg == "--self-test") {
            selfTestMode = true;
        } else if (arg == "--data-dir") {
            if (i + 1 >= argc) {
                std::cerr << "--data-dir 需要指定目录。\n";
                return 2;
            }
            dataDirOption = argv[++i];
        } else {
            std::cerr << "未知参数：" << arg << "\n\n";
            printUsage();
            return 2;
        }
    }

    if (showHelp) {
        printUsage();
        return 0;
    }

    std::string dataDir = dataDirOption.empty() ? detectDataDir() : dataDirOption;
    if (dataDir.empty()) {
        std::cerr << "未找到数据目录。请在项目根目录运行，或使用 --data-dir 指定目录。\n";
        return 1;
    }
    std::error_code ec;
    if (!std::filesystem::is_directory(dataDir, ec) || ec) {
        std::cerr << "数据目录不存在或不可访问：" << dataDir << "\n";
        return 1;
    }

    const std::string reportDir = reportDirFor(dataDir);
    if (selfTestMode) {
        return runSelfTestCommand(reportDir);
    }

    PetStore store(dataDir);
    Pet pet;
    std::vector<BehaviorRecord> history;
    PetLoadReport loadReport;
    try {
        loadReport = store.load(pet, history);
    } catch (const std::exception& error) {
        std::cerr << "加载宠物数据失败：" << error.what() << "\n";
        std::cerr << "为避免覆盖原文件，程序已停止。请修复或备份 pet.csv/history.csv 后重试。\n";
        return 1;
    }

    for (const std::string& warning : loadReport.warnings) {
        std::cout << "[警告] " << warning << "\n";
    }

    std::optional<Pet> initialPet;
    if (loadReport.petFound) {
        initialPet = pet;
        std::cout << "已加载宠物：" << pet.name << "（" << pet.species << "），回合 " << pet.turn
                  << "，当前状态 " << petStateLabel(pet.state) << "，策略 "
                  << policyLabel(pet.policy) << "；行为记录 " << loadReport.historyLoaded
                  << " 条。\n";
    } else {
        std::cout << "[提示] 未找到可用宠物档案，启动后将先创建宠物。\n";
    }

    ConsoleUI ui(dataDir, reportDir, store, std::move(initialPet), std::move(history));
    return ui.run();
}
