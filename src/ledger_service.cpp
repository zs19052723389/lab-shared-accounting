// Copyright 2026 Zhou Shuai. All rights reserved.
// 账本管理模块实现。

#include "ledger_service.h"

#include <algorithm>

#include "util.h"

namespace accounting {

namespace {

const char* kDefaultExpenseCategories[] = {"餐饮", "交通", "购物", "居住",
                                           "娱乐", "医疗", "教育", "其他"};

const char* kDefaultIncomeCategories[] = {"工资", "奖金", "理财", "其他收入"};

}  // namespace

bool LedgerService::RoleAllowed(Role role, Action action) const {
  const bool is_creator = role == Role::kCreator;
  const bool is_admin = role == Role::kAdmin;
  const bool manager = is_creator || is_admin;
  switch (action) {
    case Action::kCreateLedger:
    case Action::kDissolveLedger:
      return is_creator;
    case Action::kInviteMember:
    case Action::kRemoveMember:
    case Action::kChangeRole:
    case Action::kVoidRecord:
    case Action::kReviewRecord:
    case Action::kSettle:
    case Action::kViewLog:
    case Action::kSetBudget:
      return manager;
    case Action::kAddRecord:
    case Action::kEditOwnRecord:
    case Action::kWithdrawRecord:
      return true;
  }
  return false;  // 未列明操作默认禁止。
}

void LedgerService::CreateDefaultCategories(int64_t ledger_id) {
  for (const char* name : kDefaultExpenseCategories) {
    Category category;
    category.id = repository_->NewCategoryId();
    category.ledger_id = ledger_id;
    category.name = name;
    category.type = RecordType::kExpense;
    repository_->categories().push_back(category);
  }
  for (const char* name : kDefaultIncomeCategories) {
    Category category;
    category.id = repository_->NewCategoryId();
    category.ledger_id = ledger_id;
    category.name = name;
    category.type = RecordType::kIncome;
    repository_->categories().push_back(category);
  }
}

Status LedgerService::CreateLedger(int64_t user_id, const std::string& name,
                                   int64_t* ledger_id) {
  const std::string clean_name = util::Trim(name);
  if (clean_name.empty()) {
    return Status::Error("账本名称不能为空");
  }
  if (clean_name.size() > 40) {
    return Status::Error("账本名称不能超过 40 个字符");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());

  Ledger ledger;
  ledger.id = repository_->NewLedgerId();
  ledger.name = clean_name;
  ledger.creator_id = user_id;
  ledger.status = LedgerStatus::kOpen;
  ledger.created_at = util::Now();
  repository_->ledgers().push_back(ledger);

  LedgerMember member;
  member.id = repository_->NewMemberId();
  member.ledger_id = ledger.id;
  member.user_id = user_id;
  member.role = Role::kCreator;
  member.active = true;
  member.joined_at = util::Now();
  repository_->members().push_back(member);

  CreateDefaultCategories(ledger.id);
  logs_->Write(ledger.id, user_id, "创建账本", "账本", ledger.id, "-",
               ledger.name);
  repository_->Save();
  if (ledger_id != nullptr) {
    *ledger_id = ledger.id;
  }
  return Status::Ok("账本创建成功");
}

Status LedgerService::DissolveLedger(int64_t user_id, int64_t ledger_id) {
  Ledger* ledger = nullptr;
  for (Ledger& item : repository_->ledgers()) {
    if (item.id == ledger_id) {
      ledger = &item;
      break;
    }
  }
  if (ledger == nullptr) {
    return Status::Error("账本不存在");
  }
  Role role = Role::kMember;
  if (!IsMember(ledger_id, user_id, &role)) {
    return Status::Error("无权限或资源不存在");
  }
  if (!RoleAllowed(role, Action::kDissolveLedger)) {
    return Status::Error("仅创建者可解散账本");
  }
  if (ledger->status == LedgerStatus::kDissolved) {
    return Status::Error("账本已解散");
  }
  ledger->status = LedgerStatus::kDissolved;
  logs_->Write(ledger_id, user_id, "解散账本", "账本", ledger_id, "开启",
               "已解散");
  repository_->Save();
  return Status::Ok("账本已解散");
}

const Ledger* LedgerService::FindLedger(int64_t ledger_id) const {
  for (const Ledger& ledger : repository_->ledgers()) {
    if (ledger.id == ledger_id) {
      return &ledger;
    }
  }
  return nullptr;
}

const LedgerMember* LedgerService::FindActiveMember(int64_t ledger_id,
                                                    int64_t user_id) const {
  for (const LedgerMember& member : repository_->members()) {
    if (member.ledger_id == ledger_id && member.user_id == user_id &&
        member.active) {
      return &member;
    }
  }
  return nullptr;
}

const LedgerMember* LedgerService::FindMember(int64_t ledger_id,
                                              int64_t user_id) const {
  for (const LedgerMember& member : repository_->members()) {
    if (member.ledger_id == ledger_id && member.user_id == user_id) {
      return &member;
    }
  }
  return nullptr;
}

bool LedgerService::IsMember(int64_t ledger_id, int64_t user_id,
                             Role* role) const {
  const LedgerMember* member = FindActiveMember(ledger_id, user_id);
  if (member == nullptr) {
    return false;
  }
  if (role != nullptr) {
    *role = member->role;
  }
  return true;
}

bool LedgerService::CheckPermission(int64_t ledger_id, int64_t user_id,
                                    Action action) const {
  Role role = Role::kMember;
  if (!IsMember(ledger_id, user_id, &role)) {
    return false;
  }
  return RoleAllowed(role, action);
}

Status LedgerService::InviteMember(int64_t operator_id, int64_t ledger_id,
                                   int64_t target_user_id, Role role) {
  if (role == Role::kCreator) {
    return Status::Error("不能邀请他人为创建者");
  }
  Role operator_role = Role::kMember;
  if (!IsMember(ledger_id, operator_id, &operator_role)) {
    return Status::Error("无权限或资源不存在");
  }
  if (!RoleAllowed(operator_role, Action::kInviteMember)) {
    return Status::Error("无权限邀请成员");
  }
  const Ledger* ledger = FindLedger(ledger_id);
  if (ledger == nullptr) {
    return Status::Error("账本不存在");
  }
  if (ledger->status == LedgerStatus::kDissolved) {
    return Status::Error("账本已解散，不能邀请成员");
  }
  const LedgerMember* existing = FindMember(ledger_id, target_user_id);
  if (existing != nullptr && existing->active) {
    return Status::Error("该用户已是账本成员");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());
  if (existing != nullptr) {
    for (LedgerMember& member : repository_->members()) {
      if (member.id == existing->id) {
        member.active = true;
        member.role = role;
        member.joined_at = util::Now();
        break;
      }
    }
  } else {
    LedgerMember member;
    member.id = repository_->NewMemberId();
    member.ledger_id = ledger_id;
    member.user_id = target_user_id;
    member.role = role;
    member.active = true;
    member.joined_at = util::Now();
    repository_->members().push_back(member);
  }
  logs_->Write(ledger_id, operator_id, "邀请成员", "用户", target_user_id, "-",
               RoleName(role));
  repository_->Save();
  return Status::Ok("成员邀请成功");
}

Status LedgerService::RemoveMember(int64_t operator_id, int64_t ledger_id,
                                   int64_t target_user_id) {
  Role operator_role = Role::kMember;
  if (!IsMember(ledger_id, operator_id, &operator_role)) {
    return Status::Error("无权限或资源不存在");
  }
  if (!RoleAllowed(operator_role, Action::kRemoveMember)) {
    return Status::Error("无权限移除成员");
  }
  const LedgerMember* target = FindActiveMember(ledger_id, target_user_id);
  if (target == nullptr) {
    return Status::Error("目标成员不存在");
  }
  if (target->role == Role::kCreator) {
    return Status::Error("创建者不可被移除，需先转让");
  }
  if (target_user_id == operator_id) {
    return Status::Error("不能移除自己");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());
  for (LedgerMember& member : repository_->members()) {
    if (member.id == target->id) {
      member.active = false;
      break;
    }
  }
  logs_->Write(ledger_id, operator_id, "移除成员", "用户", target_user_id,
               "在册", "已退出");
  repository_->Save();
  return Status::Ok("成员已移除");
}

Status LedgerService::ChangeRole(int64_t operator_id, int64_t ledger_id,
                                 int64_t target_user_id, Role new_role) {
  Role operator_role = Role::kMember;
  if (!IsMember(ledger_id, operator_id, &operator_role)) {
    return Status::Error("无权限或资源不存在");
  }
  if (!RoleAllowed(operator_role, Action::kChangeRole)) {
    return Status::Error("无权限调整角色");
  }
  if (new_role == Role::kCreator) {
    return Status::Error("不能调整他人为创建者");
  }
  const LedgerMember* target = FindActiveMember(ledger_id, target_user_id);
  if (target == nullptr) {
    return Status::Error("目标成员不存在");
  }
  if (target->role == Role::kCreator) {
    return Status::Error("创建者角色不可变更");
  }
  if (target_user_id == operator_id) {
    return Status::Error("不能调整自己的角色");
  }
  const std::string before = RoleName(target->role);
  for (LedgerMember& member : repository_->members()) {
    if (member.id == target->id) {
      member.role = new_role;
      break;
    }
  }
  logs_->Write(ledger_id, operator_id, "调整角色", "用户", target_user_id,
               before, RoleName(new_role));
  repository_->Save();
  return Status::Ok("角色调整成功");
}

std::vector<LedgerMember> LedgerService::ListMembers(int64_t ledger_id) const {
  std::vector<LedgerMember> result;
  for (const LedgerMember& member : repository_->members()) {
    if (member.ledger_id == ledger_id) {
      result.push_back(member);
    }
  }
  return result;
}

std::vector<const Ledger*> LedgerService::ListLedgersOf(
    int64_t user_id) const {
  std::vector<const Ledger*> result;
  for (const Ledger& ledger : repository_->ledgers()) {
    const LedgerMember* member = FindActiveMember(ledger.id, user_id);
    if (member != nullptr) {
      result.push_back(&ledger);
    }
  }
  return result;
}

int64_t LedgerService::EnsureCategory(int64_t ledger_id,
                                      const std::string& name,
                                      RecordType type) {
  for (const Category& category : repository_->categories()) {
    if (category.ledger_id == ledger_id && category.name == name &&
        category.type == type) {
      return category.id;
    }
  }
  Category category;
  category.id = repository_->NewCategoryId();
  category.ledger_id = ledger_id;
  category.name = name;
  category.type = type;
  repository_->categories().push_back(category);
  return category.id;
}

std::vector<Category> LedgerService::ListCategories(int64_t ledger_id) const {
  std::vector<Category> result;
  for (const Category& category : repository_->categories()) {
    if (category.ledger_id == ledger_id) {
      result.push_back(category);
    }
  }
  return result;
}

std::string LedgerService::CategoryName(int64_t category_id) const {
  for (const Category& category : repository_->categories()) {
    if (category.id == category_id) {
      return category.name;
    }
  }
  return "未知类别";
}

}  // namespace accounting
