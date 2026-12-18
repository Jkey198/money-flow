#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <QDate>
#include <QString>

#include "domain/budget.h"
#include "domain/transaction.h"
#include "services/finance-service.h"

struct CategoryTotal {
  // 0 marks the folded "Другое" bucket
  std::uint64_t category_id = 0;
  QString name;
  QString color;
  std::int64_t amount_money = 0;
};

// Distinct from kNeutralCategoryColor: the folded bucket must not look like a real category
// that is also grey, e.g. "Прочие расходы"
constexpr char kOtherSliceColor[] = "#C3C2B7";

struct MonthTotal {
  int year = 0;
  int month = 0;
  std::int64_t income_money = 0;
  std::int64_t expenses_money = 0;
};

struct BudgetProgress {
  Budget budget;
  QString category_name;
  QString category_color;
  std::int64_t spent_money = 0;

  std::int64_t remaining() const { return budget.limit_money - spent_money; }
  bool isExceeded() const { return spent_money > budget.limit_money; }
  // 1.0 means the limit is exactly reached; may exceed 1.0
  double ratio() const {
    return budget.limit_money > 0 ? double(spent_money) / double(budget.limit_money) : 0.0;
  }
};

// Read-only aggregates for charts and the budgets page, computed from FinanceService
class AnalyticsService {
public:
  // Beyond this many slices a donut stops being readable; the tail folds into "Другое"
  static constexpr int kDefaultMaxSlices = 6;

  explicit AnalyticsService(const FinanceService& finance);

  // Sorted by amount, largest first
  std::vector<CategoryTotal> totalsByCategory(TransactionType type, const QDate& from,
                                              const QDate& to,
                                              int max_slices = kDefaultMaxSlices) const;
  // `months` calendar months ending with the month of `last_month`, oldest first;
  // months without operations are present with zero totals
  std::vector<MonthTotal> monthlyTotals(const QDate& last_month, int months) const;
  // Most critical (highest spent/limit ratio) first
  std::vector<BudgetProgress> budgetProgress(int year, int month) const;
  std::vector<Transaction> recentTransactions(std::size_t count) const;

private:
  const FinanceService& finance_;
};
