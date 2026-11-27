// Copyright 2026 Zhou Shuai. All rights reserved.
// 查询统计模块：多条件查询、分类统计、成员统计。
// 统计口径统一为“已审核且未作废”。

#ifndef CODE_INCLUDE_QUERY_SERVICE_H_
#define CODE_INCLUDE_QUERY_SERVICE_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "model.h"
#include "repository.h"

namespace accounting {

// 查询条件。has_* 指示该条件是否生效。
struct QueryCondition {
  bool has_category = false;
  int64_t category_id = kInvalidId;
  bool has_member = false;
  int64_t member_id = kInvalidId;
  bool has_time = false;
  std::time_t begin_time = 0;
  std::time_t end_time = 0;
  bool has_amount = false;
  int64_t min_cents = 0;
  int64_t max_cents = 0;
  bool only_countable = false;  // 仅已审核且未作废
};

struct CategoryStat {
  int64_t category_id = kInvalidId;
  std::string category_name;
  int64_t income_cents = 0;
  int64_t expense_cents = 0;
  int count = 0;
};

struct MemberStat {
  int64_t user_id = kInvalidId;
  std::string member_name;
  int64_t income_cents = 0;
  int64_t expense_cents = 0;
  int count = 0;
};

class QueryService {
 public:
  explicit QueryService(Repository* repository) : repository_(repository) {}

  // 组合查询，默认按时间倒序。
  std::vector<Record> Query(int64_t ledger_id,
                            const QueryCondition& condition) const;

  // 分类统计：收入合计、支出合计、笔数。
  std::vector<CategoryStat> CategoryStats(int64_t ledger_id, bool has_time,
                                          std::time_t begin,
                                          std::time_t end) const;

  // 成员统计：按记录创建人汇总。
  std::vector<MemberStat> MemberStats(int64_t ledger_id) const;

  // 指定类别在指定年月的已审核支出合计，用于预算比对。
  int64_t SumApprovedExpense(int64_t ledger_id, int64_t category_id, int year,
                             int month) const;

  // 是否计入统计：仅已审核且未作废。
  static bool IsCountable(RecordStatus status) {
    return status == RecordStatus::kApproved;
  }

 private:
  Repository* repository_;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_QUERY_SERVICE_H_
