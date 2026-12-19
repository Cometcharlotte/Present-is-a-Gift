#pragma once

#include <cstddef>
#include <string>
#include <vector>

// 去掉首尾 ASCII 空白及全角空格（U+3000）。
std::string trim(const std::string& text);

// 行级 CSV 解析：支持双引号包围、字段内逗号和连续双引号转义。
bool parseCsvLine(const std::string& line, std::vector<std::string>& fields, std::string& error);
std::string csvEscape(const std::string& field);

// UTF-8 CSV 读写；写入时加 BOM，读取时自动去 BOM。
// 文件不存在时 readCsvFile 返回 found=false 且 error 为空。
bool readCsvFile(const std::string& path,
                 std::vector<std::vector<std::string>>& rows,
                 std::string& error,
                 bool& found);
bool writeCsvFile(const std::string& path,
                  const std::vector<std::vector<std::string>>& rows,
                  std::string& error);
bool writeTextFile(const std::string& path, const std::string& content, std::string& error);

// 严格整数解析：必须完整匹配，拒绝空串、垃圾字符和 int 溢出。
bool parseIntStrict(const std::string& text, int& value);

// 名称/物种：非空、去掉首尾空白后不超过上限字节数、不含控制字符。
bool validatePetName(const std::string& rawName, std::string& error);
bool validateSpecies(const std::string& rawSpecies, std::string& error);
