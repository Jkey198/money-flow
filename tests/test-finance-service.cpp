#include <set>

#include <QSignalSpy>
#include <QtTest>

#include "domain/default-categories.h"
#include "domain/money.h"
#include "domain/period.h"
#include "services/finance-service.h"

namespace {

constexpr std::uint64_t kGroceries = 1;
constexpr std::uint64_t kSalary = 2;

FinanceData sampleData() {
  FinanceData data;
  data.categories = {
      {kGroceries, QStringLiteral("Продукты"), TransactionType::Expense, QStringLiteral("#3987e5")},
      {kSalary, QStringLiteral("Зарплата"), TransactionType::Income, QStringLiteral("#199e70")},
  };
  return data;
}

Transaction expense(std::int64_t kopecks, const QDate& date) {
  Transaction transaction;
  transaction.type = TransactionType::Expense;
  transaction.amount_money = kopecks;
  transaction.category_id = kGroceries;
  transaction.date = date;
  return transaction;
}

Transaction income(std::int64_t kopecks, const QDate& date) {
  Transaction transaction;
  transaction.type = TransactionType::Income;
  transaction.amount_money = kopecks;
  transaction.category_id = kSalary;
  transaction.date = date;
  return transaction;
}

}  // namespace

class TestFinanceService : public QObject {
  Q_OBJECT

private slots:
  void addingExpenseDecreasesBalance() {
    FinanceService service;
    service.reset(sampleData());
    QSignalSpy changed(&service, &FinanceService::transactionsChanged);

    QVERIFY(service.addTransaction(expense(125000, QDate(2026, 11, 20))));

    QCOMPARE(service.transactions().size(), std::size_t(1));
    QCOMPARE(qint64(service.balanceAt(QDate(2026, 11, 30))), qint64(-125000));
    QCOMPARE(changed.count(), 1);
  }

  void addingIncomeIncreasesBalance() {
    FinanceService service;
    service.reset(sampleData());

    QVERIFY(service.addTransaction(income(5000000, QDate(2026, 11, 5))));

    QCOMPARE(qint64(service.balanceAt(QDate(2026, 11, 30))), qint64(5000000));
  }

  void assignsUniqueIdsContinuingAfterLoadedData() {
    FinanceData data = sampleData();
    Transaction loaded = expense(100, QDate(2026, 1, 1));
    loaded.id = 41;
    data.transactions.push_back(loaded);

    FinanceService service;
    service.reset(data);
    QVERIFY(service.addTransaction(expense(200, QDate(2026, 1, 2))));
    QVERIFY(service.addTransaction(expense(300, QDate(2026, 1, 3))));

    QCOMPARE(service.transactions().at(1).id, std::uint64_t(42));
    QCOMPARE(service.transactions().at(2).id, std::uint64_t(43));
  }

  void rejectsInvalidTransactions_data() {
    QTest::addColumn<qint64>("amount");
    QTest::addColumn<int>("type");
    QTest::addColumn<quint64>("category_id");
    QTest::addColumn<QDate>("date");
    QTest::addColumn<int>("description_length");

    const QDate day(2026, 11, 20);
    const int expense_type = int(TransactionType::Expense);
    QTest::newRow("zero amount") << qint64(0) << expense_type << quint64(kGroceries) << day << 0;
    QTest::newRow("negative amount")
        << qint64(-5) << expense_type << quint64(kGroceries) << day << 0;
    QTest::newRow("above maximum")
        << qint64(money::kMaxAmountKopecks + 1) << expense_type << quint64(kGroceries) << day << 0;
    QTest::newRow("unknown category") << qint64(100) << expense_type << quint64(99) << day << 0;
    QTest::newRow("income category on expense")
        << qint64(100) << expense_type << quint64(kSalary) << day << 0;
    QTest::newRow("invalid date") << qint64(100) << expense_type << quint64(kGroceries) << QDate()
                                  << 0;
    QTest::newRow("description too long")
        << qint64(100) << expense_type << quint64(kGroceries) << day << kMaxDescriptionLength + 1;
  }

  void rejectsInvalidTransactions() {
    QFETCH(qint64, amount);
    QFETCH(int, type);
    QFETCH(quint64, category_id);
    QFETCH(QDate, date);
    QFETCH(int, description_length);

    FinanceService service;
    service.reset(sampleData());
    QSignalSpy changed(&service, &FinanceService::transactionsChanged);
    QSignalSpy failed(&service, &FinanceService::operationFailed);

    Transaction transaction;
    transaction.amount_money = amount;
    transaction.type = static_cast<TransactionType>(type);
    transaction.category_id = category_id;
    transaction.date = date;
    transaction.description = QString(description_length, QLatin1Char('x'));

    QVERIFY(!service.addTransaction(transaction));
    QVERIFY(service.transactions().empty());
    QCOMPARE(changed.count(), 0);
    QCOMPARE(failed.count(), 1);
    QVERIFY(!failed.at(0).at(0).toString().isEmpty());
  }

