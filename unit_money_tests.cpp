// Copyright 2026 Zhou Shuai. All rights reserved.
// 单元测试：金额解析子功能（util::ParseMoney / FormatMoney）。
// 覆盖正常值、边界值、非法输入与空指针，共 30 条断言。

#include <cstdint>
#include <iostream>
#include <string>

#include "util.h"

namespace {

int g_passed = 0;
int g_failed = 0;

void Check(bool condition, const std::string& name) {
  if (condition) {
    ++g_passed;
    std::cout << "[PASS] " << name << "\n";
  } else {
    ++g_failed;
    std::cout << "[FAIL] " << name << "\n";
  }
}

void CheckMoney(const std::string& text, bool expect_ok,
                long long expect_cents, const std::string& name) {
  int64_t cents = -1;
  const bool ok = accounting::util::ParseMoney(text, &cents);
  const bool pass = ok == expect_ok && (!ok || cents == expect_cents);
  Check(pass, name);
  if (!pass) {
    std::cout << "      输入=\"" << text << "\" 期望 ok=" << expect_ok
              << " cents=" << expect_cents << " 实际 ok=" << ok
              << " cents=" << cents << "\n";
  }
}

void TestValidMoney() {
  CheckMoney("12.34", true, 1234, "两位小数");
  CheckMoney("0.01", true, 1, "最小正数一分");
  CheckMoney("100", true, 10000, "整数金额");
  CheckMoney("100.5", true, 10050, "一位小数补零");
  CheckMoney(" 8.80 ", true, 880, "首尾空白应被忽略");
  CheckMoney("0009.99", true, 999, "前导零");
  CheckMoney("1.10", true, 110, "末尾零");
  CheckMoney("1000000000.00", true, 100000000000LL, "上界合法金额");
}

void TestInvalidMoney() {
  CheckMoney("", false, 0, "空串");
  CheckMoney("   ", false, 0, "纯空白");
  CheckMoney("-1", false, 0, "负数");
  CheckMoney("0", false, 0, "零");
  CheckMoney("0.00", false, 0, "零的两位小数");
  CheckMoney("1.234", false, 0, "三位小数");
  CheckMoney("1.", false, 0, "小数点后为空");
  CheckMoney(".5", false, 0, "缺少整数部分");
  CheckMoney("abc", false, 0, "非数字");
  CheckMoney("1.2.3", false, 0, "多个小数点");
  CheckMoney("1,000", false, 0, "千分位分隔符");
  CheckMoney("+1", false, 0, "正号");
  CheckMoney("1e5", false, 0, "科学计数法");
  CheckMoney("12.3a", false, 0, "小数部分含字母");
  CheckMoney("999999999999999999", false, 0, "超长整数不溢出");
  CheckMoney("1000000000000.00", false, 0, "超出上限的金额");
}

void TestNullPointer() {
  int64_t cents = 0;
  Check(!accounting::util::ParseMoney("1.00", nullptr), "空指针输出参数");
  Check(accounting::util::ParseMoney("1.00", &cents), "非空输出参数");
}

void TestFormatMoney() {
  Check(accounting::util::FormatMoney(123456) == "1234.56", "格式化 1234.56");
  Check(accounting::util::FormatMoney(0) == "0.00", "格式化 0.00");
  Check(accounting::util::FormatMoney(5) == "0.05", "格式化 0.05");
  Check(accounting::util::FormatMoney(-1234) == "-12.34", "格式化负数");
}

}  // namespace

int main() {
  TestValidMoney();
  TestInvalidMoney();
  TestNullPointer();
  TestFormatMoney();
  std::cout << "金额解析单元测试：PASS " << g_passed << " / FAIL " << g_failed
            << "\n";
  return g_failed == 0 ? 0 : 1;
}
