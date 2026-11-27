#include <limits>

#include <QString>
#include <QtTest>

#include "domain/money.h"

namespace {

// Formatted amounts use no-break spaces; expectations spell them as plain spaces
QString nbsp(QString text) {
  return text.replace(QLatin1Char(' '), QChar(0x00A0));
}

}  // namespace

class TestMoney : public QObject {
  Q_OBJECT

private slots:
  void parsesValidAmounts_data() {
    QTest::addColumn<QString>("input");
    QTest::addColumn<qint64>("expected");

    QTest::newRow("integer") << "1250" << qint64(125000);
    QTest::newRow("comma with kopecks") << "1250,00" << qint64(125000);
    QTest::newRow("dot separator") << "99.90" << qint64(9990);
    QTest::newRow("single fraction digit") << "1250,5" << qint64(125050);
    QTest::newRow("one kopeck") << "0,01" << qint64(1);
    QTest::newRow("thousands with spaces") << "1 250,00" << qint64(125000);
    QTest::newRow("no-break space") << QString("1") + QChar(0x00A0) + "250" << qint64(125000);
    QTest::newRow("surrounding spaces") << "  15  " << qint64(1500);
    QTest::newRow("trailing separator") << "15," << qint64(1500);
    QTest::newRow("ruble sign") << "15 ₽" << qint64(1500);
    QTest::newRow("maximum") << "10000000000" << qint64(money::kMaxAmountKopecks);
  }

  void parsesValidAmounts() {
    QFETCH(QString, input);
    QFETCH(qint64, expected);

    const money::ParseResult result = money::parse(input);
    QVERIFY2(result.ok(), qPrintable(result.error));
    QCOMPARE(qint64(result.kopecks), expected);
  }

  void rejectsInvalidAmounts_data() {
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("error_fragment");

    QTest::newRow("empty") << "" << "Введите сумму";
    QTest::newRow("only spaces") << "   " << "Введите сумму";
    QTest::newRow("zero") << "0" << "больше нуля";
    QTest::newRow("zero with kopecks") << "0,00" << "больше нуля";
    QTest::newRow("negative") << "-100" << "больше нуля";
    QTest::newRow("three fraction digits") << "12,345" << "двух знаков";
    QTest::newRow("letters") << "12abc" << "только цифры";
    QTest::newRow("two separators") << "1.250,00" << "только цифры";
    QTest::newRow("only separator") << "," << "только цифры";
    QTest::newRow("above maximum") << "10000000000,01" << "Слишком большая";
    QTest::newRow("int64 overflow") << "99999999999999999999999" << "Слишком большая";
  }

  void rejectsInvalidAmounts() {
    QFETCH(QString, input);
    QFETCH(QString, error_fragment);

    const money::ParseResult result = money::parse(input);
    QVERIFY(!result.ok());
    QVERIFY2(result.error.contains(error_fragment), qPrintable(result.error));
  }

  void formatsAmounts() {
    QCOMPARE(money::format(125000), nbsp("1 250,00 ₽"));
    QCOMPARE(money::format(9990), nbsp("99,90 ₽"));
    QCOMPARE(money::format(1), nbsp("0,01 ₽"));
    QCOMPARE(money::format(0), nbsp("0,00 ₽"));
    QCOMPARE(money::format(123456789), nbsp("1 234 567,89 ₽"));
    QCOMPARE(money::format(-125000), nbsp("−1 250,00 ₽"));
  }

  void formatsSignedAmounts() {
    QCOMPARE(money::formatSigned(125000), nbsp("+1 250,00 ₽"));
    QCOMPARE(money::formatSigned(-9990), nbsp("−99,90 ₽"));
    QCOMPARE(money::formatSigned(0), nbsp("0,00 ₽"));
  }

  void formatsForEditing() {
    QCOMPARE(money::formatForEditing(125000), QString("1250,00"));
    QCOMPARE(money::formatForEditing(5), QString("0,05"));
    // Round trip through the parser keeps the exact value
    QCOMPARE(qint64(money::parse(money::formatForEditing(987654321)).kopecks), qint64(987654321));
  }

  void formatsExtremeValuesWithoutOverflow() {
    const QString text = money::format(std::numeric_limits<std::int64_t>::min());
    QVERIFY(text.startsWith(QChar(0x2212)));
  }

  void saturatingAddDoesNotOverflow() {
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    QCOMPARE(qint64(money::saturatingAdd(2, 3)), qint64(5));
    QCOMPARE(qint64(money::saturatingAdd(kMax, 1)), qint64(kMax));
    QCOMPARE(qint64(money::saturatingAdd(kMin, -1)), qint64(kMin));
  }
};

QTEST_GUILESS_MAIN(TestMoney)
#include "test-money.moc"
