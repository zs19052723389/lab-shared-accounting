// Copyright 2026 Zhou Shuai. All rights reserved.
// 控制台界面实现。

#include "console_ui.h"

#include <algorithm>
#include <iostream>
#include <limits>
#include <sstream>

#include "util.h"

namespace accounting {

namespace {

constexpr int64_t kInvalidSelection = -1;

}  // namespace

ConsoleUi::ConsoleUi(const std::string& data_dir)
    : repository_(data_dir),
      logs_(&repository_),
      auth_(&repository_),
      ledgers_(&repository_, &logs_),
      records_(&repository_, &ledgers_, &logs_),
      query_(&repository_),
      budgets_(&repository_, &ledgers_, &query_, &logs_),
      settlements_(&repository_, &ledgers_, &query_, &logs_) {
  repository_.Load();
}

std::string ConsoleUi::ReadLine(const std::string& prompt) {
  std::cout << prompt;
  std::string line;
  if (!std::getline(std::cin, line)) {
    return "";
  }
  return util::Trim(line);
}

int ConsoleUi::ReadInt(const std::string& prompt, int default_value) {
  const std::string text = ReadLine(prompt);
  if (text.empty()) {
    return default_value;
  }
  try {
    return std::stoi(text);
  } catch (...) {
    return default_value;
  }
}

std::string ConsoleUi::ReadMoneyText(const std::string& prompt) {
  return ReadLine(prompt);
}

void ConsoleUi::PrintTitle(const std::string& title) {
  std::cout << "\n========== " << title << " ==========\n";
}

void ConsoleUi::PrintStatus(const Status& status) {
  std::cout << (status.ok ? "[成功] " : "[失败] ") << status.message << "\n";
}

void ConsoleUi::PrintRecordLine(const Record& record) {
  std::cout << "  #" << record.id << " [" << RecordTypeName(record.type) << "] "
            << "金额 " << util::FormatMoney(record.amount_cents) << " 元"
            << " 状态 " << RecordStatusName(record.status) << " 时间 "
            << util::FormatTimeShort(record.record_time) << "\n";
}

std::string ConsoleUi::UserLabel(int64_t user_id) const {
  for (const User& user : repository_.users()) {
    if (user.id == user_id) {
      return user.nickname.empty() ? user.username : user.nickname;
    }
  }
  return "未知用户";
}

std::string ConsoleUi::LedgerLabel(int64_t ledger_id) const {
  const Ledger* ledger = ledgers_.FindLedger(ledger_id);
  return ledger == nullptr ? "未知账本" : ledger->name;
}

int ConsoleUi::Run() {
  std::cout << "多人共享记账系统 v1.0（控制台版）\n";
  while (true) {
    if (!session_.logged_in) {
      MenuGuest();
      if (!session_.logged_in && std::cin.eof()) {
        break;
      }
      if (session_.user_id == kInvalidSelection) {
        break;
      }
    } else {
      MenuMain();
      if (session_.user_id == kInvalidSelection) {
        break;
      }
    }
  }
  return 0;
}

void ConsoleUi::MenuGuest() {
  PrintTitle("欢迎使用共享记账");
  std::cout << "1. 注册  2. 登录  0. 退出\n";
  const int choice = ReadInt("请选择：", 0);
  switch (choice) {
    case 1:
      DoRegister();
      break;
    case 2:
      DoLogin();
      break;
    case 0:
      session_.user_id = kInvalidSelection;
      break;
    default:
      std::cout << "无效选项\n";
      break;
  }
}

void ConsoleUi::MenuMain() {
  PrintTitle("主菜单 - " + session_.nickname);
  std::cout << "当前账本：" << (current_ledger_id_ == kInvalidId
                                   ? std::string("未选择")
                                   : LedgerLabel(current_ledger_id_))
            << "\n";
  std::cout << "1. 账本管理  2. 记录管理  3. 审核中心  4. 查询统计\n";
  std::cout << "5. 预算管理  6. 结算      7. 成员管理  8. 操作日志\n";
  std::cout << "0. 退出登录\n";
  const int choice = ReadInt("请选择：", -1);
  switch (choice) {
    case 1:
      MenuLedgers();
      break;
    case 2:
      MenuRecords();
      break;
    case 3:
      MenuReview();
      break;
    case 4:
      MenuQuery();
      break;
    case 5:
      MenuBudget();
      break;
    case 6:
      MenuSettlement();
      break;
    case 7:
      MenuMembers();
      break;
    case 8:
      MenuLogs();
      break;
    case 0:
      session_ = Session();
      current_ledger_id_ = kInvalidId;
      break;
    default:
      break;
  }
}

void ConsoleUi::MenuLedgers() {
  PrintTitle("账本管理");
  std::cout << "1. 查看我的账本  2. 创建账本  3. 选择账本  4. 解散当前账本  0. 返回\n";
  const int choice = ReadInt("请选择：", 0);
  if (choice == 1) {
    DoListLedgers();
  } else if (choice == 2) {
    DoCreateLedger();
  } else if (choice == 3) {
    DoListLedgers();
    const int index = ReadInt("输入序号选择账本（0 取消）：", 0);
    const auto list = ledgers_.ListLedgersOf(session_.user_id);
    if (index > 0 && static_cast<std::size_t>(index) <= list.size()) {
      current_ledger_id_ = list[index - 1]->id;
      std::cout << "已切换账本：" << LedgerLabel(current_ledger_id_) << "\n";
    }
  } else if (choice == 4) {
    if (EnsureLedger()) {
      PrintStatus(
          ledgers_.DissolveLedger(session_.user_id, current_ledger_id_));
    }
  }
}

void ConsoleUi::MenuRecords() {
  PrintTitle("记录管理");
  std::cout << "1. 记一笔  2. 查看记录  3. 修改草稿  4. 撤回草稿\n";
  std::cout << "5. 提交审核  6. 作废记录  0. 返回\n";
  const int choice = ReadInt("请选择：", 0);
  switch (choice) {
    case 1:
      DoAddRecord();
      break;
    case 2:
      DoShowRecords();
      break;
    case 3:
      DoEditRecord();
      break;
    case 4: {
      if (!EnsureLedger()) {
        return;
      }
      const int64_t id = ReadInt("记录ID：", 0);
      PrintStatus(records_.Withdraw(session_.user_id, id));
      break;
    }
    case 5: {
      if (!EnsureLedger()) {
        return;
      }
      const int64_t id = ReadInt("记录ID：", 0);
      PrintStatus(records_.Submit(session_.user_id, id));
      break;
    }
    case 6: {
      if (!EnsureLedger()) {
        return;
      }
      const int64_t id = ReadInt("记录ID：", 0);
      const std::string reason = ReadLine("作废原因：");
      PrintStatus(records_.Void(session_.user_id, id, reason));
      break;
    }
    default:
      break;
  }
}

void ConsoleUi::MenuReview() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("审核中心");
  const auto records = records_.ListByLedger(current_ledger_id_);
  int pending = 0;
  for (const Record& record : records) {
    if (record.status == RecordStatus::kPending) {
      PrintRecordLine(record);
      ++pending;
    }
  }
  if (pending == 0) {
    std::cout << "当前没有待审核记录\n";
    return;
  }
  const int64_t id = ReadInt("记录ID（0 返回）：", 0);
  if (id <= 0) {
    return;
  }
  std::cout << "1. 通过  2. 驳回  0. 取消\n";
  const int action = ReadInt("请选择：", 0);
  if (action == 1) {
    PrintStatus(records_.Approve(session_.user_id, id));
  } else if (action == 2) {
    const std::string reason = ReadLine("驳回原因：");
    PrintStatus(records_.Reject(session_.user_id, id, reason));
  }
}

