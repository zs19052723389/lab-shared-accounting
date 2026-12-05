// Copyright 2026 Zhou Shuai. All rights reserved.
// 通用工具实现。

#include "util.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <sstream>

namespace accounting {
namespace util {

std::string Trim(const std::string& text) {
  std::size_t begin = 0;
  std::size_t end = text.size();
  while (begin < end &&
         std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }
  while (end > begin &&
         std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return text.substr(begin, end - begin);
}

std::vector<std::string> Split(const std::string& text, char delimiter) {
  std::vector<std::string> parts;
  std::string current;
  for (char ch : text) {
    if (ch == delimiter) {
      parts.push_back(current);
      current.clear();
    } else {
      current.push_back(ch);
    }
  }
  parts.push_back(current);
  return parts;
}

std::string Join(const std::vector<std::string>& parts, char delimiter) {
  std::string result;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i != 0) {
      result.push_back(delimiter);
    }
    result += parts[i];
  }
  return result;
}

std::string FormatTime(std::time_t value) {
  std::tm tm_value{};
  localtime_s(&tm_value, &value);
  char buffer[32] = {0};
  std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d",
                tm_value.tm_year + 1900, tm_value.tm_mon + 1, tm_value.tm_mday,
                tm_value.tm_hour, tm_value.tm_min, tm_value.tm_sec);
  return std::string(buffer);
}

std::string FormatTimeShort(std::time_t value) {
  std::tm tm_value{};
  localtime_s(&tm_value, &value);
  char buffer[32] = {0};
  std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d",
                tm_value.tm_year + 1900, tm_value.tm_mon + 1, tm_value.tm_mday,
                tm_value.tm_hour, tm_value.tm_min);
  return std::string(buffer);
}

bool ParseTime(const std::string& text, std::time_t* out) {
  if (out == nullptr) {
    return false;
  }
  const std::string trimmed = Trim(text);
  const std::size_t space = trimmed.find(' ');
  const std::string date_part =
      space == std::string::npos ? trimmed : trimmed.substr(0, space);
  const std::string time_part =
      space == std::string::npos ? "" : trimmed.substr(space + 1);

  const std::vector<std::string> date_fields = Split(date_part, '-');
  if (date_fields.size() != 3 || !IsDigits(date_fields[0]) ||
      !IsDigits(date_fields[1]) || !IsDigits(date_fields[2])) {
    return false;
  }
  // 先限制字段长度，避免 std::stoi 在超长数字上抛出 out_of_range。
  if (date_fields[0].size() > 4 || date_fields[1].size() > 2 ||
      date_fields[2].size() > 2) {
    return false;
  }
  int year = std::stoi(date_fields[0]);
  int month = std::stoi(date_fields[1]);
  int day = std::stoi(date_fields[2]);
  int hour = 0;
  int minute = 0;
  int second = 0;
  if (!time_part.empty()) {
    const std::vector<std::string> time_fields = Split(time_part, ':');
    if (time_fields.size() < 2 || time_fields.size() > 3) {
      return false;
    }
    for (const std::string& field : time_fields) {
      if (!IsDigits(field) || field.size() > 2) {
        return false;
      }
    }
    hour = std::stoi(time_fields[0]);
    minute = std::stoi(time_fields[1]);
    if (time_fields.size() == 3) {
      second = std::stoi(time_fields[2]);
    }
  }
  if (year < 1900 || year > 2100 || month < 1 || month > 12 || day < 1 ||
      day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
      second < 0 || second > 59) {
    return false;
  }
  std::tm tm_value{};
  tm_value.tm_year = year - 1900;
  tm_value.tm_mon = month - 1;
  tm_value.tm_mday = day;
  tm_value.tm_hour = hour;
  tm_value.tm_min = minute;
  tm_value.tm_sec = second;
  tm_value.tm_isdst = -1;
  *out = std::mktime(&tm_value);
  return *out != static_cast<std::time_t>(-1);
}

bool ParseDate(const std::string& text, std::time_t* out) {
  return ParseTime(text + " 00:00:00", out);
}

std::time_t MonthStart(int year, int month) {
  std::tm tm_value{};
  tm_value.tm_year = year - 1900;
  tm_value.tm_mon = month - 1;
  tm_value.tm_mday = 1;
  tm_value.tm_hour = 0;
  tm_value.tm_min = 0;
  tm_value.tm_sec = 0;
  tm_value.tm_isdst = -1;
  return std::mktime(&tm_value);
}

std::time_t Now() {
  return std::chrono::system_clock::to_time_t(
      std::chrono::system_clock::now());
}

std::time_t TruncateToMinute(std::time_t value) {
  return value - (value % 60);
}

std::string FormatMoney(int64_t cents) {
  bool negative = cents < 0;
  int64_t absolute = negative ? -cents : cents;
  int64_t integer_part = absolute / 100;
  int64_t fraction_part = absolute % 100;
  char buffer[64] = {0};
  std::snprintf(buffer, sizeof(buffer), "%s%lld.%02lld", negative ? "-" : "",
                static_cast<long long>(integer_part),
                static_cast<long long>(fraction_part));
  return std::string(buffer);
}

bool ParseMoney(const std::string& text, int64_t* cents) {
  if (cents == nullptr) {
    return false;
  }
  std::string trimmed = Trim(text);
  if (trimmed.empty()) {
    return false;
  }
  if (trimmed.front() == '-') {
    return false;  // 负数拒绝。
  }
  std::size_t dot = trimmed.find('.');
  std::string integer_text = trimmed;
  std::string fraction_text;
  if (dot != std::string::npos) {
    integer_text = trimmed.substr(0, dot);
    fraction_text = trimmed.substr(dot + 1);
    if (fraction_text.size() > 2) {
      return false;  // 超过两位小数拒绝。
    }
    if (fraction_text.empty()) {
      return false;
    }
  }
  if (integer_text.empty() || !IsDigits(integer_text)) {
    return false;
  }
  if (!fraction_text.empty() && !IsDigits(fraction_text)) {
    return false;
  }
  while (fraction_text.size() < 2) {
    fraction_text.push_back('0');
  }
  long long integer_value = 0;
  for (char ch : integer_text) {
    integer_value = integer_value * 10 + (ch - '0');
    if (integer_value > 100000000000LL) {
      return false;  // 防止溢出。
    }
  }
  long long fraction_value =
      (fraction_text[0] - '0') * 10 + (fraction_text[1] - '0');
  long long value = integer_value * 100 + fraction_value;
  if (value <= 0) {
    return false;  // 零拒绝。
  }
  *cents = static_cast<int64_t>(value);
  return true;
}

bool IsDigits(const std::string& text) {
  if (text.empty()) {
    return false;
  }
  for (char ch : text) {
    if (ch < '0' || ch > '9') {
      return false;
    }
  }
  return true;
}

std::string RandomHex(int byte_count) {
  std::random_device device;
  std::mt19937_64 generator(device() ^
                            static_cast<unsigned long long>(Now()));
  static const char* kHex = "0123456789abcdef";
  std::string result;
  result.reserve(static_cast<std::size_t>(byte_count) * 2);
  for (int i = 0; i < byte_count; ++i) {
    unsigned int value = generator() & 0xFF;
    result.push_back(kHex[value >> 4]);
    result.push_back(kHex[value & 0x0F]);
  }
  return result;
}

}  // namespace util
}  // namespace accounting
