// Copyright 2026 Zhou Shuai. All rights reserved.
// 控制台界面：登录、账本、记录、审核、查询、预算、结算、日志。
// 本实验不强制图形界面，这里以命令行菜单形式提供完整业务入口。

#ifndef CODE_INCLUDE_CONSOLE_UI_H_
#define CODE_INCLUDE_CONSOLE_UI_H_

#include <cstdint>
#include <string>

#include "auth_service.h"
#include "budget_service.h"
#include "ledger_service.h"
#include "log_service.h"
#include "query_service.h"
#include "record_service.h"
#include "repository.h"
#include "settlement_service.h"

namespace accounting {

class ConsoleUi {
 public:
  explicit ConsoleUi(const std::string& data_dir);

  // 交互式菜单，返回进程退出码。
  int Run();

  // 演示模式：自动跑一遍核心业务流程并打印结果。
  int RunDemo();

 private:
  // ---- 输入辅助 ----
  static std::string ReadLine(const std::string& prompt);
  static int ReadInt(const std::string& prompt, int default_value);
  static std::string ReadMoneyText(const std::string& prompt);

  // ---- 输出辅助 ----
  static void PrintTitle(const std::string& title);
  static void PrintStatus(const Status& status);
  static void PrintRecordLine(const Record& record);

  // ---- 菜单 ----
  void MenuGuest();
  void MenuMain();
  void MenuLedgers();
  void MenuRecords();
  void MenuReview();
  void MenuQuery();
  void MenuBudget();
  void MenuSettlement();
  void MenuMembers();
  void MenuLogs();

  // ---- 业务流程 ----
  bool EnsureLoggedIn();
  bool EnsureLedger();
  void DoRegister();
  void DoLogin();
  void DoCreateLedger();
  void DoListLedgers();
  void DoAddRecord();
  void DoEditRecord();
  void DoShowRecords();
  void DoQuery();
  void DoCategoryStats();
  void DoMemberStats();
  void DoSetBudget();
  void DoListBudgets();
  void DoSettle();
  void DoListSettlements();
  void DoInviteMember();
  void DoRemoveMember();
  void DoChangeRole();
  void DoListMembers();
  void DoSearchLogs();

  std::string UserLabel(int64_t user_id) const;
  std::string LedgerLabel(int64_t ledger_id) const;
  int64_t PickCategory(RecordType type);
  std::time_t ReadRecordTime();

  Repository repository_;
  LogService logs_;
  AuthService auth_;
  LedgerService ledgers_;
  RecordService records_;
  QueryService query_;
  BudgetService budgets_;
  SettlementService settlements_;

  Session session_;
  int64_t current_ledger_id_ = kInvalidId;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_CONSOLE_UI_H_
