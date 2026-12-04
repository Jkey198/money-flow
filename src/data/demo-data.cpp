#include "data/demo-data.h"

#include <algorithm>

namespace {

int monthIndex(int year, int month) {
  return year * 12 + month - 1;
}

}  // namespace

FinanceData alignDemoDataToToday(FinanceData data, const QDate& today) {
  if (data.transactions.empty() || !today.isValid()) return data;

  const auto latest =
      std::max_element(data.transactions.begin(), data.transactions.end(),
                       [](const Transaction& a, const Transaction& b) { return a.date < b.date; });
  const int offset = monthIndex(today.year(), today.month()) -
                     monthIndex(latest->date.year(), latest->date.month());

  // Spread over 1..today instead of clamping, so the original order and gaps survive
  const int last_day_gap = std::max(today.daysInMonth() - 1, 1);
  for (Transaction& transaction : data.transactions) {
    // addMonths() clamps the day to the target month length, e.g. Oct 31 -> Feb 28
    const QDate shifted = transaction.date.addMonths(offset);
    if (shifted.year() == today.year() && shifted.month() == today.month()) {
      const int day = 1 + (shifted.day() - 1) * (today.day() - 1) / last_day_gap;
      transaction.date = QDate(today.year(), today.month(), day);
    } else {
      transaction.date = shifted;
    }
  }

  for (Budget& budget : data.budgets) {
    const int index = monthIndex(budget.year, budget.month) + offset;
    budget.year = index / 12;
    budget.month = index % 12 + 1;
  }
  return data;
}
