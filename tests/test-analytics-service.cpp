#include <QtTest>

#include "domain/default-categories.h"
#include "domain/period.h"
#include "services/analytics-service.h"
#include "services/finance-service.h"

namespace {

FinanceData eightExpenseCategories() {
  FinanceData data;
  const char* const colors[] = {"#3987e5", "#d95926", "#199e70", "#c98500",
                                "#d55181", "#008300", "#9085e9", "#e66767"};
  for (int i = 0; i < 8; ++i) {
    data.categories.push_back({std::uint64_t(i + 1), QStringLiteral("Категория %1").arg(i + 1),
                               TransactionType::Expense, QString::fromLatin1(colors[i])});
  }
  data.categories.push_back(
      {100, QStringLiteral("Зарплата"), TransactionType::Income, QStringLiteral("#3987e5")});
  return data;
}

void addExpense(FinanceService& service, std::uint64_t category_id, std::int64_t kopecks,
                const QDate& date) {
  Transaction transaction;
  transaction.type = TransactionType::Expense;
  transaction.category_id = category_id;
  transaction.amount_money = kopecks;
  transaction.date = date;
  QVERIFY(service.addTransaction(transaction));
}

}  // namespace

class TestAnalyticsService : public QObject {
  Q_OBJECT

private slots:
  void emptyPeriodHasNoTotals() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    const AnalyticsService analytics(finance);

