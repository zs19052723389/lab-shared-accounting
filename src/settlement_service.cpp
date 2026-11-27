// Copyright 2026 Zhou Shuai. All rights reserved.
// 结算模块实现。

#include "settlement_service.h"

#include <algorithm>
#include <map>

#include "util.h"

namespace accounting {

namespace {

// 结算闸门守卫：离开作用域时释放账本锁。
class SettleGuard {
 public:
  SettleGuard(std::set<int64_t>* ledgers, int64_t ledger_id)
      : ledgers_(ledgers), ledger_id_(ledger_id) {}
  ~SettleGuard() { ledgers_->erase(ledger_id_); }

 private:
  std::set<int64_t>* ledgers_;
  int64_t ledger_id_;
};

std::string MemberName(const Repository* repository, int64_t user_id) {
  for (const User& user : repository->users()) {
    if (user.id == user_id) {
      return user.nickname.empty() ? user.username : user.nickname;
    }
  }
  return "未知用户";
}

}  // namespace

const Settlement* SettlementService::FindSettlement(
    int64_t settlement_id) const {
  for (const Settlement& settlement : repository_->settlements()) {
    if (settlement.id == settlement_id) {
      return &settlement;
    }
  }
  return nullptr;
}

Status SettlementService::Settle(int64_t user_id, int64_t ledger_id,
                                 int64_t* settlement_id) {
  if (!ledgers_->CheckPermission(ledger_id, user_id, Action::kSettle)) {
    return Status::Error("无权限发起结算");
  }
  const Ledger* ledger = ledgers_->FindLedger(ledger_id);
  if (ledger == nullptr) {
    return Status::Error("账本不存在");
  }
  if (ledger->status == LedgerStatus::kDissolved) {
    return Status::Error("账本已解散");
  }

  // 获取账本结算锁，防止并发结算。
  {
    std::lock_guard<std::mutex> gate(gate_mutex_);
    if (settling_ledgers_.count(ledger_id) != 0) {
      return Status::Error("结算中，请稍后重试");
    }
    settling_ledgers_.insert(ledger_id);
  }
  SettleGuard guard(&settling_ledgers_, ledger_id);

  std::lock_guard<std::mutex> lock(repository_->mutex());

  // 收集待结算记录：已审核且未作废。
  std::vector<Record> targets;
  for (const Record& record : repository_->records()) {
    if (record.ledger_id != ledger_id) {
      continue;
    }
    if (!QueryService::IsCountable(record.status)) {
      continue;
    }
    targets.push_back(record);
  }
  if (targets.empty()) {
    return Status::Error("无可结算记录（仅已审核且未作废记录参与结算）");
  }

  // 先在内存中计算，全部成功后再落库；任一失败整单回滚。
  const int64_t new_settlement_id = repository_->NewSettlementId();
  Settlement settlement;
  settlement.id = new_settlement_id;
  settlement.ledger_id = ledger_id;
  settlement.settled_at = util::Now();
  settlement.operator_id = user_id;
  settlement.record_count = static_cast<int>(targets.size());

  std::vector<SettlementItem> new_items;
  new_items.reserve(targets.size());
  for (const Record& record : targets) {
    if (record.type == RecordType::kIncome) {
      settlement.total_income_cents += record.amount_cents;
    } else {
      settlement.total_expense_cents += record.amount_cents;
    }
    SettlementItem item;
    item.id = repository_->NewSettlementItemId();
    item.settlement_id = new_settlement_id;
    item.record_id = record.id;
    item.owner_id = record.creator_id;
    item.amount_cents = record.amount_cents;
    item.type = record.type;
    new_items.push_back(item);
  }

  if (fail_injection_) {
    fail_injection_ = false;
    return Status::Error("结算落库失败，已整单回滚");
  }

  repository_->settlements().push_back(settlement);
  for (const SettlementItem& item : new_items) {
    repository_->settlement_items().push_back(item);
  }
  logs_->Write(ledger_id, user_id, "结算", "结算单", settlement.id, "-",
               std::to_string(settlement.record_count) + " 笔记录");
  repository_->Save();
  if (settlement_id != nullptr) {
    *settlement_id = settlement.id;
  }
  return Status::Ok("结算完成");
}

std::vector<MemberNet> SettlementService::ComputeNet(
    int64_t settlement_id) const {
  std::vector<MemberNet> nets;
  std::map<int64_t, std::size_t> index;
  for (const SettlementItem& item : repository_->settlement_items()) {
    if (item.settlement_id != settlement_id) {
      continue;
    }
    auto it = index.find(item.owner_id);
    if (it == index.end()) {
      MemberNet net;
      net.user_id = item.owner_id;
      net.member_name = MemberName(repository_, item.owner_id);
      index[item.owner_id] = nets.size();
      nets.push_back(net);
      it = index.find(item.owner_id);
    }
    MemberNet& net = nets[it->second];
    if (item.type == RecordType::kIncome) {
      net.net_cents += item.amount_cents;
    } else {
      net.net_cents -= item.amount_cents;
    }
  }
  std::sort(nets.begin(), nets.end(),
            [](const MemberNet& left, const MemberNet& right) {
              return left.net_cents > right.net_cents;
            });
  return nets;
}

std::vector<SettlementItem> SettlementService::ListItems(
    int64_t settlement_id) const {
  std::vector<SettlementItem> result;
  for (const SettlementItem& item : repository_->settlement_items()) {
    if (item.settlement_id == settlement_id) {
      result.push_back(item);
    }
  }
  std::sort(result.begin(), result.end(),
            [](const SettlementItem& left, const SettlementItem& right) {
              return left.id < right.id;
            });
  return result;
}

std::vector<Settlement> SettlementService::ListSettlements(
    int64_t ledger_id) const {
  std::vector<Settlement> result;
  for (const Settlement& settlement : repository_->settlements()) {
    if (settlement.ledger_id == ledger_id) {
      result.push_back(settlement);
    }
  }
  return result;
}

}  // namespace accounting
