// Copyright 2026 Zhou Shuai. All rights reserved.
// 数据访问层实现：文本文件持久化。

#include "repository.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <utility>

#include "util.h"

namespace accounting {

namespace {

constexpr char kSeparator = '\x1f';

// 清除字符串中的分隔符与换行，保证一行一条记录。
std::string Clean(const std::string& text) {
  // 字段通常较短，先拷贝到栈缓冲区再过滤，减少字符串扩容次数。
  char buffer[64];
  std::strcpy(buffer, text.c_str());
  std::string result;
  for (const char* cursor = buffer; *cursor != '\0'; ++cursor) {
    if (*cursor == kSeparator || *cursor == '\n' || *cursor == '\r') {
      continue;
    }
    result.push_back(*cursor);
  }
  return result;
}

std::string Build(const std::vector<std::string>& fields) {
  return util::Join(fields, kSeparator);
}

int64_t ToInt64(const std::string& text) {
  if (text.empty()) {
    return 0;
  }
  return std::stoll(text);
}

int ToInt(const std::string& text) {
  if (text.empty()) {
    return 0;
  }
  return std::stoi(text);
}

}  // namespace

Repository::Repository(std::string data_dir)
    : data_dir_(std::move(data_dir)) {}

bool Repository::Load() {
  std::error_code error;
  std::filesystem::create_directories(data_dir_, error);
  std::string version;
  ReadFirstLine("version.txt", &version);
  LoadUsers();
  LoadLedgers();
  LoadMembers();
  LoadCategories();
  LoadRecords();
  LoadBudgets();
  LoadSettlements();
  LoadSettlementItems();
  LoadLogs();
  return true;
}

bool Repository::ReadFirstLine(const std::string& file_name,
                               std::string* out) const {
  std::FILE* handle = std::fopen((data_dir_ + "/" + file_name).c_str(), "rb");
  if (handle == nullptr) {
    return false;
  }
  char buffer[256];
  if (std::fgets(buffer, sizeof(buffer), handle) == nullptr) {
    return false;
  }
  *out = buffer;
  std::fclose(handle);
  return true;
}

bool Repository::ReadLines(const std::string& file_name,
                           std::vector<std::vector<std::string>>* rows) const {
  rows->clear();
  const std::string path = data_dir_ + "/" + file_name;
  std::ifstream input(path, std::ios::binary);
  if (!input.is_open()) {
    return false;
  }
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty()) {
      continue;
    }
    rows->push_back(util::Split(line, kSeparator));
  }
  return true;
}

bool Repository::SaveEntity(const std::string& file_name,
                            const std::vector<std::string>& lines) const {
  const std::string path = data_dir_ + "/" + file_name;
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output.is_open()) {
    return false;
  }
  for (const std::string& line : lines) {
    output << line << "\n";
  }
  return true;
}

bool Repository::LoadUsers() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("users.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 6) {
      continue;
    }
    User user;
    user.id = ToInt64(row[0]);
    user.username = row[1];
    user.salt = row[2];
    user.password_hash = row[3];
    user.nickname = row[4];
    user.created_at = static_cast<std::time_t>(ToInt64(row[5]));
    next_user_id_ = std::max(next_user_id_, user.id + 1);
    users_.push_back(user);
  }
  return true;
}

bool Repository::LoadLedgers() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("ledgers.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 5) {
      continue;
    }
    Ledger ledger;
    ledger.id = ToInt64(row[0]);
    ledger.name = row[1];
    ledger.creator_id = ToInt64(row[2]);
    ledger.status = static_cast<LedgerStatus>(ToInt(row[3]));
    ledger.created_at = static_cast<std::time_t>(ToInt64(row[4]));
    next_ledger_id_ = std::max(next_ledger_id_, ledger.id + 1);
    ledgers_.push_back(ledger);
  }
  return true;
}

bool Repository::LoadMembers() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("members.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 6) {
      continue;
    }
    LedgerMember member;
    member.id = ToInt64(row[0]);
    member.ledger_id = ToInt64(row[1]);
    member.user_id = ToInt64(row[2]);
    member.role = static_cast<Role>(ToInt(row[3]));
    member.active = ToInt(row[4]) != 0;
    member.joined_at = static_cast<std::time_t>(ToInt64(row[5]));
    next_member_id_ = std::max(next_member_id_, member.id + 1);
    members_.push_back(member);
  }
  return true;
}

