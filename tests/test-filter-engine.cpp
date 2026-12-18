#include <vector>

#include <QtTest>

#include "services/filter-engine.h"

namespace {

std::vector<Category> categories() {
  return {
      {1, QStringLiteral("Продукты"), TransactionType::Expense, QStringLiteral("#3987e5")},
      {2, QStringLiteral("Кафе"), TransactionType::Expense, QStringLiteral("#d95926")},
      {3, QStringLiteral("Зарплата"), TransactionType::Income, QStringLiteral("#199e70")},
  };
}

std::vector<Transaction> transactions() {
  return {
      {1, TransactionType::Expense, 50000, 1, QDate(2026, 11, 3), QStringLiteral("Супермаркет")},
      {2, TransactionType::Expense, 35000, 2, QDate(2026, 11, 10),
       QStringLiteral("Кофе с коллегами")},
      {3, TransactionType::Income, 5000000, 3, QDate(2026, 11, 5), QStringLiteral("Аванс")},
      {4, TransactionType::Expense, 35000, 1, QDate(2026, 10, 28), QStringLiteral("кофе в зёрнах")},
      {5, TransactionType::Expense, 120000, 2, QDate(2026, 11, 30), QString()},
  };
}

std::vector<std::uint64_t> idsAfter(const FilterCriteria& criteria) {
  std::vector<std::uint64_t> ids;
  for (const Transaction& t : FilterEngine::apply(transactions(), categories(), criteria)) {
    ids.push_back(t.id);
  }
  return ids;
}

using Ids = std::vector<std::uint64_t>;

}  // namespace

class TestFilterEngine : public QObject {
  Q_OBJECT

private slots:
  void defaultShowsEverythingNewestFirst() {
    QCOMPARE(idsAfter(FilterCriteria{}), (Ids{5, 2, 3, 1, 4}));
  }

  void searchIgnoresCaseInDescriptions() {
    FilterCriteria criteria;
    criteria.search = QStringLiteral("КОФЕ");
    QCOMPARE(idsAfter(criteria), (Ids{2, 4}));
  }

  void searchMatchesCategoryName() {
    FilterCriteria criteria;
    criteria.search = QStringLiteral("кафе");
    QCOMPARE(idsAfter(criteria), (Ids{5, 2}));
  }

  void filtersByType() {
    FilterCriteria criteria;
    criteria.type = TransactionType::Income;
    QCOMPARE(idsAfter(criteria), (Ids{3}));
  }

  void filtersByCategory() {
    FilterCriteria criteria;
    criteria.category_id = 1;
    QCOMPARE(idsAfter(criteria), (Ids{1, 4}));
  }

  void dateRangeIsInclusive() {
    FilterCriteria criteria;
    criteria.from = QDate(2026, 11, 3);
    criteria.to = QDate(2026, 11, 10);
    QCOMPARE(idsAfter(criteria), (Ids{2, 3, 1}));
  }

  void openEndedDateRange() {
    FilterCriteria criteria;
    criteria.from = QDate(2026, 11, 10);
    QCOMPARE(idsAfter(criteria), (Ids{5, 2}));
  }

  void sortsByAmountWithStableTies() {
    FilterCriteria criteria;
    criteria.sort_field = SortField::Amount;
    criteria.sort_order = SortOrder::Ascending;
    QCOMPARE(idsAfter(criteria), (Ids{4, 2, 1, 5, 3}));

    criteria.sort_order = SortOrder::Descending;
    QCOMPARE(idsAfter(criteria), (Ids{3, 5, 1, 2, 4}));
  }

  void sortsByDateAscending() {
    FilterCriteria criteria;
    criteria.sort_order = SortOrder::Ascending;
    QCOMPARE(idsAfter(criteria), (Ids{4, 1, 3, 2, 5}));
  }

  void combinesFilters() {
    FilterCriteria criteria;
    criteria.type = TransactionType::Expense;
    criteria.category_id = 2;
    criteria.search = QStringLiteral("кофе");
    QCOMPARE(idsAfter(criteria), (Ids{2}));
  }

  void filterWithoutMatchesIsEmpty() {
    FilterCriteria criteria;
    criteria.search = QStringLiteral("такси");
    QVERIFY(idsAfter(criteria).empty());
    QVERIFY(criteria.isFiltering());
    QVERIFY(!FilterCriteria{}.isFiltering());
  }
};

QTEST_GUILESS_MAIN(TestFilterEngine)
#include "test-filter-engine.moc"
