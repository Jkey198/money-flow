#include "services/analytics-service.h"

#include <algorithm>
#include <map>
#include <numeric>

#include "domain/default-categories.h"
#include "domain/money.h"
#include "domain/period.h"

AnalyticsService::AnalyticsService(const FinanceService& finance) : finance_(finance) {}

std::vector<CategoryTotal> AnalyticsService::totalsByCategory(TransactionType type,
                                                              const QDate& from, const QDate& to,
                                                              int max_slices) const {
  std::map<std::uint64_t, std::int64_t> sums;
  for (const Transaction& t : finance_.transactions()) {
    if (t.type != type || t.date < from || t.date > to) continue;
    sums[t.category_id] = money::saturatingAdd(sums[t.category_id], t.amount_money);
  }

  std::vector<CategoryTotal> totals;
  totals.reserve(sums.size());
  for (const auto& [category_id, amount] : sums) {
    const Category* category = finance_.findCategory(category_id);
    totals.push_back({category_id, category ? category->name : QStringLiteral("Без категории"),
                      category ? category->color : QString::fromLatin1(kNeutralCategoryColor),
                      amount});
  }
  std::sort(totals.begin(), totals.end(), [](const CategoryTotal& a, const CategoryTotal& b) {
    if (a.amount_money != b.amount_money) return a.amount_money > b.amount_money;
    return a.name < b.name;
  });

  if (max_slices < 2 || totals.size() <= std::size_t(max_slices)) return totals;

  // Keep the largest slices and sum the tail; survivors keep their own colors
  const auto tail = totals.begin() + (max_slices - 1);
  CategoryTotal other{0, QStringLiteral("Другое"), QString::fromLatin1(kOtherSliceColor), 0};
  other.amount_money = std::accumulate(tail, totals.end(), std::int64_t{0},
                                       [](std::int64_t sum, const CategoryTotal& total) {
                                         return money::saturatingAdd(sum, total.amount_money);
                                       });
  totals.erase(tail, totals.end());
  totals.push_back(other);
  return totals;
}

std::vector<MonthTotal> AnalyticsService::monthlyTotals(const QDate& last_month, int months) const {
  std::vector<MonthTotal> result;
  if (months < 1 || !last_month.isValid()) return result;

  // addMonths() on the 1st never clamps the day, so the year rolls over correctly
  const QDate last_first(last_month.year(), last_month.month(), 1);
  for (int i = months - 1; i >= 0; --i) {
    const QDate first = last_first.addMonths(-i);
    result.push_back({first.year(), first.month(), 0, 0});
  }

  const QDate from = QDate(result.front().year, result.front().month, 1);
  const QDate to = last_first.addMonths(1).addDays(-1);
  for (const Transaction& t : finance_.transactions()) {
    if (t.date < from || t.date > to) continue;
    const auto it = std::find_if(result.begin(), result.end(), [&t](const MonthTotal& m) {
      return m.year == t.date.year() && m.month == t.date.month();
    });
    if (it == result.end()) continue;
    std::int64_t& sum = t.type == TransactionType::Income ? it->income_money : it->expenses_money;
    sum = money::saturatingAdd(sum, t.amount_money);
  }
  return result;
}

std::vector<BudgetProgress> AnalyticsService::budgetProgress(int year, int month) const {
  const Period period = Period::month(year, month);
  std::vector<BudgetProgress> progress;
  for (const Budget& budget : finance_.budgetsForMonth(year, month)) {
    const Category* category = finance_.findCategory(budget.category_id);
    BudgetProgress item;
    item.budget = budget;
    item.category_name = category ? category->name : QString();
    item.category_color = category ? category->color : QString::fromLatin1(kNeutralCategoryColor);
    item.spent_money = finance_.expensesForCategory(budget.category_id, period.from, period.to);
    progress.push_back(item);
  }
  std::sort(progress.begin(), progress.end(), [](const BudgetProgress& a, const BudgetProgress& b) {
    if (a.ratio() != b.ratio()) return a.ratio() > b.ratio();
    return a.category_name < b.category_name;
  });
  return progress;
}

std::vector<Transaction> AnalyticsService::recentTransactions(std::size_t count) const {
  std::vector<Transaction> recent = finance_.transactions();
  const auto newer = [](const Transaction& a, const Transaction& b) {
    if (a.date != b.date) return a.date > b.date;
    return a.id > b.id;
  };
  const std::size_t keep = std::min(count, recent.size());
  std::partial_sort(recent.begin(), recent.begin() + keep, recent.end(), newer);
  recent.resize(keep);
  return recent;
}
