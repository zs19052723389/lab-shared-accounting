// Copyright 2026 Zhou Shuai. All rights reserved.
// 单元测试：工具函数、口令哈希、状态机、指纹与业务流程。

#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "auth_service.h"
#include "budget_service.h"
#include "ledger_service.h"
#include "log_service.h"
#include "password.h"
#include "query_service.h"
#include "record_service.h"
#include "repository.h"
#include "settlement_service.h"
#include "sha256.h"
#include "util.h"

namespace {

int g_passed = 0;
int g_failed = 0;

void ExpectTrue(bool condition, const std::string& name) {
  if (condition) {
    ++g_passed;
  } else {
    ++g_failed;
    std::cout << "[FAIL] " << name << "\n";
  }
}

void ExpectEqual(long long actual, long long expected,
                 const std::string& name) {
  if (actual == expected) {
    ++g_passed;
  } else {
    ++g_failed;
    std::cout << "[FAIL] " << name << " 期望 " << expected << " 实际 " << actual
              << "\n";
  }
}

void TestSha256() {
  ExpectEqual(
      static_cast<long long>(accounting::Sha256::HexDigest("").size()), 64,
      "sha256 空串长度");
  ExpectTrue(accounting::Sha256::HexDigest("abc") ==
                 std::string(
                     "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff"
                     "61f20015ad"),
             "sha256 abc 已知向量");
  ExpectTrue(accounting::Sha256::HexDigest("abc") !=
                 accounting::Sha256::HexDigest("abd"),
             "sha256 不同输入不同摘要");
}

void TestMoney() {
  int64_t cents = 0;
  ExpectTrue(accounting::util::ParseMoney("12.34", &cents) && cents == 1234,
             "解析 12.34");
  ExpectTrue(accounting::util::ParseMoney("0.01", &cents) && cents == 1,
             "解析 0.01");
  ExpectTrue(!accounting::util::ParseMoney("-1", &cents), "拒绝负数");
  ExpectTrue(!accounting::util::ParseMoney("0", &cents), "拒绝零");
  ExpectTrue(!accounting::util::ParseMoney("1.234", &cents), "拒绝三位小数");
  ExpectTrue(!accounting::util::ParseMoney("abc", &cents), "拒绝非数字");
  ExpectTrue(accounting::util::FormatMoney(123456) == "1234.56",
             "格式化金额");
}

void TestPassword() {
  const std::string salt1 = accounting::PasswordHasher::GenerateSalt();
  const std::string salt2 = accounting::PasswordHasher::GenerateSalt();
  ExpectTrue(salt1 != salt2, "盐值各不相同");
  const std::string hash = accounting::PasswordHasher::Hash("secret", salt1);
  ExpectTrue(accounting::PasswordHasher::Verify("secret", salt1, hash),
             "口令校验成功");
  ExpectTrue(!accounting::PasswordHasher::Verify("wrong", salt1, hash),
             "错误口令校验失败");
  const std::string hash_other_salt =
      accounting::PasswordHasher::Hash("secret", salt2);
  ExpectTrue(hash != hash_other_salt, "同口令不同盐摘要不同");
}

void TestStateMachine() {
  ExpectTrue(accounting::RecordService::CanTransit(
                 accounting::RecordStatus::kDraft,
                 accounting::RecordStatus::kPending),
             "草稿可提交");
  ExpectTrue(accounting::RecordService::CanTransit(
                 accounting::RecordStatus::kPending,
                 accounting::RecordStatus::kApproved),
             "待审核可通过");
  ExpectTrue(accounting::RecordService::CanTransit(
                 accounting::RecordStatus::kApproved,
                 accounting::RecordStatus::kVoided),
             "已审核可作废");
  ExpectTrue(!accounting::RecordService::CanTransit(
                 accounting::RecordStatus::kDraft,
                 accounting::RecordStatus::kApproved),
             "草稿不可直接通过");
  ExpectTrue(!accounting::RecordService::CanTransit(
                 accounting::RecordStatus::kVoided,
                 accounting::RecordStatus::kDraft),
             "已作废不可回到草稿");
}

void TestFingerprint() {
  const std::time_t t1 = 1762744200;  // 固定时间点
  const std::string f1 =
      accounting::RecordService::ComputeFingerprint(1, 1000, 2, t1);
  const std::string f2 =
      accounting::RecordService::ComputeFingerprint(1, 1000, 2, t1 + 30);
  const std::string f3 =
      accounting::RecordService::ComputeFingerprint(1, 1001, 2, t1);
  ExpectTrue(f1 == f2, "同分钟内指纹一致");
  ExpectTrue(f1 != f3, "金额差一分指纹不同");
}

void TestConcurrentCreate() {
  accounting::Repository repository("data_test");
  accounting::LogService logs(&repository);
  accounting::AuthService auth(&repository);
  accounting::LedgerService ledgers(&repository, &logs);
  accounting::RecordService records(&repository, &ledgers, &logs);

  int64_t user_id = accounting::kInvalidId;
  auth.Register("tester", "123456", "测试员", &user_id);
  int64_t ledger_id = accounting::kInvalidId;
  ledgers.CreateLedger(user_id, "并发测试账本", &ledger_id);
  int64_t category_id = accounting::kInvalidId;
  const auto default_categories = ledgers.ListCategories(ledger_id);
  for (const accounting::Category& category : default_categories) {
    if (category.type == accounting::RecordType::kExpense) {
      category_id = category.id;
      break;
    }
  }

  const int kThreads = 8;
  std::vector<std::thread> workers;
  const std::time_t fixed_time = 1762744200;
  for (int i = 0; i < kThreads; ++i) {
    workers.emplace_back([&records, user_id, ledger_id, category_id,
                          fixed_time]() {
      accounting::Record record;
      records.Create(user_id, ledger_id, accounting::RecordType::kExpense,
                     5000, category_id, fixed_time, "并发", "same-key",
                     &record);
    });
  }
  for (std::thread& worker : workers) {
    worker.join();
  }
  ExpectEqual(static_cast<long long>(records.ListByLedger(ledger_id).size()),
              1, "并发提交仅一条成功");
}

void TestBusinessFlow() {
  accounting::Repository repository("data_test2");
  accounting::LogService logs(&repository);
  accounting::AuthService auth(&repository);
  accounting::LedgerService ledgers(&repository, &logs);
  accounting::RecordService records(&repository, &ledgers, &logs);
  accounting::QueryService query(&repository);
  accounting::BudgetService budgets(&repository, &ledgers, &query, &logs);
  accounting::SettlementService settlements(&repository, &ledgers, &query,
                                            &logs);

  int64_t creator_id = accounting::kInvalidId;
  int64_t member_id = accounting::kInvalidId;
  auth.Register("creator", "123456", "创建者", &creator_id);
  auth.Register("member", "123456", "成员", &member_id);
  ExpectTrue(auth.Login("creator", "123456", nullptr).ok, "登录成功");
  ExpectTrue(!auth.Login("creator", "badpass", nullptr).ok, "错误口令登录失败");

  int64_t ledger_id = accounting::kInvalidId;
  ledgers.CreateLedger(creator_id, "测试账本", &ledger_id);
  ledgers.InviteMember(creator_id, ledger_id, member_id,
                       accounting::Role::kMember);

  int64_t category_id = accounting::kInvalidId;
  int64_t income_category_id = accounting::kInvalidId;
  const auto all_categories = ledgers.ListCategories(ledger_id);
  for (const accounting::Category& category : all_categories) {
    if (category.type == accounting::RecordType::kExpense &&
        category_id == accounting::kInvalidId) {
      category_id = category.id;
    }
    if (category.type == accounting::RecordType::kIncome) {
      income_category_id = category.id;
    }
  }

  std::time_t record_time = 0;
  accounting::util::ParseTime("2026-11-20 10:00:00", &record_time);
  accounting::Record record;
  records.Create(member_id, ledger_id, accounting::RecordType::kExpense, 3333,
                 category_id, record_time, "测试", "k1", &record);
  ExpectTrue(record.status == accounting::RecordStatus::kDraft, "新增为草稿");
  ExpectTrue(records.Submit(member_id, record.id).ok, "提交审核成功");
  ExpectTrue(records.Approve(creator_id, record.id).ok, "审核通过成功");

  records.Create(member_id, ledger_id, accounting::RecordType::kIncome, 10000,
                 income_category_id, record_time, "收入", "k2", &record);
  records.Submit(member_id, record.id);
  records.Approve(creator_id, record.id);

  const auto stats = query.CategoryStats(ledger_id, false, 0, 0);
  long long expense_total = 0;
  for (const accounting::CategoryStat& stat : stats) {
    expense_total += stat.expense_cents;
  }
  ExpectEqual(expense_total, 3333, "分类统计支出合计");

  int64_t settlement_id = accounting::kInvalidId;
  ExpectTrue(settlements.Settle(creator_id, ledger_id, &settlement_id).ok,
             "结算成功");
  const auto nets = settlements.ComputeNet(settlement_id);
  ExpectTrue(!nets.empty(), "结算净额非空");

  ExpectTrue(!ledgers.CheckPermission(ledger_id, member_id,
                                      accounting::Action::kSettle),
             "普通成员无结算权限");
  ExpectTrue(ledgers.CheckPermission(ledger_id, creator_id,
                                     accounting::Action::kSettle),
             "创建者有结算权限");
}

}  // namespace

int main() {
  TestSha256();
  TestMoney();
  TestPassword();
  TestStateMachine();
  TestFingerprint();
  TestConcurrentCreate();
  TestBusinessFlow();

  std::cout << "单元测试结果：PASS " << g_passed << " / FAIL " << g_failed
            << "\n";
  return g_failed == 0 ? 0 : 1;
}