void ConsoleUi::MenuQuery() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("查询统计");
  std::cout << "1. 组合查询  2. 分类统计  3. 成员统计  0. 返回\n";
  const int choice = ReadInt("请选择：", 0);
  if (choice == 1) {
    DoQuery();
  } else if (choice == 2) {
    DoCategoryStats();
  } else if (choice == 3) {
    DoMemberStats();
  }
}

void ConsoleUi::MenuBudget() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("预算管理");
  std::cout << "1. 设置预算  2. 查看预算  0. 返回\n";
  const int choice = ReadInt("请选择：", 0);
  if (choice == 1) {
    DoSetBudget();
  } else if (choice == 2) {
    DoListBudgets();
  }
}

void ConsoleUi::MenuSettlement() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("结算");
  std::cout << "1. 发起结算  2. 查看历史结算单  0. 返回\n";
  const int choice = ReadInt("请选择：", 0);
  if (choice == 1) {
    DoSettle();
  } else if (choice == 2) {
    DoListSettlements();
  }
}

void ConsoleUi::MenuMembers() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("成员管理");
  std::cout << "1. 查看成员  2. 邀请成员  3. 移除成员  4. 调整角色  0. 返回\n";
  const int choice = ReadInt("请选择：", 0);
  if (choice == 1) {
    DoListMembers();
  } else if (choice == 2) {
    DoInviteMember();
  } else if (choice == 3) {
    DoRemoveMember();
  } else if (choice == 4) {
    DoChangeRole();
  }
}

