// Copyright 2026 Zhou Shuai. All rights reserved.
// 结算模块：基于已审核且未作废记录生成结算单，加锁并支持整单回滚。

#ifndef CODE_INCLUDE_SETTLEMENT_SERVICE_H_
#define CODE_INCLUDE_SETTLEMENT_SERVICE_H_

#include <cstdint>
#include <ctime>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "ledger_service.h"
#include "log_service.h"
#include "model.h"
#include "query_service.h"
#include "repository.h"
#include "status.h"

namespace accounting {

// 成员净额：正为应收，负为应付。
struct MemberNet {
  int64_t user_id = kInvalidId;
  std::string member_name;
  int64_t net_cents = 0;
};

class SettlementService {
 public:
  SettlementService(Repository* repository, LedgerService* ledgers,
                    QueryService* query, LogService* logs)
      : repository_(repository),
        ledgers_(ledgers),
        query_(query),
        logs_(logs) {}

  // 生成结算单。结算期间同一账本禁止并发结算。
  Status Settle(int64_t user_id, int64_t ledger_id, int64_t* settlement_id);

  // 计算某结算单各成员净额。
  std::vector<MemberNet> ComputeNet(int64_t settlement_id) const;

  // 列出结算单明细（可反查源记录）。
  std::vector<SettlementItem> ListItems(int64_t settlement_id) const;

  // 列出账本的历史结算单。
  std::vector<Settlement> ListSettlements(int64_t ledger_id) const;

  const Settlement* FindSettlement(int64_t settlement_id) const;

  // 测试用：注入一次落库失败，验证整单回滚。
  void SetFailureInjection(bool enabled) { fail_injection_ = enabled; }

 private:
  Repository* repository_;
  LedgerService* ledgers_;
  QueryService* query_;
  LogService* logs_;

  std::mutex gate_mutex_;
  std::set<int64_t> settling_ledgers_;
  bool fail_injection_ = false;
};

}  // namespace accounting

#endif  // CODE_INCLUDE_SETTLEMENT_SERVICE_H_
