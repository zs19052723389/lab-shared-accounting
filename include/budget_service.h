// Copyright 2026 Zhou Shuai. All rights reserved.
// 预算模块：按类别、年月设置支出上限，超预算仅提示不拦截。

#ifndef CODE_INCLUDE_BUDGET_SERVICE_H_
#define CODE_INCLUDE_BUDGET_SERVICE_H_

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "ledger_service.h"
#include "log_service.h"
#include "model.h"
#include "query_service.h"
#include "repository.h"
#include "status.h"

namespace accounting {

// 预算视图：含已用金额与是否超预算。
struct BudgetView {
  int64_t budget_id = kInvalidId;
  int64_t category_id = kInvalidId;
  std::string category_name;
  int year = 0;
  int month = 0;
  int64_t limit_cents = 0;
  int64_t used_cents = 0;
  bool over_budget = false;
};

class BudgetService {
 public:
  BudgetService(Repository* repository, LedgerService* ledgers,
                QueryService* query, LogService* logs)
      : repository_(repository),
        ledgers_(ledgers),
        query_(query),
        logs_(logs) {}

  // 设置或更新预算。金额必须为正，年月合法。
  Status SetBudget(int64_t user_id, int64_t ledger_id, int64_t category_id,
                   int year, int month, int64_t limit_cents,
                   int64_t* budget_id);

  // 删除预算。
  Status RemoveBudget(int64_t user_id, int64_t budget_id);

  // 列出指定年月的预算视图。
  std::vector<BudgetView> ListBudgets(int64_t ledger_id, int year,
                                      int month) const;

  // 查询某类别是否超预算，返回 true 表示已超出。
  bool IsOverBudget(int64_t ledger_id, int64_t category_id, int year,
                    int month, int64_t limit_cents) const;

 private:
  Repository* repository_;
  LedgerService* ledgers_;
  QueryService* query_;
  LogService* logs_;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_BUDGET_SERVICE_H_