void ConsoleUi::MenuLogs() {
  if (!EnsureLedger()) {
    return;
  }
  DoSearchLogs();
}

bool ConsoleUi::EnsureLoggedIn() {
  if (!session_.logged_in) {
    std::cout << "请先登录\n";
    return false;
  }
  return true;
}

bool ConsoleUi::EnsureLedger() {
  if (!EnsureLoggedIn()) {
    return false;
  }
  if (current_ledger_id_ == kInvalidId) {
    std::cout << "请先在【账本管理】中选择或创建账本\n";
    return false;
  }
  return true;
}

void ConsoleUi::DoRegister() {
  PrintTitle("注册");
  const std::string username = ReadLine("用户名：");
  const std::string password = ReadLine("密码（至少6位）：");
  const std::string nickname = ReadLine("昵称（可空）：");
  PrintStatus(auth_.Register(username, password, nickname, nullptr));
}

void ConsoleUi::DoLogin() {
  PrintTitle("登录");
  const std::string username = ReadLine("用户名：");
  const std::string password = ReadLine("密码：");
  const Status status = auth_.Login(username, password, &session_);
  PrintStatus(status);
}

void ConsoleUi::DoCreateLedger() {
  if (!EnsureLoggedIn()) {
    return;
  }
  PrintTitle("创建账本");
  const std::string name = ReadLine("账本名称：");
  int64_t ledger_id = kInvalidId;
  const Status status =
      ledgers_.CreateLedger(session_.user_id, name, &ledger_id);
  PrintStatus(status);
  if (status.ok) {
    current_ledger_id_ = ledger_id;
    std::cout << "已自动切换到新账本\n";
  }
}

void ConsoleUi::DoListLedgers() {
  if (!EnsureLoggedIn()) {
    return;
  }
  PrintTitle("我的账本");
  const auto list = ledgers_.ListLedgersOf(session_.user_id);
  if (list.empty()) {
    std::cout << "暂无账本，请先创建\n";
    return;
  }
  int index = 1;
  for (const Ledger* ledger : list) {
    Role role = Role::kMember;
    ledgers_.IsMember(ledger->id, session_.user_id, &role);
    std::cout << index++ << ". " << ledger->name << "  [" << RoleName(role)
              << "]  " << (ledger->status == LedgerStatus::kOpen ? "开启"
                                                                 : "已解散")
              << "\n";
  }
}

void ConsoleUi::DoAddRecord() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("记一笔");
  const int type_choice = ReadInt("收支类型（1 收入 / 2 支出）：", 2);
  const RecordType type =
      type_choice == 1 ? RecordType::kIncome : RecordType::kExpense;
  const int64_t category_id = PickCategory(type);
  if (category_id == kInvalidId) {
    return;
  }
  const std::string money_text = ReadMoneyText("金额（元，最多两位小数）：");
  int64_t amount_cents = 0;
  if (!util::ParseMoney(money_text, &amount_cents)) {
    std::cout << "[失败] 金额非法：必须为正数且最多两位小数\n";
    return;
  }
  const std::time_t record_time = ReadRecordTime();
  const std::string note = ReadLine("备注（可空）：");
  const std::string idempotency_key = util::RandomHex(8);
  Record created;
  const Status status =
      records_.Create(session_.user_id, current_ledger_id_, type, amount_cents,
                      category_id, record_time, note, idempotency_key,
                      &created);
  PrintStatus(status);
  if (status.ok) {
    PrintRecordLine(created);
    std::cout << "本次请求幂等键：" << idempotency_key << "\n";
  }
}

