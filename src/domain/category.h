#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include <QString>

#include "domain/finance-types.h"

constexpr int kMaxCategoryNameLength = 60;

struct Category {
  std::uint64_t id = 0;
  QString name;
  TransactionType type = TransactionType::Expense;
  // "#RRGGBB"; kept as text so the domain layer does not depend on QtGui
  QString color;
};

// Shared lookups so services, filters and storage resolve categories the same way
inline const Category* findCategoryById(const std::vector<Category>& categories, std::uint64_t id) {
  const auto it = std::find_if(categories.begin(), categories.end(),
                               [id](const Category& c) { return c.id == id; });
  return it == categories.end() ? nullptr : &*it;
}

// Case-insensitive, ignores surrounding spaces
inline const Category* findCategoryByName(const std::vector<Category>& categories,
                                          const QString& name) {
  const QString needle = name.trimmed();
  const auto it = std::find_if(categories.begin(), categories.end(), [&needle](const Category& c) {
    return c.name.compare(needle, Qt::CaseInsensitive) == 0;
  });
  return it == categories.end() ? nullptr : &*it;
}
