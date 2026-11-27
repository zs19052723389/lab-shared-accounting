// Copyright 2026 Zhou Shuai. All rights reserved.
// 多人共享记账系统 - 领域模型定义
// 对应实验二 UML 类图中的实体与枚举。

#ifndef CODE_INCLUDE_MODEL_H_
#define CODE_INCLUDE_MODEL_H_

#include <cstdint>
#include <ctime>
#include <string>

namespace accounting {

// 无效主键，用于表示“未找到”。
constexpr int64_t kInvalidId = -1;

// 账本角色：创建者 / 管理员 / 普通成员。
enum class Role {
  kCreator = 0,
  kAdmin = 1,
  kMember = 2,
};

// 收支类型。
enum class RecordType {
  kIncome = 0,
  kExpense = 1,
};

// 收支记录四态：草稿、待审核、已审核、已作废。
enum class RecordStatus {
  kDraft = 0,
  kPending = 1,
  kApproved = 2,
  kVoided = 3,
};

// 账本状态。
enum class LedgerStatus {
  kOpen = 0,
  kDissolved = 1,
};

const char* RoleName(Role role);
const char* RecordTypeName(RecordType type);
const char* RecordStatusName(RecordStatus status);

// 用户实体。密码只保存加盐哈希，不保存明文。
struct User {
  int64_t id = kInvalidId;
  std::string username;
  std::string salt;
  std::string password_hash;
  std::string nickname;
  std::time_t created_at = 0;
};

// 账本实体。
struct Ledger {
  int64_t id = kInvalidId;
  std::string name;
  int64_t creator_id = kInvalidId;
  LedgerStatus status = LedgerStatus::kOpen;
  std::time_t created_at = 0;
};

// 账本成员关系实体。active=false 表示已退出。
struct LedgerMember {
  int64_t id = kInvalidId;
  int64_t ledger_id = kInvalidId;
  int64_t user_id = kInvalidId;
  Role role = Role::kMember;
  bool active = true;
  std::time_t joined_at = 0;
};

// 收支类别实体。
struct Category {
  int64_t id = kInvalidId;
  int64_t ledger_id = kInvalidId;
  std::string name;
  RecordType type = RecordType::kExpense;
};

// 收支记录实体。金额以“分”为单位保存，避免浮点误差。
struct Record {
  int64_t id = kInvalidId;
  int64_t ledger_id = kInvalidId;
  int64_t creator_id = kInvalidId;
  RecordType type = RecordType::kExpense;
  int64_t amount_cents = 0;
  int64_t category_id = kInvalidId;
  std::time_t record_time = 0;
  RecordStatus status = RecordStatus::kDraft;
  std::string reject_reason;
  std::string void_reason;
  std::string fingerprint;
  std::string idempotency_key;
  std::string note;
  int version = 0;
  std::time_t created_at = 0;
  std::time_t updated_at = 0;
};

// 预算实体：按账本、类别、年月设置支出上限。
struct Budget {
  int64_t id = kInvalidId;
  int64_t ledger_id = kInvalidId;
  int64_t category_id = kInvalidId;
  int year = 0;
  int month = 0;
  int64_t limit_cents = 0;
  std::time_t created_at = 0;
};

// 结算单实体。历史结算单固化不变。
struct Settlement {
  int64_t id = kInvalidId;
  int64_t ledger_id = kInvalidId;
  std::time_t settled_at = 0;
  int64_t operator_id = kInvalidId;
  int record_count = 0;
  int64_t total_income_cents = 0;
  int64_t total_expense_cents = 0;
};

// 结算明细：固化源记录归属，可反查。
struct SettlementItem {
  int64_t id = kInvalidId;
  int64_t settlement_id = kInvalidId;
  int64_t record_id = kInvalidId;
  int64_t owner_id = kInvalidId;
  int64_t amount_cents = 0;
  RecordType type = RecordType::kExpense;
};

// 关键操作日志。
struct OperationLog {
  int64_t id = kInvalidId;
  int64_t ledger_id = kInvalidId;
  int64_t operator_id = kInvalidId;
  std::string op_type;
  std::string target_type;
  int64_t target_id = kInvalidId;
  std::string before_summary;
  std::string after_summary;
  std::time_t created_at = 0;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_MODEL_H_
