// Copyright 2026 Zhou Shuai. All rights reserved.
// 记录管理模块：四态状态机、幂等防重、金额与权限校验。
// 对应实验二 UML 状态图与 RecordService / RecordStateMachine。

#ifndef CODE_INCLUDE_RECORD_SERVICE_H_
#define CODE_INCLUDE_RECORD_SERVICE_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "ledger_service.h"
#include "log_service.h"
#include "model.h"
#include "repository.h"
#include "status.h"

namespace accounting {

class RecordService {
 public:
  RecordService(Repository* repository, LedgerService* ledgers,
                LogService* logs)
      : repository_(repository), ledgers_(ledgers), logs_(logs) {}

  // 新增记录为草稿。idempotency_key 用于重发幂等；重复指纹返回原记录。
  Status Create(int64_t user_id, int64_t ledger_id, RecordType type,
                int64_t amount_cents, int64_t category_id,
                std::time_t record_time, const std::string& note,
                const std::string& idempotency_key, Record* out_record);

  // 修改本人草稿。
  Status Edit(int64_t user_id, int64_t record_id, int64_t amount_cents,
              int64_t category_id, std::time_t record_time,
              const std::string& note);

  // 撤回本人草稿：记录从账本明细移除。
  Status Withdraw(int64_t user_id, int64_t record_id);

  // 提交审核：草稿 -> 待审核。
  Status Submit(int64_t user_id, int64_t record_id);

  // 审核通过：待审核 -> 已审核。
  Status Approve(int64_t user_id, int64_t record_id);

  // 驳回：待审核 -> 草稿，保留原因。
  Status Reject(int64_t user_id, int64_t record_id,
                const std::string& reason);

  // 作废：已审核 -> 已作废，原因必填。
  Status Void(int64_t user_id, int64_t record_id, const std::string& reason);

  const Record* FindRecord(int64_t record_id) const;

  std::vector<Record> ListByLedger(int64_t ledger_id) const;

  // 计算四字段重复指纹：创建人、金额、类别、分钟级时间。
  static std::string ComputeFingerprint(int64_t creator_id,
                                        int64_t amount_cents,
                                        int64_t category_id,
                                        std::time_t record_time);

  // 状态机：判断 from -> to 是否为允许转换。
  static bool CanTransit(RecordStatus from, RecordStatus to);

  // 状态对应的允许操作提示。
  static std::string AllowedActions(RecordStatus status);

 private:
  Record* FindMutableRecord(int64_t record_id);
  Status CheckLedgerOpen(int64_t ledger_id) const;
  bool IsOwnerOrCreator(int64_t user_id, const Record& record) const;
  Status Transition(int64_t user_id, int64_t record_id, RecordStatus to,
                    const std::string& reason, const std::string& op_type);

  Repository* repository_;
  LedgerService* ledgers_;
  LogService* logs_;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_RECORD_SERVICE_H_
