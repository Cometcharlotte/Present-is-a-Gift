#include "text_utils.h"

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();

    auto isTrimmedAt = [&](std::size_t pos, std::size_t& length) -> bool {
        if (pos >= text.size()) {
            return false;
        }
        const unsigned char c = static_cast<unsigned char>(text[pos]);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            length = 1;
            return true;
        }
        if (pos + 3 <= text.size() &&
            static_cast<unsigned char>(text[pos]) == 0xE3 &&
            static_cast<unsigned char>(text[pos + 1]) == 0x80 &&
            static_cast<unsigned char>(text[pos + 2]) == 0x80) {
            length = 3;
            return true;
        }
        return false;
    };

    while (begin < end) {
        std::size_t length = 0;
        if (!isTrimmedAt(begin, length) || begin + length > end) {
            break;
        }
        begin += length;
    }
    while (end > begin) {
        if (end >= 1 && (text[end - 1] == ' ' || text[end - 1] == '\t' ||
                         text[end - 1] == '\r' || text[end - 1] == '\n')) {
            --end;
            continue;
        }
        if (end >= 3 &&
            static_cast<unsigned char>(text[end - 3]) == 0xE3 &&
            static_cast<unsigned char>(text[end - 2]) == 0x80 &&
            static_cast<unsigned char>(text[end - 1]) == 0x80) {
            end -= 3;
            continue;
        }
        break;
    }
    return text.substr(begin, end - begin);
}

bool parseCsvLine(const std::string& line, std::vector<std::string>& fields, std::string& error) {
    fields.clear();
    std::string field;
    bool inQuotes = false;
    bool fieldStarted = false;
    bool justClosedQuote = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    field.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                    justClosedQuote = true;
                }
            } else {
                field.push_back(c);
            }
            continue;
        }

        if (justClosedQuote) {
            if (c == ',') {
                fields.push_back(field);
                field.clear();
                fieldStarted = false;
                justClosedQuote = false;
                continue;
            }
            if (c == ' ' || c == '\t') {
                continue;
            }
            error = "CSV 引号之后出现非法字符";
            return false;
        }

        if (c == ',') {
            fields.push_back(field);
            field.clear();
            fieldStarted = false;
        } else if (c == '"' && !fieldStarted && field.empty()) {
            inQuotes = true;
            fieldStarted = true;
        } else if (c == '"') {
            error = "未加引号的字段中出现双引号";
            return false;
        } else {
            field.push_back(c);
            fieldStarted = true;
        }
    }

    if (inQuotes) {
        error = "CSV 行的双引号未闭合";
        return false;
    }
    fields.push_back(field);
    return true;
}

std::string csvEscape(const std::string& field) {
    const bool needsQuote = field.find(',') != std::string::npos ||
                            field.find('"') != std::string::npos ||
                            field.find('\n') != std::string::npos ||
                            field.find('\r') != std::string::npos;
    if (!needsQuote) {
        return field;
    }
    std::string quoted;
    quoted.reserve(field.size() + 2);
    quoted.push_back('"');
    for (char c : field) {
        if (c == '"') {
            quoted.push_back('"');
        }
        quoted.push_back(c);
    }
    quoted.push_back('"');
    return quoted;
}

bool readCsvFile(const std::string& path,
                 std::vector<std::vector<std::string>>& rows,
                 std::string& error,
                 bool& found) {
    rows.clear();
    error.clear();
    found = false;

    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (ec) {
        error = "检查文件状态失败：" + ec.message();
        return false;
    }
    if (!exists) {
        return true;
    }
    found = true;

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "无法打开文件：" + path;
        return false;
    }

    std::string line;
    std::size_t lineNumber = 0;
    bool firstLine = true;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        if (line.empty()) {
            continue;
        }
        std::vector<std::string> fields;
        std::string parseError;
        if (!parseCsvLine(line, fields, parseError)) {
            error = "读取 CSV 第 " + std::to_string(lineNumber) + " 行失败：" + parseError;
            return false;
        }
        rows.push_back(std::move(fields));
    }
    if (in.bad()) {
        error = "读取文件失败：" + path;
        return false;
    }
    return true;
}

bool writeCsvFile(const std::string& path,
                  const std::vector<std::vector<std::string>>& rows,
                  std::string& error) {
    error.clear();
    std::error_code ec;
    const std::filesystem::path target(path);
    if (!target.parent_path().empty()) {
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            error = "无法创建目录 " + target.parent_path().string() + "：" + ec.message();
            return false;
        }
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "无法写入文件：" + path;
        return false;
    }
    out.write("\xEF\xBB\xBF", 3);
    for (const auto& row : rows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i > 0) {
                out.put(',');
            }
            out << csvEscape(row[i]);
        }
        out.put('\n');
        if (!out) {
            error = "写入文件失败：" + path;
            return false;
        }
    }
    out.flush();
    if (!out) {
        error = "刷新文件失败：" + path;
        return false;
    }
    return true;
}

bool writeTextFile(const std::string& path, const std::string& content, std::string& error) {
    error.clear();
    std::error_code ec;
    const std::filesystem::path target(path);
    if (!target.parent_path().empty()) {
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            error = "无法创建目录 " + target.parent_path().string() + "：" + ec.message();
            return false;
        }
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "无法写入文件：" + path;
        return false;
    }
    out.write("\xEF\xBB\xBF", 3);
    out << content;
    out.flush();
    if (!out) {
        error = "写入文件失败：" + path;
        return false;
    }
    return true;
}

bool parseIntStrict(const std::string& text, int& value) {
    const std::string cleaned = trim(text);
    if (cleaned.empty()) {
        return false;
    }
    errno = 0;
    char* end = nullptr;
    const long parsed = std::strtol(cleaned.c_str(), &end, 10);
    if (end == cleaned.c_str() || *end != '\0' || errno == ERANGE ||
        parsed < std::numeric_limits<int>::min() || parsed > std::numeric_limits<int>::max()) {
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

bool validatePetName(const std::string& rawName, std::string& error) {
    const std::string name = trim(rawName);
    if (name.empty()) {
        error = "宠物名称不能为空";
        return false;
    }
    if (name.size() > 40) {
        error = "宠物名称过长（最多 40 字节）";
        return false;
    }
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7F) {
            error = "宠物名称不能包含控制字符";
            return false;
        }
    }
    return true;
}

bool validateSpecies(const std::string& rawSpecies, std::string& error) {
    const std::string species = trim(rawSpecies);
    if (species.empty()) {
        error = "物种不能为空";
        return false;
    }
    if (species.size() > 30) {
        error = "物种名称过长（最多 30 字节）";
        return false;
    }
    for (unsigned char c : species) {
        if (c < 0x20 || c == 0x7F) {
            error = "物种名称不能包含控制字符";
            return false;
        }
    }
    return true;
}
