// Copyright 2026 Zhou Shuai. All rights reserved.
// 日志服务实现。

#include "log_service.h"

#include "util.h"

namespace accounting {

void LogService::Write(int64_t ledger_id, int64_t operator_id,
                       const std::string& op_type,
                       const std::string& target_type, int64_t target_id,
                       const std::string& before_summary,
                       const std::string& after_summary) {
  OperationLog log;
  log.id = repository_->NewLogId();
  log.ledger_id = ledger_id;
  log.operator_id = operator_id;
  log.op_type = op_type;
  log.target_type = target_type;
  log.target_id = target_id;
  log.before_summary = before_summary;
  log.after_summary = after_summary;
  log.created_at = util::Now();
  repository_->logs().push_back(log);
}

std::vector<OperationLog> LogService::Search(int64_t ledger_id,
                                             const std::string& op_type,
                                             int64_t operator_id,
                                             std::time_t begin,
                                             std::time_t end) const {
  std::vector<OperationLog> result;
  for (const OperationLog& log : repository_->logs()) {
    if (log.ledger_id != ledger_id) {
      continue;
    }
    if (!op_type.empty() && log.op_type != op_type) {
      continue;
    }
    if (operator_id != kInvalidId && log.operator_id != operator_id) {
      continue;
    }
    if (begin > 0 && log.created_at < begin) {
      continue;
    }
    if (end > 0 && log.created_at > end) {
      continue;
    }
    result.push_back(log);
  }
  return result;
}

}  // namespace accounting
