// Copyright 2026 Zhou Shuai. All rights reserved.
// 日志服务：记录关键操作，业务接口不可修改或删除。

#ifndef CODE_INCLUDE_LOG_SERVICE_H_
#define CODE_INCLUDE_LOG_SERVICE_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "model.h"
#include "repository.h"

namespace accounting {

class LogService {
 public:
  explicit LogService(Repository* repository) : repository_(repository) {}

  // 业务操作成功后写入一条日志。
  void Write(int64_t ledger_id, int64_t operator_id,
             const std::string& op_type, const std::string& target_type,
             int64_t target_id, const std::string& before_summary,
             const std::string& after_summary);

  // 按操作类型、操作人、时间范围检索日志。空字符串表示不过滤。
  std::vector<OperationLog> Search(int64_t ledger_id,
                                   const std::string& op_type,
                                   int64_t operator_id, std::time_t begin,
                                   std::time_t end) const;

 private:
  Repository* repository_;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_LOG_SERVICE_H_
