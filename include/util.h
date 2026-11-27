// Copyright 2026 Zhou Shuai. All rights reserved.
// 通用工具：时间、金额、字符串处理的解析与格式化。

#ifndef CODE_INCLUDE_UTIL_H_
#define CODE_INCLUDE_UTIL_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace accounting {
namespace util {

// 去掉首尾空白字符。
std::string Trim(const std::string& text);

// 按分隔符切分字符串，保留空字段。
std::vector<std::string> Split(const std::string& text, char delimiter);

// 用分隔符拼接字符串。
std::string Join(const std::vector<std::string>& parts, char delimiter);

// 格式化时间：YYYY-MM-DD HH:MM:SS（本地时区）。
std::string FormatTime(std::time_t value);

// 格式化时间：YYYY-MM-DD HH:MM。
std::string FormatTimeShort(std::time_t value);

// 解析 "YYYY-MM-DD HH:MM" 或 "YYYY-MM-DD" 格式字符串。
bool ParseTime(const std::string& text, std::time_t* out);

// 解析 "YYYY-MM-DD"，返回当日 00:00。
bool ParseDate(const std::string& text, std::time_t* out);

// 获取指定时间所在年月的起始时间。
std::time_t MonthStart(int year, int month);

// 取当前时间。
std::time_t Now();

// 把分钟精度的时间戳截断到分钟，用于重复指纹计算。
std::time_t TruncateToMinute(std::time_t value);

// 金额（分）格式化为两位小数文本，如 123456 -> "1234.56"。
std::string FormatMoney(int64_t cents);

// 解析金额文本为分。要求为正数且最多两位小数。
// 负数、零、超过两位小数、非法字符均返回 false。
bool ParseMoney(const std::string& text, int64_t* cents);

// 判断字符串是否为纯数字。
bool IsDigits(const std::string& text);

// 生成指定长度的十六进制随机串（用于盐值与幂等键）。
std::string RandomHex(int byte_count);

}  // namespace util
}  // namespace accounting

#endif  // CODE_INCLUDE_UTIL_H_
