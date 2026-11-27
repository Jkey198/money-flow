#pragma once

#include <cstdint>
#include <vector>

#include <QString>

#include "domain/budget.h"
#include "domain/category.h"
#include "domain/transaction.h"

// Complete persisted state: what the repository loads and saves
struct FinanceData {
  QString currency = QStringLiteral("RUB");
  std::int64_t opening_balance_money = 0;
  std::vector<Transaction> transactions;
  std::vector<Category> categories;
  std::vector<Budget> budgets;
};