void ConsoleUi::DoEditRecord() {
  if (!EnsureLedger()) {
    return;
  }
  const int64_t id = ReadInt("记录ID：", 0);
  const Record* record = records_.FindRecord(id);
  if (record == nullptr) {
    std::cout << "[失败] 记录不存在\n";
    return;
  }
  const int64_t category_id = PickCategory(record->type);
  if (category_id == kInvalidId) {
    return;
  }
  const std::string money_text = ReadMoneyText("新金额（元）：");
  int64_t amount_cents = 0;
  if (!util::ParseMoney(money_text, &amount_cents)) {
    std::cout << "[失败] 金额非法\n";
    return;
  }
  const std::time_t record_time = ReadRecordTime();
  const std::string note = ReadLine("新备注（可空）：");
  PrintStatus(records_.Edit(session_.user_id, id, amount_cents, category_id,
                            record_time, note));
}

void ConsoleUi::DoShowRecords() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("记录列表 - " + LedgerLabel(current_ledger_id_));
  const auto list = records_.ListByLedger(current_ledger_id_);
  if (list.empty()) {
    std::cout << "暂无记录\n";
    return;
  }
  for (const Record& record : list) {
    PrintRecordLine(record);
    std::cout << "      创建人 " << UserLabel(record.creator_id) << " 类别 "
              << ledgers_.CategoryName(record.category_id);
    if (!record.reject_reason.empty()) {
      std::cout << " 驳回原因 " << record.reject_reason;
    }
    if (!record.void_reason.empty()) {
      std::cout << " 作废原因 " << record.void_reason;
    }
    if (!record.note.empty()) {
      std::cout << " 备注 " << record.note;
    }
    std::cout << "\n";
  }
}

void ConsoleUi::DoQuery() {
  if (!EnsureLedger()) {
    return;
  }
  PrintTitle("组合查询");
  QueryCondition condition;
  const std::string category_text = ReadLine("类别ID（回车跳过）：");
  if (!category_text.empty()) {
    condition.has_category = true;
    condition.category_id = std::stoll(category_text);
  }
  const std::string member_text = ReadLine("成员ID（回车跳过）：");
  if (!member_text.empty()) {
    condition.has_member = true;
    condition.member_id = std::stoll(member_text);
  }
  const std::string begin_text = ReadLine("起始时间 YYYY-MM-DD（回车跳过）：");
  const std::string end_text = ReadLine("结束时间 YYYY-MM-DD（回车跳过）：");
  std::time_t begin = 0;
  std::time_t end = 0;
  if (!begin_text.empty() && util::ParseDate(begin_text, &begin)) {
    condition.has_time = true;
    condition.begin_time = begin;
  }
  if (!end_text.empty() && util::ParseDate(end_text, &end)) {
    condition.has_time = true;
    condition.end_time = end + 86399;
  }
  const std::string min_text = ReadLine("最小金额（回车跳过）：");
  const std::string max_text = ReadLine("最大金额（回车跳过）：");
  int64_t min_cents = 0;
  int64_t max_cents = 0;
  if (!min_text.empty() && util::ParseMoney(min_text, &min_cents)) {
    condition.has_amount = true;
    condition.min_cents = min_cents;
  }
  if (!max_text.empty() && util::ParseMoney(max_text, &max_cents)) {
    condition.has_amount = true;
    condition.max_cents = max_cents;
  }
  const auto result = query_.Query(current_ledger_id_, condition);
  std::cout << "命中 " << result.size() << " 条：\n";
  for (const Record& record : result) {
    PrintRecordLine(record);
  }
}