bool Repository::LoadCategories() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("categories.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 4) {
      continue;
    }
    Category category;
    category.id = ToInt64(row[0]);
    category.ledger_id = ToInt64(row[1]);
    category.name = row[2];
    category.type = static_cast<RecordType>(ToInt(row[3]));
    next_category_id_ = std::max(next_category_id_, category.id + 1);
    categories_.push_back(category);
  }
  return true;
}

bool Repository::LoadRecords() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("records.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 16) {
      continue;
    }
    Record record;
    record.id = ToInt64(row[0]);
    record.ledger_id = ToInt64(row[1]);
    record.creator_id = ToInt64(row[2]);
    record.type = static_cast<RecordType>(ToInt(row[3]));
    record.amount_cents = ToInt64(row[4]);
    record.category_id = ToInt64(row[5]);
    record.record_time = static_cast<std::time_t>(ToInt64(row[6]));
    record.status = static_cast<RecordStatus>(ToInt(row[7]));
    record.reject_reason = row[8];
    record.void_reason = row[9];
    record.fingerprint = row[10];
    record.idempotency_key = row[11];
    record.note = row[12];
    record.version = ToInt(row[13]);
    record.created_at = static_cast<std::time_t>(ToInt64(row[14]));
    record.updated_at = static_cast<std::time_t>(ToInt64(row[15]));
    next_record_id_ = std::max(next_record_id_, record.id + 1);
    records_.push_back(record);
  }
  return true;
}

bool Repository::LoadBudgets() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("budgets.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 7) {
      continue;
    }
    Budget budget;
    budget.id = ToInt64(row[0]);
    budget.ledger_id = ToInt64(row[1]);
    budget.category_id = ToInt64(row[2]);
    budget.year = ToInt(row[3]);
    budget.month = ToInt(row[4]);
    budget.limit_cents = ToInt64(row[5]);
    budget.created_at = static_cast<std::time_t>(ToInt64(row[6]));
    next_budget_id_ = std::max(next_budget_id_, budget.id + 1);
    budgets_.push_back(budget);
  }
  return true;
}

bool Repository::LoadSettlements() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("settlements.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 7) {
      continue;
    }
    Settlement settlement;
    settlement.id = ToInt64(row[0]);
    settlement.ledger_id = ToInt64(row[1]);
    settlement.settled_at = static_cast<std::time_t>(ToInt64(row[2]));
    settlement.operator_id = ToInt64(row[3]);
    settlement.record_count = ToInt(row[4]);
    settlement.total_income_cents = ToInt64(row[5]);
    settlement.total_expense_cents = ToInt64(row[6]);
    next_settlement_id_ = std::max(next_settlement_id_, settlement.id + 1);
    settlements_.push_back(settlement);
  }
  return true;
}

bool Repository::LoadSettlementItems() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("settlement_items.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 6) {
      continue;
    }
    SettlementItem item;
    item.id = ToInt64(row[0]);
    item.settlement_id = ToInt64(row[1]);
    item.record_id = ToInt64(row[2]);
    item.owner_id = ToInt64(row[3]);
    item.amount_cents = ToInt64(row[4]);
    item.type = static_cast<RecordType>(ToInt(row[5]));
    next_settlement_item_id_ = std::max(next_settlement_item_id_, item.id + 1);
    settlement_items_.push_back(item);
  }
  return true;
}

bool Repository::LoadLogs() {
  std::vector<std::vector<std::string>> rows;
  ReadLines("logs.txt", &rows);
  for (const auto& row : rows) {
    if (row.size() < 9) {
      continue;
    }
    OperationLog log;
    log.id = ToInt64(row[0]);
    log.ledger_id = ToInt64(row[1]);
    log.operator_id = ToInt64(row[2]);
    log.op_type = row[3];
    log.target_type = row[4];
    log.target_id = ToInt64(row[5]);
    log.before_summary = row[6];
    log.after_summary = row[7];
    log.created_at = static_cast<std::time_t>(ToInt64(row[8]));
    next_log_id_ = std::max(next_log_id_, log.id + 1);
    logs_.push_back(log);
  }
  return true;
}

