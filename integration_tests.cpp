// Copyright 2026 Zhou Shuai. All rights reserved.
// 集成测试：自顶向下串联 7 个模块。
// 认证 -> 账本 -> 记录 -> 查询 -> 预算 -> 结算 -> 日志。
// 每个步骤都以真实服务对象调用，不使用打桩。

#include <cstdint>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "auth_service.h"
#include "budget_service.h"
#include "ledger_service.h"
#include "log_service.h"
#include "query_service.h"
#include "record_service.h"
#include "repository.h"
#include "settlement_service.h"
#include "util.h"

namespace {

int g_passed = 0;
int g_failed = 0;

void Check(bool condition, const std::string& step,
           const std::string& detail) {
  if (condition) {
    ++g_passed;
    std::cout << "[PASS] " << step << " - " << detail << "\n";
  } else {
    ++g_failed;
    std::cout << "[FAIL] " << step << " - " << detail << "\n";
  }
}

}  // namespace

int main() {
  const std::string data_dir = "data_integration";
  std::error_code error;
  std::filesystem::remove_all(data_dir, error);

  accounting::Repository repository(data_dir);
  repository.Load();
  accounting::LogService logs(&repository);
  accounting::AuthService auth(&repository);
  accounting::LedgerService ledgers(&repository, &logs);
  accounting::RecordService records(&repository, &ledgers, &logs);
  accounting::QueryService query(&repository);
  accounting::BudgetService budgets(&repository, &ledgers, &query, &logs);
  accounting::SettlementService settlements(&repository, &ledgers, &query,
                                            &logs);

  // 步骤 1：认证模块。
  int64_t creator_id = accounting::kInvalidId;
  int64_t member_id = accounting::kInvalidId;
  int64_t other_id = accounting::kInvalidId;
  auth.Register("owner", "123456", "账本创建者", &creator_id);
  auth.Register("member", "123456", "普通成员", &member_id);
  auth.Register("other", "123456", "账本外用户", &other_id);
  Check(creator_id > 0 && member_id > 0, "1 认证模块", "注册三个用户");
  Check(auth.Login("owner", "123456", nullptr).ok, "1 认证模块", "正确口令登录");
  Check(!auth.Login("owner", "wrong", nullptr).ok, "1 认证模块",
        "错误口令被拒绝");

  // 步骤 2：账本模块（含默认类别与成员邀请）。
  int64_t ledger_id = accounting::kInvalidId;
  const accounting::Status created = ledgers.CreateLedger(
      creator_id, "集成测试账本", &ledger_id);
  Check(created.ok && ledger_id > 0, "2 账本模块", "创建账本");
  const auto categories = ledgers.ListCategories(ledger_id);
  Check(categories.size() >= 2, "2 账本模块", "默认类别已生成");
  Check(ledgers.InviteMember(creator_id, ledger_id, member_id,
                             accounting::Role::kMember)
            .ok,
        "2 账本模块", "邀请成员");
  Check(!ledgers.InviteMember(creator_id, ledger_id, member_id,
                              accounting::Role::kMember)
             .ok,
        "2 账本模块", "重复邀请被拒绝");

  int64_t expense_category = accounting::kInvalidId;
  int64_t income_category = accounting::kInvalidId;
  for (const accounting::Category& category : categories) {
    if (category.type == accounting::RecordType::kExpense &&
        expense_category == accounting::kInvalidId) {
      expense_category = category.id;
    }
    if (category.type == accounting::RecordType::kIncome) {
      income_category = category.id;
    }
  }

  // 步骤 3：记录模块（新增、提交、审核）。
  std::time_t record_time = 0;
  accounting::util::ParseTime("2026-11-20 10:00", &record_time);
  accounting::Record expense_a;
  accounting::Record expense_b;
  accounting::Record income;
  Check(records
            .Create(member_id, ledger_id, accounting::RecordType::kExpense,
                    5000, expense_category, record_time, "聚餐", "int-1",
                    &expense_a)
            .ok,
        "3 记录模块", "成员新增支出 50.00");
  Check(records
            .Create(member_id, ledger_id, accounting::RecordType::kExpense,
                    2000, expense_category, record_time + 3600, "打车", "int-2",
                    &expense_b)
            .ok,
        "3 记录模块", "成员新增支出 20.00");
  Check(records
            .Create(creator_id, ledger_id, accounting::RecordType::kIncome,
                    10000, income_category, record_time + 7200, "报销", "int-3",
                    &income)
            .ok,
        "3 记录模块", "创建者新增收入 100.00");
  Check(records.Submit(member_id, expense_a.id).ok, "3 记录模块", "提交待审核");
  Check(records.Approve(creator_id, expense_a.id).ok, "3 记录模块", "审核通过");
  records.Submit(member_id, expense_b.id);
  records.Approve(creator_id, expense_b.id);
  records.Submit(creator_id, income.id);
  records.Approve(creator_id, income.id);
  Check(!records.Approve(member_id, income.id).ok, "3 记录模块",
        "普通成员无权审核");

  // 步骤 4：查询模块。
  const auto stats = query.CategoryStats(ledger_id, false, 0, 0);
  long long expense_total = 0;
  long long income_total = 0;
  for (const accounting::CategoryStat& stat : stats) {
    expense_total += stat.expense_cents;
    income_total += stat.income_cents;
  }
  Check(expense_total == 7000, "4 查询模块", "支出合计 70.00");
  Check(income_total == 10000, "4 查询模块", "收入合计 100.00");
  const auto member_stats = query.MemberStats(ledger_id);
  Check(!member_stats.empty(), "4 查询模块", "成员维度统计非空");

  // 步骤 5：预算模块（70.00 已用，预算 60.00 应超支）。
  int64_t budget_id = accounting::kInvalidId;
  Check(budgets
            .SetBudget(creator_id, ledger_id, expense_category, 2026, 11, 6000,
                       &budget_id)
            .ok,
        "5 预算模块", "设置预算 60.00");
  Check(budgets.IsOverBudget(ledger_id, expense_category, 2026, 11, 6000),
        "5 预算模块", "已用金额超出预算");
  const auto views = budgets.ListBudgets(ledger_id, 2026, 11);
  Check(views.size() == 1 && views[0].over_budget, "5 预算模块",
        "预算视图标记超支");

  // 步骤 6：结算模块。
  int64_t settlement_id = accounting::kInvalidId;
  Check(settlements.Settle(creator_id, ledger_id, &settlement_id).ok,
        "6 结算模块", "生成结算单");
  Check(!settlements.Settle(member_id, ledger_id, nullptr).ok, "6 结算模块",
        "普通成员无结算权限");
  const auto items = settlements.ListItems(settlement_id);
  Check(items.size() == 3, "6 结算模块", "结算明细覆盖三条记录");
  const auto nets = settlements.ComputeNet(settlement_id);
  long long net_total = 0;
  for (const accounting::MemberNet& net : nets) {
    net_total += net.net_cents;
  }
  Check(net_total == 3000, "6 结算模块", "收入减支出净额 30.00");

  // 步骤 7：日志模块。
  const auto all_logs = logs.Search(ledger_id, "", accounting::kInvalidId, 0, 0);
  Check(all_logs.size() >= 7, "7 日志模块", "关键操作均写入日志");
  const auto review_logs =
      logs.Search(ledger_id, "审核通过", accounting::kInvalidId, 0, 0);
  Check(review_logs.size() == 3, "7 日志模块", "审核日志可按类型检索");

  std::cout << "\n集成测试结果：PASS " << g_passed << " / FAIL " << g_failed
            << "\n";
  return g_failed == 0 ? 0 : 1;
}
