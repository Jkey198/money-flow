#include "services/filter-engine.h"

#include <algorithm>
#include <iterator>

std::vector<Transaction> FilterEngine::apply(const std::vector<Transaction>& transactions,
                                             const std::vector<Category>& categories,
                                             const FilterCriteria& criteria) {
  const QString needle = criteria.search.trimmed();
  std::vector<Transaction> result;
  std::copy_if(transactions.begin(), transactions.end(), std::back_inserter(result),
               [&](const Transaction& t) {
                 if (criteria.type && t.type != *criteria.type) return false;
                 if (criteria.category_id && t.category_id != *criteria.category_id) return false;
                 if (criteria.from.isValid() && t.date < criteria.from) return false;
                 if (criteria.to.isValid() && t.date > criteria.to) return false;
                 if (needle.isEmpty()) return true;
                 if (t.description.contains(needle, Qt::CaseInsensitive)) return true;
                 const Category* category = findCategoryById(categories, t.category_id);
                 return category != nullptr && category->name.contains(needle, Qt::CaseInsensitive);
               });

  // Ties fall back to date, then id, so equal amounts never jump around between refreshes
  const auto less = [&criteria](const Transaction& a, const Transaction& b) {
    if (criteria.sort_field == SortField::Amount && a.amount_money != b.amount_money) {
      return a.amount_money < b.amount_money;
    }
    if (a.date != b.date) return a.date < b.date;
    return a.id < b.id;
  };
  const bool ascending = criteria.sort_order == SortOrder::Ascending;
  std::sort(result.begin(), result.end(), [&](const Transaction& a, const Transaction& b) {
    return ascending ? less(a, b) : less(b, a);
  });
  return result;
}
