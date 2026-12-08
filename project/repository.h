// Copyright 2026 Zhou Shuai. All rights reserved.
// 数据访问层：内存实体集合 + 文本文件持久化。
// 对应实验二组件图中的 DAO 组件。

#ifndef CODE_REPOSITORY_H_
#define CODE_REPOSITORY_H_

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "model.h"

namespace accounting {

class Repository {
 public:
  explicit Repository(std::string data_dir);

  // 从数据目录加载全部实体；目录不存在时自动创建。
  bool Load();

  // 将全部实体写回数据目录。
  bool Save() const;

  // 全局互斥量，模拟数据库事务的串行化。
  std::mutex& mutex() { return mutex_; }

  std::vector<User>& users() { return users_; }
  std::vector<Ledger>& ledgers() { return ledgers_; }
  std::vector<LedgerMember>& members() { return members_; }
  std::vector<Category>& categories() { return categories_; }
  std::vector<Record>& records() { return records_; }
  std::vector<Budget>& budgets() { return budgets_; }
  std::vector<Settlement>& settlements() { return settlements_; }
  std::vector<SettlementItem>& settlement_items() { return settlement_items_; }
  std::vector<OperationLog>& logs() { return logs_; }

  const std::vector<User>& users() const { return users_; }
  const std::vector<Ledger>& ledgers() const { return ledgers_; }
  const std::vector<LedgerMember>& members() const { return members_; }
  const std::vector<Category>& categories() const { return categories_; }
  const std::vector<Record>& records() const { return records_; }
  const std::vector<Budget>& budgets() const { return budgets_; }
  const std::vector<Settlement>& settlements() const { return settlements_; }
  const std::vector<SettlementItem>& settlement_items() const {
    return settlement_items_;
  }
  const std::vector<OperationLog>& logs() const { return logs_; }

  // 分配新主键。
  int64_t NewUserId();
  int64_t NewLedgerId();
  int64_t NewMemberId();
  int64_t NewCategoryId();
  int64_t NewRecordId();
  int64_t NewBudgetId();
  int64_t NewSettlementId();
  int64_t NewSettlementItemId();
  int64_t NewLogId();

  const std::string& data_dir() const { return data_dir_; }

 private:
  bool LoadUsers();
  bool LoadLedgers();
  bool LoadMembers();
  bool LoadCategories();
  bool LoadRecords();
  bool LoadBudgets();
  bool LoadSettlements();
  bool LoadSettlementItems();
  bool LoadLogs();

  bool SaveEntity(const std::string& file_name,
                  const std::vector<std::string>& lines) const;

  bool ReadLines(const std::string& file_name,
                 std::vector<std::vector<std::string>>* rows) const;

  bool ReadFirstLine(const std::string& file_name, std::string* out) const;

  std::string data_dir_;
  std::mutex mutex_;

  std::vector<User> users_;
  std::vector<Ledger> ledgers_;
  std::vector<LedgerMember> members_;
  std::vector<Category> categories_;
  std::vector<Record> records_;
  std::vector<Budget> budgets_;
  std::vector<Settlement> settlements_;
  std::vector<SettlementItem> settlement_items_;
  std::vector<OperationLog> logs_;

  int64_t next_user_id_ = 1;
  int64_t next_ledger_id_ = 1;
  int64_t next_member_id_ = 1;
  int64_t next_category_id_ = 1;
  int64_t next_record_id_ = 1;
  int64_t next_budget_id_ = 1;
  int64_t next_settlement_id_ = 1;
  int64_t next_settlement_item_id_ = 1;
  int64_t next_log_id_ = 1;
};

}  // namespace accounting

#endif  // CODE_REPOSITORY_H_