    const Period november = Period::month(2026, 11);
    QVERIFY(
        analytics.totalsByCategory(TransactionType::Expense, november.from, november.to).empty());
  }

  void singleCategoryGivesOneSlice() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    addExpense(finance, 3, 1000, QDate(2026, 11, 1));
    addExpense(finance, 3, 2500, QDate(2026, 11, 2));
    const AnalyticsService analytics(finance);

    const Period november = Period::month(2026, 11);
    const auto totals =
        analytics.totalsByCategory(TransactionType::Expense, november.from, november.to);

    QCOMPARE(totals.size(), std::size_t(1));
    QCOMPARE(totals[0].category_id, std::uint64_t(3));
    QCOMPARE(qint64(totals[0].amount_money), qint64(3500));
    QCOMPARE(totals[0].color, QStringLiteral("#199e70"));
  }

  void totalsAreSortedAndLimitedToPeriodAndType() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    addExpense(finance, 1, 1000, QDate(2026, 11, 1));
    addExpense(finance, 2, 5000, QDate(2026, 11, 30));
    addExpense(finance, 2, 9000, QDate(2026, 12, 1));
    Transaction salary;
    salary.type = TransactionType::Income;
    salary.category_id = 100;
    salary.amount_money = 100000;
    salary.date = QDate(2026, 11, 5);
    QVERIFY(finance.addTransaction(salary));
    const AnalyticsService analytics(finance);

    const Period november = Period::month(2026, 11);
    const auto totals =
        analytics.totalsByCategory(TransactionType::Expense, november.from, november.to);

    QCOMPARE(totals.size(), std::size_t(2));
    QCOMPARE(totals[0].category_id, std::uint64_t(2));
    QCOMPARE(qint64(totals[0].amount_money), qint64(5000));
    QCOMPARE(totals[1].category_id, std::uint64_t(1));
  }

  void foldsSmallCategoriesIntoOther() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    for (int i = 1; i <= 8; ++i) {
      addExpense(finance, std::uint64_t(i), i * 1000, QDate(2026, 11, 3));
    }
    const AnalyticsService analytics(finance);

    const Period november = Period::month(2026, 11);
    const auto totals =
        analytics.totalsByCategory(TransactionType::Expense, november.from, november.to, 4);

    QCOMPARE(totals.size(), std::size_t(4));
    QCOMPARE(totals[0].category_id, std::uint64_t(8));
    QCOMPARE(totals[2].category_id, std::uint64_t(6));
    QCOMPARE(totals[3].category_id, std::uint64_t(0));
    QCOMPARE(totals[3].name, QStringLiteral("Другое"));
    QCOMPARE(totals[3].color, QString::fromLatin1(kOtherSliceColor));
    QVERIFY(QString::fromLatin1(kOtherSliceColor) != QString::fromLatin1(kNeutralCategoryColor));
    // Categories 1..5 are folded: 1000 + 2000 + ... + 5000
    QCOMPARE(qint64(totals[3].amount_money), qint64(15000));
  }

  void doesNotFoldWhenEverythingFits() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    for (int i = 1; i <= 4; ++i) {
      addExpense(finance, std::uint64_t(i), 1000, QDate(2026, 11, 3));
    }
    const AnalyticsService analytics(finance);

    const Period november = Period::month(2026, 11);
    const auto totals =
        analytics.totalsByCategory(TransactionType::Expense, november.from, november.to, 4);

    QCOMPARE(totals.size(), std::size_t(4));
    for (const CategoryTotal& total : totals) {
      QVERIFY(total.category_id != 0);
    }
  }

  void budgetProgressShowsOverspending() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    QVERIFY(finance.setBudget(1, 2026, 11, 1500000));
    QVERIFY(finance.setBudget(2, 2026, 11, 100000));
    QVERIFY(finance.setBudget(1, 2026, 12, 1000));
    addExpense(finance, 1, 1600000, QDate(2026, 11, 20));
    addExpense(finance, 1, 500, QDate(2026, 12, 1));
    const AnalyticsService analytics(finance);

    const std::vector<BudgetProgress> progress = analytics.budgetProgress(2026, 11);

    QCOMPARE(progress.size(), std::size_t(2));
    // Most critical first
    QCOMPARE(progress[0].budget.category_id, std::uint64_t(1));
    QVERIFY(progress[0].isExceeded());
    QCOMPARE(qint64(progress[0].spent_money), qint64(1600000));
    QCOMPARE(qint64(progress[0].remaining()), qint64(-100000));
    QVERIFY(progress[0].ratio() > 1.06 && progress[0].ratio() < 1.07);
    QCOMPARE(progress[0].category_name, QStringLiteral("Категория 1"));

    QVERIFY(!progress[1].isExceeded());
    QCOMPARE(qint64(progress[1].spent_money), qint64(0));
    QCOMPARE(progress[1].ratio(), 0.0);
  }

  void monthlyTotalsCoverEmptyMonthsAndYearRollover() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    addExpense(finance, 1, 1000, QDate(2026, 12, 5));
    addExpense(finance, 1, 500, QDate(2026, 12, 31));
    addExpense(finance, 1, 700, QDate(2027, 2, 1));
    // Outside the window: must not leak into any month
    addExpense(finance, 1, 9999, QDate(2026, 10, 31));
    addExpense(finance, 1, 9999, QDate(2027, 3, 1));
    Transaction salary;
    salary.type = TransactionType::Income;
    salary.category_id = 100;
    salary.amount_money = 50000;
    salary.date = QDate(2027, 1, 10);
    QVERIFY(finance.addTransaction(salary));
    const AnalyticsService analytics(finance);

    const auto totals = analytics.monthlyTotals(QDate(2027, 2, 15), 3);

    QCOMPARE(totals.size(), std::size_t(3));
    QCOMPARE(totals[0].year, 2026);
    QCOMPARE(totals[0].month, 12);
    QCOMPARE(qint64(totals[0].expenses_money), qint64(1500));
    QCOMPARE(totals[1].year, 2027);
    QCOMPARE(totals[1].month, 1);
    QCOMPARE(qint64(totals[1].income_money), qint64(50000));
    QCOMPARE(qint64(totals[1].expenses_money), qint64(0));
    QCOMPARE(totals[2].month, 2);
    QCOMPARE(qint64(totals[2].expenses_money), qint64(700));
  }

  void monthlyTotalsRejectsBadArguments() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    const AnalyticsService analytics(finance);

    QVERIFY(analytics.monthlyTotals(QDate(2026, 11, 1), 0).empty());
    QVERIFY(analytics.monthlyTotals(QDate(), 6).empty());
  }

  void recentTransactionsAreNewestFirst() {
    FinanceService finance;
    finance.reset(eightExpenseCategories());
    addExpense(finance, 1, 100, QDate(2026, 11, 1));
    addExpense(finance, 1, 200, QDate(2026, 11, 9));
    addExpense(finance, 1, 300, QDate(2026, 11, 9));
    addExpense(finance, 1, 400, QDate(2026, 10, 1));
    const AnalyticsService analytics(finance);

    const std::vector<Transaction> recent = analytics.recentTransactions(3);

    QCOMPARE(recent.size(), std::size_t(3));
    QCOMPARE(qint64(recent[0].amount_money), qint64(300));
    QCOMPARE(qint64(recent[1].amount_money), qint64(200));
    QCOMPARE(qint64(recent[2].amount_money), qint64(100));
    QCOMPARE(analytics.recentTransactions(10).size(), std::size_t(4));
  }
};

QTEST_GUILESS_MAIN(TestAnalyticsService)
#include "test-analytics-service.moc"