void ConsoleUi::DoCategoryStats() {
  PrintTitle("分类统计");
  const auto stats = query_.CategoryStats(current_ledger_id_, false, 0, 0);
  for (const CategoryStat& stat : stats) {
    std::cout << "  " << stat.category_name << "  收入 "
              << util::FormatMoney(stat.income_cents) << "  支出 "
              << util::FormatMoney(stat.expense_cents) << "  笔数 " << stat.count
              << "\n";
  }
  std::cout << "（口径：仅已审核且未作废记录）\n";
}

void ConsoleUi::DoMemberStats() {
  PrintTitle("成员统计");
  const auto stats = query_.MemberStats(current_ledger_id_);
  for (const MemberStat& stat : stats) {
    std::cout << "  " << stat.member_name << "  收入 "
              << util::FormatMoney(stat.income_cents) << "  支出 "
              << util::FormatMoney(stat.expense_cents) << "  笔数 " << stat.count
              << "\n";
  }
}

void ConsoleUi::DoSetBudget() {
  PrintTitle("设置预算");
  const int64_t category_id = PickCategory(RecordType::kExpense);
  if (category_id == kInvalidId) {
    return;
  }
  const int year = ReadInt("年份（如 2026）：", 2026);
  const int month = ReadInt("月份（1-12）：", 1);
  const std::string money_text = ReadMoneyText("预算上限（元）：");
  int64_t limit_cents = 0;
  if (!util::ParseMoney(money_text, &limit_cents)) {
    std::cout << "[失败] 预算金额非法\n";
    return;
  }
  PrintStatus(budgets_.SetBudget(session_.user_id, current_ledger_id_,
                                 category_id, year, month, limit_cents,
                                 nullptr));
}

void ConsoleUi::DoListBudgets() {
  PrintTitle("预算一览");
  const int year = ReadInt("年份（0 表示全部）：", 0);
  const int month = ReadInt("月份（0 表示全部）：", 0);
  const auto views = budgets_.ListBudgets(current_ledger_id_, year, month);
  if (views.empty()) {
    std::cout << "暂无预算\n";
    return;
  }
  for (const BudgetView& view : views) {
    std::cout << "  " << view.category_name << " " << view.year << "-"
              << view.month << "  已用 " << util::FormatMoney(view.used_cents)
              << " / 上限 " << util::FormatMoney(view.limit_cents);
    if (view.over_budget) {
      std::cout << "  [超预算]";
    }
    std::cout << "\n";
  }
}

void ConsoleUi::DoSettle() {
  PrintTitle("发起结算");
  int64_t settlement_id = kInvalidId;
  const Status status =
      settlements_.Settle(session_.user_id, current_ledger_id_, &settlement_id);
  PrintStatus(status);
  if (!status.ok) {
    return;
  }
  const Settlement* settlement = settlements_.FindSettlement(settlement_id);
  if (settlement != nullptr) {
    std::cout << "结算单 #" << settlement->id << "  记录 "
              << settlement->record_count << " 笔  收入 "
              << util::FormatMoney(settlement->total_income_cents) << "  支出 "
              << util::FormatMoney(settlement->total_expense_cents) << "\n";
  }
  for (const MemberNet& net : settlements_.ComputeNet(settlement_id)) {
    std::cout << "  " << net.member_name << "  "
              << (net.net_cents >= 0 ? "应收 " : "应付 ")
              << util::FormatMoney(net.net_cents < 0 ? -net.net_cents
                                                     : net.net_cents)
              << "\n";
  }
}

void ConsoleUi::DoListSettlements() {
  PrintTitle("历史结算单");
  const auto list = settlements_.ListSettlements(current_ledger_id_);
  if (list.empty()) {
    std::cout << "暂无结算单\n";
    return;
  }
  for (const Settlement& settlement : list) {
    std::cout << "  #" << settlement.id << "  "
              << util::FormatTimeShort(settlement.settled_at) << "  记录 "
              << settlement.record_count << " 笔\n";
  }
  const int64_t id = ReadInt("查看明细的结算单ID（0 返回）：", 0);
  if (id <= 0) {
    return;
  }
  for (const SettlementItem& item : settlements_.ListItems(id)) {
    std::cout << "  记录#" << item.record_id << " 归属 "
              << UserLabel(item.owner_id) << " "
              << RecordTypeName(item.type) << " "
              << util::FormatMoney(item.amount_cents) << "\n";
  }
}

