// Copyright 2026 Zhou Shuai. All rights reserved.
// 查询统计模块实现。

#include "query_service.h"

#include <algorithm>
#include <map>

#include "util.h"

namespace accounting {

namespace {

std::string UserName(const Repository* repository, int64_t user_id) {
  for (const User& user : repository->users()) {
    if (user.id == user_id) {
      return user.nickname.empty() ? user.username : user.nickname;
    }
  }
  return "未知用户";
}

bool SameYearMonth(std::time_t value, int year, int month) {
  std::tm tm_value{};
  localtime_s(&tm_value, &value);
  return tm_value.tm_year + 1900 == year && tm_value.tm_mon + 1 == month;
}

}  // namespace

std::vector<Record> QueryService::Query(
    int64_t ledger_id, const QueryCondition& condition) const {
  std::vector<Record> result;
  for (const Record& record : repository_->records()) {
    if (record.ledger_id != ledger_id) {
      continue;  // 非本账本记录不可见。
    }
    if (condition.only_countable && !IsCountable(record.status)) {
      continue;
    }
    if (condition.has_category && record.category_id != condition.category_id) {
      continue;
    }
    if (condition.has_member && record.creator_id != condition.member_id) {
      continue;
    }
    if (condition.has_time) {
      if (record.record_time < condition.begin_time ||
          record.record_time > condition.end_time) {
        continue;
      }
    }
    if (condition.has_amount) {
      if (record.amount_cents < condition.min_cents ||
          record.amount_cents > condition.max_cents) {
        continue;
      }
    }
    result.push_back(record);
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

std::vector<CategoryStat> QueryService::CategoryStats(
    int64_t ledger_id, bool has_time, std::time_t begin,
    std::time_t end) const {
  std::vector<CategoryStat> stats;
  std::map<int64_t, std::size_t> index;
  for (const Category& category : repository_->categories()) {
    if (category.ledger_id != ledger_id) {
      continue;
    }
    CategoryStat stat;
    stat.category_id = category.id;
    stat.category_name = category.name;
    index[category.id] = stats.size();
    stats.push_back(stat);
  }
  for (const Record& record : repository_->records()) {
    if (record.ledger_id != ledger_id || !IsCountable(record.status)) {
      continue;
    }
    if (has_time) {
      if (record.record_time < begin || record.record_time > end) {
        continue;
      }
    }
    auto it = index.find(record.category_id);
    if (it == index.end()) {
      continue;
    }
    CategoryStat& stat = stats[it->second];
    if (record.type == RecordType::kIncome) {
      stat.income_cents += record.amount_cents;
    } else {
      stat.expense_cents += record.amount_cents;
    }
    stat.count += 1;
  }
  return stats;
}

std::vector<MemberStat> QueryService::MemberStats(
    int64_t ledger_id) const {
  std::vector<MemberStat> stats;
  std::map<int64_t, std::size_t> index;
  for (const LedgerMember& member : repository_->members()) {
    if (member.ledger_id != ledger_id) {
      continue;
    }
    if (index.find(member.user_id) != index.end()) {
      continue;  // 同一成员只统计一次。
    }
    MemberStat stat;
    stat.user_id = member.user_id;
    stat.member_name = UserName(repository_, member.user_id);
    if (!member.active) {
      stat.member_name += "(已退出)";
    }
    index[member.user_id] = stats.size();
    stats.push_back(stat);
  }
  for (const Record& record : repository_->records()) {
    if (record.ledger_id != ledger_id || !IsCountable(record.status)) {
      continue;
    }
    auto it = index.find(record.creator_id);
    if (it == index.end()) {
      continue;
    }
    MemberStat& stat = stats[it->second];
    if (record.type == RecordType::kIncome) {
      stat.income_cents += record.amount_cents;
    } else {
      stat.expense_cents += record.amount_cents;
    }
    stat.count += 1;
  }
  return stats;
}

int64_t QueryService::SumApprovedExpense(int64_t ledger_id,
                                         int64_t category_id, int year,
                                         int month) const {
  int64_t total = 0;
  for (const Record& record : repository_->records()) {
    if (record.ledger_id != ledger_id || record.category_id != category_id) {
      continue;
    }
    if (record.type != RecordType::kExpense) {
      continue;
    }
    if (!IsCountable(record.status)) {
      continue;
    }
    if (!SameYearMonth(record.record_time, year, month)) {
      continue;
    }
    total += record.amount_cents;
  }
  return total;
}

}  // namespace accounting
