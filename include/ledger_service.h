// Copyright 2026 Zhou Shuai. All rights reserved.
// 账本管理模块：账本、成员关系、角色与权限矩阵。
// 对应实验二 UML 类图中的 Ledger / LedgerMember / LedgerService / PermissionService。

#ifndef CODE_INCLUDE_LEDGER_SERVICE_H_
#define CODE_INCLUDE_LEDGER_SERVICE_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "log_service.h"
#include "model.h"
#include "repository.h"
#include "status.h"

namespace accounting {

// 受权限控制的操作。
enum class Action {
  kCreateLedger = 0,
  kDissolveLedger,
  kInviteMember,
  kRemoveMember,
  kChangeRole,
  kAddRecord,
  kEditOwnRecord,
  kWithdrawRecord,
  kVoidRecord,
  kReviewRecord,
  kSettle,
  kViewLog,
  kSetBudget,
};

class LedgerService {
 public:
  LedgerService(Repository* repository, LogService* logs)
      : repository_(repository), logs_(logs) {}

  // 创建账本，创建者自动成为创建者角色，并初始化默认类别。
  Status CreateLedger(int64_t user_id, const std::string& name,
                      int64_t* ledger_id);

  // 解散账本，仅创建者可执行。
  Status DissolveLedger(int64_t user_id, int64_t ledger_id);

  const Ledger* FindLedger(int64_t ledger_id) const;

  // 查找有效成员关系（active=true），未找到返回 nullptr。
  const LedgerMember* FindActiveMember(int64_t ledger_id,
                                       int64_t user_id) const;

  // 查找任意成员关系（含已退出）。
  const LedgerMember* FindMember(int64_t ledger_id, int64_t user_id) const;

  // 判断用户是否为账本有效成员，并输出角色。
  bool IsMember(int64_t ledger_id, int64_t user_id, Role* role) const;

  // 权限矩阵校验：未列明操作一律拒绝。
  bool CheckPermission(int64_t ledger_id, int64_t user_id,
                       Action action) const;

  // 邀请成员，默认可指定角色（不能为创建者）。
  Status InviteMember(int64_t operator_id, int64_t ledger_id,
                      int64_t target_user_id, Role role);

  // 移除成员；创建者不可被移除，历史记录保留。
  Status RemoveMember(int64_t operator_id, int64_t ledger_id,
                      int64_t target_user_id);

  // 调整成员角色；创建者不可被降级。
  Status ChangeRole(int64_t operator_id, int64_t ledger_id,
                    int64_t target_user_id, Role new_role);

  // 列出账本全部成员（含已退出）。
  std::vector<LedgerMember> ListMembers(int64_t ledger_id) const;

  // 列出用户参与的有效账本。
  std::vector<const Ledger*> ListLedgersOf(int64_t user_id) const;

  // 取得或创建类别。
  int64_t EnsureCategory(int64_t ledger_id, const std::string& name,
                         RecordType type);

  // 列出账本类别。
  std::vector<Category> ListCategories(int64_t ledger_id) const;

  std::string CategoryName(int64_t category_id) const;

 private:
  bool RoleAllowed(Role role, Action action) const;
  void CreateDefaultCategories(int64_t ledger_id);

  Repository* repository_;
  LogService* logs_;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_LEDGER_SERVICE_H_