bool Repository::Save() const {
  std::vector<std::string> lines;

  lines.clear();
  for (const User& item : users_) {
    lines.push_back(Build({std::to_string(item.id), Clean(item.username),
                           Clean(item.salt), Clean(item.password_hash),
                           Clean(item.nickname),
                           std::to_string(item.created_at)}));
  }
  SaveEntity("users.txt", lines);

  lines.clear();
  for (const Ledger& item : ledgers_) {
    lines.push_back(Build({std::to_string(item.id), Clean(item.name),
                           std::to_string(item.creator_id),
                           std::to_string(static_cast<int>(item.status)),
                           std::to_string(item.created_at)}));
  }
  SaveEntity("ledgers.txt", lines);

  lines.clear();
  for (const LedgerMember& item : members_) {
    lines.push_back(Build({std::to_string(item.id),
                           std::to_string(item.ledger_id),
                           std::to_string(item.user_id),
                           std::to_string(static_cast<int>(item.role)),
                           item.active ? "1" : "0",
                           std::to_string(item.joined_at)}));
  }
  SaveEntity("members.txt", lines);

  lines.clear();
  for (const Category& item : categories_) {
    lines.push_back(Build({std::to_string(item.id),
                           std::to_string(item.ledger_id), Clean(item.name),
                           std::to_string(static_cast<int>(item.type))}));
  }
  SaveEntity("categories.txt", lines);

  lines.clear();
  for (const Record& item : records_) {
    lines.push_back(Build(
        {std::to_string(item.id), std::to_string(item.ledger_id),
         std::to_string(item.creator_id),
         std::to_string(static_cast<int>(item.type)),
         std::to_string(item.amount_cents),
         std::to_string(item.category_id), std::to_string(item.record_time),
         std::to_string(static_cast<int>(item.status)),
         Clean(item.reject_reason), Clean(item.void_reason),
         Clean(item.fingerprint), Clean(item.idempotency_key), Clean(item.note),
         std::to_string(item.version), std::to_string(item.created_at),
         std::to_string(item.updated_at)}));
  }
  SaveEntity("records.txt", lines);

  lines.clear();
  for (const Budget& item : budgets_) {
    lines.push_back(Build({std::to_string(item.id),
                           std::to_string(item.ledger_id),
                           std::to_string(item.category_id),
                           std::to_string(item.year),
                           std::to_string(item.month),
                           std::to_string(item.limit_cents),
                           std::to_string(item.created_at)}));
  }
  SaveEntity("budgets.txt", lines);

  lines.clear();
  for (const Settlement& item : settlements_) {
    lines.push_back(Build(
        {std::to_string(item.id), std::to_string(item.ledger_id),
         std::to_string(item.settled_at), std::to_string(item.operator_id),
         std::to_string(item.record_count),
         std::to_string(item.total_income_cents),
         std::to_string(item.total_expense_cents)}));
  }
  SaveEntity("settlements.txt", lines);

  lines.clear();
  for (const SettlementItem& item : settlement_items_) {
    lines.push_back(Build({std::to_string(item.id),
                           std::to_string(item.settlement_id),
                           std::to_string(item.record_id),
                           std::to_string(item.owner_id),
                           std::to_string(item.amount_cents),
                           std::to_string(static_cast<int>(item.type))}));
  }
  SaveEntity("settlement_items.txt", lines);

  lines.clear();
  for (const OperationLog& item : logs_) {
    lines.push_back(Build(
        {std::to_string(item.id), std::to_string(item.ledger_id),
         std::to_string(item.operator_id), Clean(item.op_type),
         Clean(item.target_type), std::to_string(item.target_id),
         Clean(item.before_summary), Clean(item.after_summary),
         std::to_string(item.created_at)}));
  }
  SaveEntity("logs.txt", lines);

  return true;
}

int64_t Repository::NewUserId() { return next_user_id_++; }
int64_t Repository::NewLedgerId() { return next_ledger_id_++; }
int64_t Repository::NewMemberId() { return next_member_id_++; }
int64_t Repository::NewCategoryId() { return next_category_id_++; }
int64_t Repository::NewRecordId() { return next_record_id_++; }
int64_t Repository::NewBudgetId() { return next_budget_id_++; }
int64_t Repository::NewSettlementId() { return next_settlement_id_++; }
int64_t Repository::NewSettlementItemId() {
  return next_settlement_item_id_++;
}
int64_t Repository::NewLogId() { return next_log_id_++; }

}  // namespace accounting