  void updatingAmountRecalculatesTotals() {
    FinanceService service;
    service.reset(sampleData());
    QVERIFY(service.addTransaction(expense(100000, QDate(2026, 11, 10))));
    const std::uint64_t id = service.transactions().front().id;
    const Period november = Period::month(2026, 11);

    Transaction updated = service.transactions().front();
    updated.amount_money = 250000;
    QVERIFY(service.updateTransaction(id, updated));

    QCOMPARE(qint64(service.expensesForPeriod(november.from, november.to)), qint64(250000));
    QCOMPARE(service.transactions().front().id, id);
  }

  void updatingUnknownTransactionFails() {
    FinanceService service;
    service.reset(sampleData());
    QSignalSpy failed(&service, &FinanceService::operationFailed);

    QVERIFY(!service.updateTransaction(7, expense(100, QDate(2026, 11, 1))));
    QCOMPARE(failed.count(), 1);
  }

  void removingTransactionRecalculatesTotals() {
    FinanceService service;
    service.reset(sampleData());
    QVERIFY(service.addTransaction(expense(100000, QDate(2026, 11, 10))));
    QVERIFY(service.addTransaction(expense(50000, QDate(2026, 11, 11))));
    const std::uint64_t first_id = service.transactions().front().id;
    QSignalSpy changed(&service, &FinanceService::transactionsChanged);

    QVERIFY(service.removeTransaction(first_id));

    const Period november = Period::month(2026, 11);
    QCOMPARE(qint64(service.expensesForPeriod(november.from, november.to)), qint64(50000));
    QCOMPARE(changed.count(), 1);
    QVERIFY(!service.removeTransaction(first_id));
  }

  void periodBoundsAreInclusive() {
    FinanceService service;
    service.reset(sampleData());
    QVERIFY(service.addTransaction(expense(100, QDate(2026, 10, 31))));
    QVERIFY(service.addTransaction(expense(200, QDate(2026, 11, 1))));
    QVERIFY(service.addTransaction(expense(400, QDate(2026, 11, 30))));
    QVERIFY(service.addTransaction(expense(800, QDate(2026, 12, 1))));

    const Period november = Period::month(2026, 11);
    QCOMPARE(qint64(service.expensesForPeriod(november.from, november.to)), qint64(600));
  }

  void emptyPeriodGivesZeros() {
    FinanceService service;
    service.reset(sampleData());
    QVERIFY(service.addTransaction(expense(100, QDate(2026, 1, 15))));

    const Period march = Period::month(2026, 3);
    QCOMPARE(qint64(service.incomeForPeriod(march.from, march.to)), qint64(0));
    QCOMPARE(qint64(service.expensesForPeriod(march.from, march.to)), qint64(0));
  }

  // Example from the architecture document: net result is not the balance
  void balanceIncludesOpeningBalanceAndIgnoresFuture() {
    FinanceData data = sampleData();
    data.opening_balance_money = 4000000;
    FinanceService service;
    service.reset(data);
    QVERIFY(service.addTransaction(income(2000000, QDate(2026, 11, 5))));
    QVERIFY(service.addTransaction(expense(1200000, QDate(2026, 11, 15))));
    QVERIFY(service.addTransaction(expense(999900, QDate(2026, 12, 2))));

    const Period november = Period::month(2026, 11);
    QCOMPARE(qint64(service.netForPeriod(november.from, november.to)), qint64(800000));
    QCOMPARE(qint64(service.balanceAt(november.to)), qint64(4800000));

    const Period december = Period::month(2026, 12);
    QCOMPARE(qint64(service.netForPeriod(december.from, december.to)), qint64(-999900));
  }

  void expensesForCategoryCountOnlyThatCategory() {
    FinanceData data = sampleData();
    data.categories.push_back(
        {3, QStringLiteral("Транспорт"), TransactionType::Expense, QStringLiteral("#d95926")});
    FinanceService service;
    service.reset(data);
    QVERIFY(service.addTransaction(expense(700, QDate(2026, 11, 2))));
    Transaction taxi = expense(300, QDate(2026, 11, 3));
    taxi.category_id = 3;
    QVERIFY(service.addTransaction(taxi));

    const Period november = Period::month(2026, 11);
    QCOMPARE(qint64(service.expensesForCategory(kGroceries, november.from, november.to)),
             qint64(700));
  }

  void descriptionLimitAppliesAfterTrimming() {
    FinanceService service;
    service.reset(sampleData());
    Transaction transaction = expense(100, QDate(2026, 11, 1));
    transaction.description = QStringLiteral("  ") +
                              QString(kMaxDescriptionLength, QLatin1Char('x')) +
                              QStringLiteral(" ");

    QVERIFY(service.addTransaction(transaction));
    QCOMPARE(service.transactions().front().description.size(), kMaxDescriptionLength);
  }

