#include <vector>

#include <QtTest>

#include "data/demo-data.h"
#include "data/finance-repository.h"

namespace {

Transaction expenseOn(std::uint64_t id, const QDate& date) {
  return {id, TransactionType::Expense, 100000, 1, date, QString()};
}

FinanceData twoMonths() {
  FinanceData data;
  data.categories = {
      {1, QStringLiteral("Продукты"), TransactionType::Expense, QStringLiteral("#3987e5")},
  };
  data.transactions = {
      expenseOn(1, QDate(2026, 10, 12)),
      expenseOn(2, QDate(2026, 11, 20)),
  };
  data.budgets = {{1, 1, 2026, 11, 500000}};
  return data;
}

FinanceData sampleFile() {
  const FinanceRepository repository(QStringLiteral(MONEYFLOW_SOURCE_DIR) +
                                     QStringLiteral("/examples/sample-data.json"));
  return repository.load().data;
}

bool isSameMonth(const QDate& a, const QDate& b) {
  return a.year() == b.year() && a.month() == b.month();
}

}  // namespace

class TestDemoData : public QObject {
  Q_OBJECT

private slots:
  void latestMonthBecomesCurrentMonth() {
    const FinanceData aligned = alignDemoDataToToday(twoMonths(), QDate(2027, 1, 31));

    QCOMPARE(aligned.transactions[0].date, QDate(2026, 12, 12));
    QCOMPARE(aligned.transactions[1].date, QDate(2027, 1, 20));
    QCOMPARE(aligned.budgets[0].year, 2027);
    QCOMPARE(aligned.budgets[0].month, 1);
  }

  void currentMonthOperationsNeverLandInTheFuture() {
    FinanceData data = twoMonths();
    data.transactions = {
        expenseOn(1, QDate(2026, 11, 1)),
        expenseOn(2, QDate(2026, 11, 15)),
        expenseOn(3, QDate(2026, 11, 30)),
    };
    const QDate today(2026, 12, 4);

    const FinanceData aligned = alignDemoDataToToday(data, today);

    QDate previous;
    for (const Transaction& transaction : aligned.transactions) {
      QVERIFY(isSameMonth(transaction.date, today));
      QVERIFY2(transaction.date <= today, qPrintable(transaction.date.toString(Qt::ISODate)));
      // Squeezing keeps the original order of the days
      QVERIFY(!previous.isValid() || previous <= transaction.date);
      previous = transaction.date;
    }
    QCOMPARE(aligned.transactions.front().date, QDate(2026, 12, 1));
  }

  void earlierMonthsKeepDaysClampedToMonthLength() {
    FinanceData data = twoMonths();
    data.transactions[0].date = QDate(2026, 10, 31);

    const FinanceData aligned = alignDemoDataToToday(data, QDate(2027, 3, 15));

    // October 31 moves four months ahead; February 2027 has 28 days
    QCOMPARE(aligned.transactions[0].date, QDate(2027, 2, 28));
  }

  void dataWithoutOperationsIsUnchanged() {
    FinanceData data = twoMonths();
    data.transactions.clear();

    const FinanceData aligned = alignDemoDataToToday(data, QDate(2027, 5, 10));

    QCOMPARE(aligned.budgets[0].month, 11);
    QCOMPARE(aligned.budgets[0].year, 2026);
  }

  void sampleFileIsVisibleOnAnyDay_data() {
    QTest::addColumn<QDate>("today");
    QTest::newRow("first day of month") << QDate(2026, 12, 1);
    QTest::newRow("early December") << QDate(2026, 12, 4);
    QTest::newRow("end of February") << QDate(2027, 2, 28);
    QTest::newRow("long month end") << QDate(2027, 3, 31);
  }

  void sampleFileIsVisibleOnAnyDay() {
    QFETCH(QDate, today);
    const FinanceData sample = sampleFile();
    QVERIFY(!sample.transactions.empty());

    const FinanceData aligned = alignDemoDataToToday(sample, today);

    QCOMPARE(aligned.transactions.size(), sample.transactions.size());
    bool expense_this_month = false;
    bool operation_last_month = false;
    for (const Transaction& transaction : aligned.transactions) {
      QVERIFY(transaction.date <= today);
      if (isSameMonth(transaction.date, today) && transaction.type == TransactionType::Expense) {
        expense_this_month = true;
      }
      if (isSameMonth(transaction.date, today.addMonths(-1))) operation_last_month = true;
    }
    QVERIFY(expense_this_month);
    QVERIFY(operation_last_month);
    for (const Budget& budget : aligned.budgets) {
      QCOMPARE(budget.year, today.year());
      QCOMPARE(budget.month, today.month());
    }
  }
};

QTEST_GUILESS_MAIN(TestDemoData)
#include "test-demo-data.moc"
