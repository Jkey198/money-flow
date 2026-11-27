#pragma once

#include <cstdint>

// Monthly spending limit for one expense category.
// Spent amount is never stored: it is always derived from transactions.
struct Budget {
  std::uint64_t id = 0;
  std::uint64_t category_id = 0;
  int year = 0;
  int month = 0;
  std::int64_t limit_money = 0;
};
