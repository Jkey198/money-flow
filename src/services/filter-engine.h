#pragma once

#include <vector>

#include "domain/category.h"
#include "domain/transaction.h"
#include "services/filter-criteria.h"

// Executes search, filters and sorting over transactions; stateless
class FilterEngine {
public:
  static std::vector<Transaction> apply(const std::vector<Transaction>& transactions,
                                        const std::vector<Category>& categories,
                                        const FilterCriteria& criteria);
};
