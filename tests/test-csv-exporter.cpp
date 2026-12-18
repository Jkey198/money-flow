#include <vector>
#include <QtTest>
#include "services/csv-exporter.h"

namespace {

std::vector<Category> categories() {
  return {
      {1, QStringLiteral("Продукты"), TransactionType::Expense, QStringLiteral("#3987e5")},
      {2, QStringLiteral("Зарплата"), TransactionType::Income, QStringLiteral("#199e70")},
  };
}

QStringList linesOf(const QString& csv) {
  QStringList lines = csv.split(QStringLiteral("\r\n"));
  // The text ends with a line break, so the last piece is empty
  lines.removeLast();
  return lines;
}

}  // namespace

class TestCsvExporter : public QObject {
  Q_OBJECT

private slots:
  // Pin the locale so the column separator (comma) and the decimal point (dot)
  // are deterministic on any machine, not just en_US.
  void initTestCase() {
    QLocale::setDefault(QLocale::c());
  }

  void emptyListHasBomAndHeaderOnly() {
    const QString csv = CsvExporter::toCsv({}, categories());

    QCOMPARE(csv.front(), QChar(0xFEFF));
    const QStringList lines = linesOf(csv);
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].mid(1), QStringLiteral("Дата,Тип,Категория,Сумма,Описание"));
  }

  void writesRowsOldestFirstWithDecimalDot() {
    const std::vector<Transaction> transactions = {
        {1, TransactionType::Expense, 125000, 1, QDate(2026, 11, 10), QStringLiteral("Рынок")},
        {2, TransactionType::Income, 5000099, 2, QDate(2026, 11, 3), QString()},
    };

    const QStringList lines = linesOf(CsvExporter::toCsv(transactions, categories()));

    QCOMPARE(lines.size(), 3);
    QCOMPARE(lines[1], QStringLiteral("03.11.2026,Доход,Зарплата,50000.99,"));
    QCOMPARE(lines[2], QStringLiteral("10.11.2026,Расход,Продукты,1250.00,Рынок"));
  }

  void quotesSeparatorsQuotesAndLineBreaks() {
    // A comma is now the column separator, so it must be quoted too.
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("a,b")), QStringLiteral("\"a,b\""));
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("a;b")), QStringLiteral("\"a;b\""));
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("say \"hi\"")),
             QStringLiteral("\"say \"\"hi\"\"\""));
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("one\ntwo")), QStringLiteral("\"one\ntwo\""));
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("plain")), QStringLiteral("plain"));
  }

  void neutralizesFormulas() {
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("=SUM(A1:A9)")),
             QStringLiteral("'=SUM(A1:A9)"));
    QCOMPARE(CsvExporter::escapeField(QStringLiteral("@cmd")), QStringLiteral("'@cmd"));
  }

  void unknownCategoryDoesNotBreakTheRow() {
    const std::vector<Transaction> transactions = {
        {1, TransactionType::Expense, 100, 99, QDate(2026, 11, 1), QStringLiteral("x")},
    };

    const QStringList lines = linesOf(CsvExporter::toCsv(transactions, categories()));

    QCOMPARE(lines[1], QStringLiteral("01.11.2026,Расход,Без категории,1.00,x"));
  }
};

QTEST_GUILESS_MAIN(TestCsvExporter)
#include "test-csv-exporter.moc"