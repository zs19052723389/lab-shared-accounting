// Copyright 2026 Zhou Shuai. All rights reserved.
// 演示模式：自动执行核心业务流程，用于运行结果展示与回归验证。

#include <iostream>
#include <string>
#include <vector>

#include "console_ui.h"
#include "util.h"

namespace accounting {

namespace {

int g_pass = 0;
int g_fail = 0;

void Check(const std::string& name, bool condition) {
  if (condition) {
    ++g_pass;
    std::cout << "  [PASS] " << name << "\n";
  } else {
    ++g_fail;
    std::cout << "  [FAIL] " << name << "\n";
  }
}

std::time_t MakeTime(const char* text) {
  std::time_t value = 0;
  util::ParseTime(text, &value);
  return value;
}

}  // namespace

int ConsoleUi::RunDemo() {
  std::cout << "========== 演示模式：核心业务流程 ==========\n";

  // 1. 注册三类角色用户。
  int64_t zhang_id = kInvalidId;
  int64_t li_id = kInvalidId;
  int64_t wang_id = kInvalidId;
  PrintStatus(auth_.Register("zhangsan", "123456", "张三", &zhang_id));
  PrintStatus(auth_.Register("lisi", "123456", "李四", &li_id));
  PrintStatus(auth_.Register("wangwu", "123456", "王五", &wang_id));
  Check("注册三名用户", zhang_id > 0 && li_id > 0 && wang_id > 0);

  // 2. 创建者创建账本。
  int64_t ledger_id = kInvalidId;
  PrintStatus(ledgers_.CreateLedger(zhang_id, "家庭账本", &ledger_id));
  Check("创建账本", ledger_id > 0);
  current_ledger_id_ = ledger_id;

  // 3. 邀请管理员与普通成员。
  PrintStatus(ledgers_.InviteMember(zhang_id, ledger_id, li_id, Role::kAdmin));
  PrintStatus(
      ledgers_.InviteMember(zhang_id, ledger_id, wang_id, Role::kMember));
  Role wang_role = Role::kMember;
  ledgers_.IsMember(ledger_id, wang_id, &wang_role);
  Check("邀请成员且王五为普通成员", wang_role == Role::kMember);
  Check("重复邀请同一成员应被拒绝",
        !ledgers_.InviteMember(zhang_id, ledger_id, wang_id, Role::kMember).ok);

  // 4. 查找类别。
  int64_t food_id = kInvalidId;
  int64_t traffic_id = kInvalidId;
  int64_t shopping_id = kInvalidId;
  int64_t salary_id = kInvalidId;
  for (const Category& category : ledgers_.ListCategories(ledger_id)) {
    if (category.name == "餐饮" && category.type == RecordType::kExpense) {
      food_id = category.id;
    } else if (category.name == "交通" &&
               category.type == RecordType::kExpense) {
      traffic_id = category.id;
    } else if (category.name == "购物" &&
               category.type == RecordType::kExpense) {
      shopping_id = category.id;
    } else if (category.name == "工资" &&
               category.type == RecordType::kIncome) {
      salary_id = category.id;
    }
  }
  Check("默认类别已初始化", food_id > 0 && traffic_id > 0 && salary_id > 0);

  const std::time_t day_one = MakeTime("2026-11-10 12:30:00");

  // 5. 王五新增记录（草稿）。
  Record food_record;
  Status create_status =
      records_.Create(wang_id, ledger_id, RecordType::kExpense, 10000, food_id,
                      day_one, "团队午餐", "key-food-001", &food_record);
  PrintStatus(create_status);
  Check("新增记录为草稿", create_status.ok &&
                               food_record.status == RecordStatus::kDraft);

  // 6. 幂等：同请求重发返回原记录。
  Record replay_record;
  records_.Create(wang_id, ledger_id, RecordType::kExpense, 10000, food_id,
                  day_one, "团队午餐", "key-food-001", &replay_record);
  Check("重发同一请求返回同一记录ID",
        replay_record.id == food_record.id);

  // 7. 重复指纹：换幂等键但四字段相同，仍返回原记录。
  Record duplicate_record;
  records_.Create(wang_id, ledger_id, RecordType::kExpense, 10000, food_id,
                  day_one, "换个说法", "key-food-002", &duplicate_record);
  Check("四字段相同视为重复，不新建",
        duplicate_record.id == food_record.id);

  // 8. 非法金额拒绝（解析层校验）。
  int64_t parsed_cents = 0;
  Check("负数金额被拒绝", !util::ParseMoney("-1.00", &parsed_cents));
  Check("三位小数金额被拒绝", !util::ParseMoney("100.234", &parsed_cents));
  Check("零金额被拒绝", !util::ParseMoney("0.00", &parsed_cents));

  // 9. 再新增两条不同类型记录。
  Record traffic_record;
  records_.Create(wang_id, ledger_id, RecordType::kExpense, 5000, traffic_id,
                  MakeTime("2026-11-11 08:00:00"), "地铁月卡", "key-traffic",
                  &traffic_record);
  Record shopping_record;
  records_.Create(li_id, ledger_id, RecordType::kExpense, 20000, shopping_id,
                  MakeTime("2026-11-12 19:00:00"), "生活用品", "key-shop",
                  &shopping_record);
  Record salary_record;
  records_.Create(li_id, ledger_id, RecordType::kIncome, 800000, salary_id,
                  MakeTime("2026-11-15 09:00:00"), "十一月工资", "key-salary",
                  &salary_record);
  Check("共四条有效记录", records_.ListByLedger(ledger_id).size() == 4);

  // 10. 状态机：草稿直接审核应被拒绝。
  Check("草稿直接审核被拒绝",
        !records_.Approve(zhang_id, food_record.id).ok);
  // 11. 提交审核。
  PrintStatus(records_.Submit(wang_id, food_record.id));
  PrintStatus(records_.Submit(wang_id, traffic_record.id));
  PrintStatus(records_.Submit(li_id, shopping_record.id));
  PrintStatus(records_.Submit(li_id, salary_record.id));
  Check("提交后进入待审核",
        records_.FindRecord(food_record.id)->status ==
            RecordStatus::kPending);

  // 12. 普通成员不能审核。
  Check("普通成员审核被拒绝",
        !records_.Approve(wang_id, food_record.id).ok);

  // 13. 管理员审核：驳回一条、通过三条。
  PrintStatus(records_.Reject(li_id, traffic_record.id, "缺少票据"));
  Check("驳回后回到草稿",
        records_.FindRecord(traffic_record.id)->status ==
            RecordStatus::kDraft);
  PrintStatus(records_.Approve(li_id, food_record.id));
  PrintStatus(records_.Approve(li_id, shopping_record.id));
  PrintStatus(records_.Approve(li_id, salary_record.id));
  Check("审核通过后为已审核",
        records_.FindRecord(food_record.id)->status ==
            RecordStatus::kApproved);

  // 14. 已审核记录不可修改。
  Check("已审核记录不可修改",
        !records_.Edit(wang_id, food_record.id, 12000, food_id, day_one, "")
             .ok);
  // 15. 已审核记录不可撤回。
  Check("已审核记录不可撤回",
        !records_.Withdraw(wang_id, food_record.id).ok);

  // 16. 分类统计与成员统计。
  const auto category_stats = query_.CategoryStats(ledger_id, false, 0, 0);
  int64_t total_expense = 0;
  for (const CategoryStat& stat : category_stats) {
    total_expense += stat.expense_cents;
  }
  Check("分类统计支出合计为 300.00", total_expense == 30000);
  const auto member_stats = query_.MemberStats(ledger_id);
  Check("成员统计含三名成员", member_stats.size() == 3);

  // 17. 预算：餐饮 2026-11 上限 80 元，已用 100 元，应超预算。
  int64_t budget_id = kInvalidId;
  PrintStatus(budgets_.SetBudget(zhang_id, ledger_id, food_id, 2026, 11, 8000,
                                 &budget_id));
  const auto budget_views = budgets_.ListBudgets(ledger_id, 2026, 11);
  bool over = false;
  for (const BudgetView& view : budget_views) {
    if (view.category_id == food_id) {
      over = view.over_budget;
    }
  }
  Check("餐饮预算超支被标记", over);
  Check("预算金额为零被拒绝",
        !budgets_.SetBudget(zhang_id, ledger_id, food_id, 2026, 11, 0, nullptr)
             .ok);
  Check("普通成员设置预算被拒绝",
        !budgets_.SetBudget(wang_id, ledger_id, food_id, 2026, 11, 9000,
                            nullptr)
             .ok);

  // 18. 结算：注入一次失败，验证整单回滚。
  const std::size_t before_settlements =
      settlements_.ListSettlements(ledger_id).size();
  settlements_.SetFailureInjection(true);
  const Status failed = settlements_.Settle(zhang_id, ledger_id, nullptr);
  const std::size_t after_failed =
      settlements_.ListSettlements(ledger_id).size();
  Check("结算失败整单回滚",
        !failed.ok && after_failed == before_settlements);

  int64_t settlement_id = kInvalidId;
  PrintStatus(settlements_.Settle(zhang_id, ledger_id, &settlement_id));
  Check("结算单生成成功", settlement_id > 0);
  const auto nets = settlements_.ComputeNet(settlement_id);
  Check("结算净额可计算", !nets.empty());
  Check("每条结算明细可反查源记录",
        !settlements_.ListItems(settlement_id).empty() &&
            records_.FindRecord(
                settlements_.ListItems(settlement_id).front().record_id) !=
                nullptr);

  // 19. 普通成员无权限查看日志、无权限结算。
  Check("普通成员查看日志被拒绝",
        !ledgers_.CheckPermission(ledger_id, wang_id, Action::kViewLog));
  Check("普通成员结算被拒绝",
        !ledgers_.CheckPermission(ledger_id, wang_id, Action::kSettle));

  // 20. 日志。
  const auto logs = logs_.Search(ledger_id, "", kInvalidId, 0, 0);
  Check("关键操作日志已记录", logs.size() >= 10);

  // 21. 已作废记录不计入统计。
  const int64_t expense_before_void = total_expense;
  PrintStatus(records_.Void(zhang_id, food_record.id, "重复报销"));
  const auto stats_after_void = query_.CategoryStats(ledger_id, false, 0, 0);
  int64_t total_after_void = 0;
  for (const CategoryStat& stat : stats_after_void) {
    total_after_void += stat.expense_cents;
  }
  Check("作废后统计减少该笔金额",
        total_after_void == expense_before_void - 10000);
  Check("已作废记录不可再次提交",
        !records_.Submit(wang_id, food_record.id).ok);

  // 22. 持久化：重新加载后数据仍在。
  Repository reloaded(repository_.data_dir());
  reloaded.Load();
  Check("重启后数据持久化", reloaded.records().size() ==
                                 repository_.records().size());

  std::cout << "\n========== 演示结果：PASS " << g_pass << " / FAIL " << g_fail
            << " ==========\n";
  return g_fail == 0 ? 0 : 1;
}

}  // namespace accounting