void ConsoleUi::DoInviteMember() {
  PrintTitle("邀请成员");
  const std::string username = ReadLine("被邀请人用户名：");
  const User* user = auth_.FindByUsername(username);
  if (user == nullptr) {
    std::cout << "[失败] 用户不存在\n";
    return;
  }
  std::cout << "角色：1 管理员  2 普通成员\n";
  const int role_choice = ReadInt("请选择：", 2);
  const Role role = role_choice == 1 ? Role::kAdmin : Role::kMember;
  PrintStatus(ledgers_.InviteMember(session_.user_id, current_ledger_id_,
                                    user->id, role));
}

void ConsoleUi::DoRemoveMember() {
  PrintTitle("移除成员");
  const int64_t user_id = ReadInt("成员用户ID：", 0);
  PrintStatus(ledgers_.RemoveMember(session_.user_id, current_ledger_id_,
                                    user_id));
}

void ConsoleUi::DoChangeRole() {
  PrintTitle("调整角色");
  const int64_t user_id = ReadInt("成员用户ID：", 0);
  std::cout << "新角色：1 管理员  2 普通成员\n";
  const int role_choice = ReadInt("请选择：", 2);
  const Role role = role_choice == 1 ? Role::kAdmin : Role::kMember;
  PrintStatus(ledgers_.ChangeRole(session_.user_id, current_ledger_id_, user_id,
                                  role));
}

void ConsoleUi::DoListMembers() {
  PrintTitle("成员列表");
  for (const LedgerMember& member : ledgers_.ListMembers(current_ledger_id_)) {
    std::cout << "  用户#" << member.user_id << " "
              << UserLabel(member.user_id) << "  " << RoleName(member.role)
              << (member.active ? "  在册" : "  已退出") << "\n";
  }
}

void ConsoleUi::DoSearchLogs() {
  PrintTitle("操作日志");
  const std::string op_type = ReadLine("操作类型（回车表示全部）：");
  const auto logs =
      logs_.Search(current_ledger_id_, op_type, kInvalidId, 0, 0);
  if (logs.empty()) {
    std::cout << "暂无日志\n";
    return;
  }
  for (const OperationLog& log : logs) {
    std::cout << "  " << util::FormatTimeShort(log.created_at) << " "
              << UserLabel(log.operator_id) << " " << log.op_type << " "
              << log.target_type << "#" << log.target_id << "  "
              << log.before_summary << " -> " << log.after_summary << "\n";
  }
}

int64_t ConsoleUi::PickCategory(RecordType type) {
  const auto categories = ledgers_.ListCategories(current_ledger_id_);
  std::cout << "可选类别：\n";
  std::vector<const Category*> matched;
  int index = 1;
  for (const Category& category : categories) {
    if (category.type != type) {
      continue;
    }
    matched.push_back(&category);
    std::cout << "  " << index++ << ". " << category.name << " (ID "
              << category.id << ")\n";
  }
  if (matched.empty()) {
    std::cout << "[失败] 无可用类别\n";
    return kInvalidId;
  }
  const int choice = ReadInt("选择类别序号：", 1);
  if (choice < 1 || static_cast<std::size_t>(choice) > matched.size()) {
    std::cout << "[失败] 类别序号无效\n";
    return kInvalidId;
  }
  return matched[choice - 1]->id;
}

std::time_t ConsoleUi::ReadRecordTime() {
  const std::string text = ReadLine("记录时间 YYYY-MM-DD HH:MM（回车使用当前时间）：");
  if (text.empty()) {
    return util::Now();
  }
  std::time_t value = 0;
  if (!util::ParseTime(text, &value)) {
    std::cout << "时间格式非法，改用当前时间\n";
    return util::Now();
  }
  return value;
}

}  // namespace accounting
