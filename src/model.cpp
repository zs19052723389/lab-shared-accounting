// Copyright 2026 Zhou Shuai. All rights reserved.
// 枚举名称转换。

#include "model.h"

namespace accounting {

const char* RoleName(Role role) {
  switch (role) {
    case Role::kCreator:
      return "创建者";
    case Role::kAdmin:
      return "管理员";
    case Role::kMember:
      return "普通成员";
  }
  return "未知";
}

const char* RecordTypeName(RecordType type) {
  switch (type) {
    case RecordType::kIncome:
      return "收入";
    case RecordType::kExpense:
      return "支出";
  }
  return "未知";
}

const char* RecordStatusName(RecordStatus status) {
  switch (status) {
    case RecordStatus::kDraft:
      return "草稿";
    case RecordStatus::kPending:
      return "待审核";
    case RecordStatus::kApproved:
      return "已审核";
    case RecordStatus::kVoided:
      return "已作废";
  }
  return "未知";
}

}  // namespace accounting
