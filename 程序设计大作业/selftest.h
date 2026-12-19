#pragma once

#include <string>
#include <vector>

struct SelfTestCheck {
    std::string name;
    bool passed = false;
    std::string detail;
};

struct SelfTestKnownIssue {
    std::string title;
    std::string observed;
    std::string problem;
};

struct SelfTestReport {
    std::vector<SelfTestCheck> checks;
    std::vector<SelfTestKnownIssue> knownIssues;
    int passed = 0;
    int total = 0;
};

SelfTestReport runSelfTests();
std::string formatSelfTestReport(const SelfTestReport& report);
