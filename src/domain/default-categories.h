#pragma once

#include <vector>

#include "domain/category.h"
#include "domain/finance-data.h"

// Neutral color for "other" buckets; categorical slots are reserved for real categories
constexpr char kNeutralCategoryColor[] = "#898781";

std::vector<Category> defaultCategories();

// Initial state for the very first launch: categories only, no operations
FinanceData defaultFinanceData();
