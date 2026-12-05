// Copyright 2026 Zhou Shuai. All rights reserved.
// 预算模块实现。

#include "budget_service.h"

#include <algorithm>

#include "util.h"

namespace accounting {

Status BudgetService::SetBudget(int64_t user_id, int64_t ledger_id,
                                int64_t category_id, int year, int month,
                                int64_t limit_cents, int64_t* budget_id) {
  if (!ledgers_->CheckPermission(ledger_id, user_id, Action::kSetBudget)) {
    return Status::Error("无权限设置预算");
  }
  const Ledger* ledger = ledgers_->FindLedger(ledger_id);
  if (ledger == nullptr) {
    return Status::Error("账本不存在");
  }
  if (ledger->status == LedgerStatus::kDissolved) {
    return Status::Error("账本已解散");
  }
  if (limit_cents <= 0) {
    return Status::Error("预算金额必须为正数");
  }
  if (year < 2000 || year > 2100 || month < 1 || month > 12) {
    return Status::Error("预算周期非法");
  }
  bool category_found = false;
  for (const Category& category : repository_->categories()) {
    if (category.id == category_id && category.ledger_id == ledger_id &&
        category.type == RecordType::kExpense) {
      category_found = true;
      break;
    }
  }
  if (!category_found) {
    return Status::Error("预算类别必须为本账本的支出类别");
  }

  std::lock_guard<std::mutex> lock(repository_->mutex());
  // 同一账本、类别、年月只保留一条预算，重复设置视为更新。
  for (Budget& budget : repository_->budgets()) {
    if (budget.ledger_id == ledger_id && budget.category_id == category_id &&
        budget.year == year && budget.month == month) {
      const std::string before = util::FormatMoney(budget.limit_cents);
      budget.limit_cents = limit_cents;
      logs_->Write(ledger_id, user_id, "更新预算", "预算", budget.id, before,
                   util::FormatMoney(limit_cents));
      repository_->Save();
      if (budget_id != nullptr) {
        *budget_id = budget.id;
      }
      return Status::Ok("预算已更新");
    }
  }

  Budget budget;
  budget.id = repository_->NewBudgetId();
  budget.ledger_id = ledger_id;
  budget.category_id = category_id;
  budget.year = year;
  budget.month = month;
  budget.limit_cents = limit_cents;
  budget.created_at = util::Now();
  repository_->budgets().push_back(budget);
  logs_->Write(ledger_id, user_id, "设置预算", "预算", budget.id, "-",
               util::FormatMoney(limit_cents));
  repository_->Save();
  if (budget_id != nullptr) {
    *budget_id = budget.id;
  }
  return Status::Ok("预算设置成功");
}

Status BudgetService::RemoveBudget(int64_t user_id, int64_t budget_id) {
  Budget* target = nullptr;
  for (Budget& budget : repository_->budgets()) {
    if (budget.id == budget_id) {
      target = &budget;
      break;
    }
  }
  if (target == nullptr) {
    return Status::Error("预算不存在");
  }
  if (!ledgers_->CheckPermission(target->ledger_id, user_id,
                                 Action::kSetBudget)) {
    return Status::Error("无权限删除预算");
  }
  const int64_t ledger_id = target->ledger_id;
  const std::string summary = util::FormatMoney(target->limit_cents);
  repository_->budgets().erase(
      std::remove_if(repository_->budgets().begin(),
                     repository_->budgets().end(),
                     [budget_id](const Budget& item) {
                       return item.id == budget_id;
                     }),
      repository_->budgets().end());
  logs_->Write(ledger_id, user_id, "删除预算", "预算", budget_id, summary, "-");
  repository_->Save();
  return Status::Ok("预算已删除");
}

bool BudgetService::IsOverBudget(int64_t ledger_id, int64_t category_id,
                                 int year, int month,
                                 int64_t limit_cents) const {
  const int64_t used =
      query_->SumApprovedExpense(ledger_id, category_id, year, month);
  return used > limit_cents;
}

std::vector<BudgetView> BudgetService::ListBudgets(int64_t ledger_id, int year,
                                                   int month) const {
  std::vector<BudgetView> views;
  for (const Budget& budget : repository_->budgets()) {
    if (budget.ledger_id != ledger_id) {
      continue;
    }
    if (year > 0 && (budget.year != year || budget.month != month)) {
      continue;
    }
    BudgetView* view = new BudgetView();
    view->budget_id = budget.id;
    view->category_id = budget.category_id;
    view->category_name = ledgers_->CategoryName(budget.category_id);
    view->year = budget.year;
    view->month = budget.month;
    view->limit_cents = budget.limit_cents;
    view->used_cents = query_->SumApprovedExpense(
        ledger_id, budget.category_id, budget.year, budget.month);
    view->over_budget = view->used_cents > view->limit_cents;
    views.push_back(*view);
  }
  return views;
}

}  // namespace accounting