  void findsCategoryByNameIgnoringCase() {
    FinanceService service;
    service.reset(sampleData());

    const Category* found = service.findCategoryByName(QStringLiteral("  продукты "));
    QVERIFY(found != nullptr);
    QCOMPARE(found->id, kGroceries);
    QVERIFY(service.findCategoryByName(QStringLiteral("Кофе")) == nullptr);
  }

  void setBudgetReplacesLimitForSameMonth() {
    FinanceService service;
    service.reset(sampleData());
    QSignalSpy changed(&service, &FinanceService::budgetsChanged);

    QVERIFY(service.setBudget(kGroceries, 2026, 11, 1500000));
    QVERIFY(service.setBudget(kGroceries, 2026, 11, 2000000));
    QVERIFY(service.setBudget(kGroceries, 2026, 12, 1000000));

    const std::vector<Budget> november = service.budgetsForMonth(2026, 11);
    QCOMPARE(november.size(), std::size_t(1));
    QCOMPARE(qint64(november.front().limit_money), qint64(2000000));
    QCOMPARE(service.budgets().size(), std::size_t(2));
    QCOMPARE(changed.count(), 3);
  }

  void rejectsInvalidBudgets() {
    FinanceService service;
    service.reset(sampleData());
    QSignalSpy failed(&service, &FinanceService::operationFailed);

    QVERIFY(!service.setBudget(kSalary, 2026, 11, 1000));
    QVERIFY(!service.setBudget(kGroceries, 2026, 13, 1000));
    QVERIFY(!service.setBudget(kGroceries, 2026, 11, 0));
    QVERIFY(!service.setBudget(99, 2026, 11, 1000));
    QVERIFY(service.budgets().empty());
    QCOMPARE(failed.count(), 4);
  }

  void removesBudget() {
    FinanceService service;
    service.reset(sampleData());
    QVERIFY(service.setBudget(kGroceries, 2026, 11, 1500000));
    const std::uint64_t id = service.budgets().front().id;

    QVERIFY(service.removeBudget(id));
    QVERIFY(service.budgets().empty());
    QVERIFY(!service.removeBudget(id));
  }

  void monthPeriodHandlesLeapYearAndDecember() {
    QCOMPARE(Period::month(2028, 2).to, QDate(2028, 2, 29));
    QCOMPARE(Period::month(2026, 2).to, QDate(2026, 2, 28));
    QCOMPARE(Period::month(2026, 12).to, QDate(2026, 12, 31));
    QVERIFY(Period::month(2026, 11).contains(QDate(2026, 11, 30)));
    QVERIFY(!Period::month(2026, 11).contains(QDate(2026, 12, 1)));
  }

  void openingBalanceShiftsBalanceAndSignals() {
    FinanceService service;
    service.reset(sampleData());
    QVERIFY(service.addTransaction(expense(125000, QDate(2026, 11, 10))));

    QSignalSpy changed(&service, &FinanceService::transactionsChanged);
    QVERIFY(service.setOpeningBalance(5000000));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(qint64(service.openingBalance()), qint64(5000000));
    QCOMPARE(qint64(service.balanceAt(QDate(2026, 11, 30))), qint64(4875000));
  }

  void openingBalanceMayBeNegativeAndSameValueIsQuiet() {
    FinanceService service;
    service.reset(sampleData());

    QVERIFY(service.setOpeningBalance(-30000));
    QCOMPARE(qint64(service.balanceAt(QDate(2026, 11, 30))), qint64(-30000));

    QSignalSpy changed(&service, &FinanceService::transactionsChanged);
    QVERIFY(service.setOpeningBalance(-30000));
    QCOMPARE(changed.count(), 0);
  }

  void openingBalanceRejectsHugeValues() {
    FinanceService service;
    service.reset(sampleData());
    QSignalSpy failed(&service, &FinanceService::operationFailed);

    QVERIFY(!service.setOpeningBalance(money::kMaxAmountKopecks + 1));
    QVERIFY(!service.setOpeningBalance(-money::kMaxAmountKopecks - 1));
    QCOMPARE(failed.count(), 2);
    QCOMPARE(qint64(service.openingBalance()), qint64(0));
  }

  void defaultDataHasBothCategoryTypesWithUniqueIds() {
    const FinanceData data = defaultFinanceData();
    QVERIFY(data.transactions.empty());

    std::set<std::uint64_t> ids;
    bool has_income = false;
    bool has_expense = false;
    for (const Category& category : data.categories) {
      QVERIFY(ids.insert(category.id).second);
      QVERIFY(!category.name.isEmpty());
      has_income = has_income || category.type == TransactionType::Income;
      has_expense = has_expense || category.type == TransactionType::Expense;
    }
    QVERIFY(has_income);
    QVERIFY(has_expense);
  }
};

QTEST_GUILESS_MAIN(TestFinanceService)
#include "test-finance-service.moc"
