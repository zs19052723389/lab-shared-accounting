// Copyright 2026 Zhou Shuai. All rights reserved.
// 记录管理模块实现。

#include "record_service.h"

#include <algorithm>

#include "sha256.h"
#include "util.h"

namespace accounting {

std::string RecordService::ComputeFingerprint(int64_t creator_id,
                                              int64_t amount_cents,
                                              int64_t category_id,
                                              std::time_t record_time) {
  const std::string raw = std::to_string(creator_id) + "|" +
                          std::to_string(amount_cents) + "|" +
                          std::to_string(category_id) + "|" +
                          std::to_string(util::TruncateToMinute(record_time));
  return Sha256::HexDigest(raw).substr(0, 32);
}

bool RecordService::CanTransit(RecordStatus from, RecordStatus to) {
  switch (from) {
    case RecordStatus::kDraft:
      return to == RecordStatus::kPending;
    case RecordStatus::kPending:
      return to == RecordStatus::kApproved || to == RecordStatus::kDraft;
    case RecordStatus::kApproved:
      return to == RecordStatus::kVoided;
    case RecordStatus::kVoided:
      return false;
  }
  return false;
}

std::string RecordService::AllowedActions(RecordStatus status) {
  switch (status) {
    case RecordStatus::kDraft:
      return "可编辑、可撤回、可提交审核";
    case RecordStatus::kPending:
      return "等待管理员审核（通过或驳回）";
    case RecordStatus::kApproved:
      return "可作废";
    case RecordStatus::kVoided:
      return "终态，无可用操作";
  }
  return "";
}

const Record* RecordService::FindRecord(int64_t record_id) const {
  for (const Record& record : repository_->records()) {
    if (record.id == record_id) {
      return &record;
    }
  }
  return nullptr;
}

Record* RecordService::FindMutableRecord(int64_t record_id) {
  for (Record& record : repository_->records()) {
    if (record.id == record_id) {
      return &record;
    }
  }
  return nullptr;
}

std::vector<Record> RecordService::ListByLedger(int64_t ledger_id) const {
  std::vector<Record> result;
  for (const Record& record : repository_->records()) {
    if (record.ledger_id == ledger_id) {
      result.push_back(record);
    }
  }
  std::sort(result.begin(), result.end(),
            [](const Record& left, const Record& right) {
              if (left.record_time != right.record_time) {
                return left.record_time > right.record_time;
              }
              return left.id > right.id;
            });
  return result;
}

Status RecordService::CheckLedgerOpen(int64_t ledger_id) const {
  const Ledger* ledger = ledgers_->FindLedger(ledger_id);
  if (ledger == nullptr) {
    return Status::Error("账本不存在");
  }
  if (ledger->status == LedgerStatus::kDissolved) {
    return Status::Error("账本已解散，禁止写入");
  }
  return Status::Ok();
}

bool RecordService::IsOwnerOrCreator(int64_t user_id,
                                     const Record& record) const {
  if (record.creator_id == user_id) {
    return true;
  }
  const LedgerMember* member =
      ledgers_->FindActiveMember(record.ledger_id, user_id);
  return member != nullptr && member->role == Role::kCreator;
}

Status RecordService::Create(int64_t user_id, int64_t ledger_id,
                             RecordType type, int64_t amount_cents,
                             int64_t category_id, std::time_t record_time,
                             const std::string& note,
                             const std::string& idempotency_key,
                             Record* out_record) {
  // 1. 账本与权限校验。
  Status open_status = CheckLedgerOpen(ledger_id);
  if (!open_status.ok) {
    return open_status;
  }
  if (!ledgers_->CheckPermission(ledger_id, user_id, Action::kAddRecord)) {
    return Status::Error("无权限或资源不存在");
  }
  // 2. 金额校验：正数且最多两位小数。
  if (amount_cents <= 0) {
    return Status::Error("金额必须为正数");
  }
  // 3. 类别校验。
  bool category_found = false;
  for (const Category& category : repository_->categories()) {
    if (category.id == category_id && category.ledger_id == ledger_id &&
        category.type == type) {
      category_found = true;
      break;
    }
  }
  if (!category_found) {
    return Status::Error("类别不存在或与收支类型不匹配");
  }
  if (record_time <= 0) {
    return Status::Error("记录时间非法");
  }

  const std::string fingerprint =
      ComputeFingerprint(user_id, amount_cents, category_id, record_time);

  // 4. 事务化：查重与入库串行，保证并发唯一。
  std::lock_guard<std::mutex> lock(repository_->mutex());

  // 4.1 幂等键优先：同一请求重发返回首次结果。
  if (!idempotency_key.empty()) {
    for (const Record& record : repository_->records()) {
      if (record.ledger_id == ledger_id &&
          record.idempotency_key == idempotency_key) {
        if (out_record != nullptr) {
          *out_record = record;
        }
        return Status::Ok("重复请求，已返回首次结果");
      }
    }
  }
  // 4.2 重复指纹：同一成员、金额、类别、时间视为重复。
  for (const Record& record : repository_->records()) {
    if (record.ledger_id == ledger_id && record.fingerprint == fingerprint &&
        record.status != RecordStatus::kVoided) {
      if (out_record != nullptr) {
        *out_record = record;
      }
      return Status::Ok("记录已存在，已返回原记录");
    }
  }

  Record record;
  record.id = repository_->NewRecordId();
  record.ledger_id = ledger_id;
  record.creator_id = user_id;
  record.type = type;
  record.amount_cents = amount_cents;
  record.category_id = category_id;
  record.record_time = record_time;
  record.status = RecordStatus::kDraft;
  record.fingerprint = fingerprint;
  record.idempotency_key = idempotency_key;
  record.note = util::Trim(note);
  record.version = 1;
  record.created_at = util::Now();
  record.updated_at = record.created_at;
  repository_->records().push_back(record);

  logs_->Write(ledger_id, user_id, "新增记录", "收支记录", record.id, "-",
               std::string(RecordTypeName(type)) + " " +
                   util::FormatMoney(amount_cents));
  repository_->Save();
  if (out_record != nullptr) {
    *out_record = record;
  }
  return Status::Ok("记录已保存为草稿");
}

Status RecordService::Edit(int64_t user_id, int64_t record_id,
                           int64_t amount_cents, int64_t category_id,
                           std::time_t record_time, const std::string& note) {
  Record* record = FindMutableRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  if (record->status != RecordStatus::kDraft) {
    return Status::Error(
        std::string("仅草稿可编辑，当前状态为") +
        RecordStatusName(record->status));
  }
  if (!IsOwnerOrCreator(user_id, *record)) {
    return Status::Error("只能修改本人草稿");
  }
  if (amount_cents <= 0) {
    return Status::Error("金额必须为正数");
  }
  bool category_found = false;
  for (const Category& category : repository_->categories()) {
    if (category.id == category_id && category.ledger_id == record->ledger_id &&
        category.type == record->type) {
      category_found = true;
      break;
    }
  }
  if (!category_found) {
    return Status::Error("类别不存在或与收支类型不匹配");
  }
  const std::string before = util::FormatMoney(record->amount_cents) + " " +
                             ledgers_->CategoryName(record->category_id);
  record->amount_cents = amount_cents;
  record->category_id = category_id;
  record->record_time = record_time;
  record->note = util::Trim(note);
  record->fingerprint =
      ComputeFingerprint(record->creator_id, amount_cents, category_id,
                         record_time);
  record->version += 1;
  record->updated_at = util::Now();
  const std::string after = util::FormatMoney(amount_cents) + " " +
                            ledgers_->CategoryName(category_id);
  logs_->Write(record->ledger_id, user_id, "修改记录", "收支记录", record_id,
               before, after);
  repository_->Save();
  return Status::Ok("记录已修改");
}

Status RecordService::Withdraw(int64_t user_id, int64_t record_id) {
  Record* record = FindMutableRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  if (record->status != RecordStatus::kDraft) {
    return Status::Error(
        std::string("仅草稿可撤回，当前状态为") +
        RecordStatusName(record->status));
  }
  if (!IsOwnerOrCreator(user_id, *record)) {
    return Status::Error("只能撤回本人草稿");
  }
  const int64_t ledger_id = record->ledger_id;
  const std::string summary = util::FormatMoney(record->amount_cents);
  auto& items = repository_->records();
  items.erase(std::remove_if(items.begin(), items.end(),
                             [record_id](const Record& item) {
                               return item.id == record_id;
                             }),
              items.end());
  logs_->Write(ledger_id, user_id, "撤回记录", "收支记录", record_id, summary,
               "已撤回");
  repository_->Save();
  return Status::Ok("记录已撤回");
}

Status RecordService::Transition(int64_t user_id, int64_t record_id,
                                 RecordStatus to, const std::string& reason,
                                 const std::string& op_type) {
  Record* record = FindMutableRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  const RecordStatus from = record->status;
  if (from == to) {
    return Status::Error(std::string("记录已处于") +
                         RecordStatusName(from) + "状态");
  }
  if (!CanTransit(from, to)) {
    return Status::Error(std::string("非法状态转换：") +
                         RecordStatusName(from) + " -> " +
                         RecordStatusName(to) + "，" + "当前" +
                         AllowedActions(from));
  }
  const std::string before = RecordStatusName(from);
  record->status = to;
  record->version += 1;
  record->updated_at = util::Now();
  if (to == RecordStatus::kDraft) {
    record->reject_reason = reason;
  } else if (to == RecordStatus::kVoided) {
    record->void_reason = reason;
  }
  logs_->Write(record->ledger_id, user_id, op_type, "收支记录", record_id,
               before, RecordStatusName(to));
  repository_->Save();
  return Status::Ok(std::string("状态已变更为") + RecordStatusName(to));
}

Status RecordService::Submit(int64_t user_id, int64_t record_id) {
  const Record* record = FindRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  if (!IsOwnerOrCreator(user_id, *record)) {
    return Status::Error("只能提交本人记录");
  }
  if (record->status != RecordStatus::kDraft) {
    return Status::Error(
        std::string("仅草稿可提交审核，当前状态为") +
        RecordStatusName(record->status));
  }
  if (!ledgers_->CheckPermission(record->ledger_id, user_id,
                                 Action::kAddRecord)) {
    return Status::Error("无权限或资源不存在");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());
  return Transition(user_id, record_id, RecordStatus::kPending, "", "提交审核");
}

Status RecordService::Approve(int64_t user_id, int64_t record_id) {
  const Record* record = FindRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  if (!ledgers_->CheckPermission(record->ledger_id, user_id,
                                 Action::kReviewRecord)) {
    return Status::Error("无权限审核记录");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());
  return Transition(user_id, record_id, RecordStatus::kApproved, "", "审核通过");
}

Status RecordService::Reject(int64_t user_id, int64_t record_id,
                             const std::string& reason) {
  const Record* record = FindRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  if (!ledgers_->CheckPermission(record->ledger_id, user_id,
                                 Action::kReviewRecord)) {
    return Status::Error("无权限审核记录");
  }
  const std::string clean_reason = util::Trim(reason);
  if (clean_reason.empty()) {
    return Status::Error("驳回必须填写原因");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());
  return Transition(user_id, record_id, RecordStatus::kDraft, clean_reason,
                    "审核驳回");
}

Status RecordService::Void(int64_t user_id, int64_t record_id,
                           const std::string& reason) {
  const Record* record = FindRecord(record_id);
  if (record == nullptr) {
    return Status::Error("记录不存在");
  }
  if (!ledgers_->CheckPermission(record->ledger_id, user_id,
                                 Action::kVoidRecord)) {
    return Status::Error("无权限作废记录");
  }
  const std::string clean_reason = util::Trim(reason);
  if (clean_reason.empty()) {
    return Status::Error("作废必须填写原因");
  }
  std::lock_guard<std::mutex> lock(repository_->mutex());
  return Transition(user_id, record_id, RecordStatus::kVoided, clean_reason,
                    "作废记录");
}

}  // namespace accounting
