#pragma once

#include <cstdint>

#include <QDate>
#include <QString>

#include "domain/finance-types.h"

constexpr int kMaxDescriptionLength = 200;

struct Transaction {
  std::uint64_t id = 0;
  TransactionType type = TransactionType::Expense;
  // Money is stored as integer kopecks: binary floating point cannot represent 0.10 exactly
  std::int64_t amount_money = 0;
  std::uint64_t category_id = 0;
  QDate date;
  QString description;
};
