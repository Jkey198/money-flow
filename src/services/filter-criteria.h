#pragma once

#include <cstdint>
#include <optional>

#include <QDate>
#include <QString>

#include "domain/finance-types.h"

enum class SortField { Date, Amount };
enum class SortOrder { Ascending, Descending };

// What the operations table shows; set by the filter controls
struct FilterCriteria {
  QString search;
  std::optional<TransactionType> type;
  std::optional<std::uint64_t> category_id;
  // Invalid date means "no bound"
  QDate from;
  QDate to;
  SortField sort_field = SortField::Date;
  SortOrder sort_order = SortOrder::Descending;

  bool isFiltering() const {
    return !search.trimmed().isEmpty() || type.has_value() || category_id.has_value() ||
           from.isValid() || to.isValid();
  }
};
