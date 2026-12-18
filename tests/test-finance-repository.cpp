#include <functional>
#include <vector>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "data/finance-repository.h"

namespace {

FinanceData sampleData() {
  FinanceData data;
  data.opening_balance_money = -150050;
  data.categories = {
      {1, QStringLiteral("Кафе и рестораны"), TransactionType::Expense, QStringLiteral("#d95926")},
      {2, QStringLiteral("Зарплата"), TransactionType::Income, QStringLiteral("#3987e5")},
  };
  data.transactions = {
      {1, TransactionType::Expense, 125000, 1, QDate(2026, 11, 20),
       QStringLiteral("Ужин в «Пушкине», \"с друзьями\" 🍝")},
      {7, TransactionType::Income, 5000000, 2, QDate(2026, 11, 5), QString()},
  };
  data.budgets = {{3, 1, 2026, 11, 1500000}};
  return data;
}

QJsonObject validDocument() {
  return QJsonDocument::fromJson(FinanceRepository::serialize(sampleData())).object();
}

QJsonObject withTransactionField(QJsonObject document, const QString& key,
                                 const QJsonValue& value) {
  QJsonArray transactions = document.value(QStringLiteral("transactions")).toArray();
  QJsonObject first = transactions.at(0).toObject();
  first.insert(key, value);
  transactions.replace(0, first);
  document.insert(QStringLiteral("transactions"), transactions);
  return document;
}

QByteArray toBytes(const QJsonObject& document) {
  return QJsonDocument(document).toJson();
}

void writeFile(const QString& path, const QByteArray& bytes) {
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(bytes), qint64(bytes.size()));
}

QByteArray readFile(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  return file.readAll();
}

}  // namespace

class TestFinanceRepository : public QObject {
  Q_OBJECT

private slots:
  void roundTripPreservesData() {
    QTemporaryDir dir;
    const FinanceRepository repository(dir.filePath(QStringLiteral("nested/moneyflow.json")));
    const FinanceData original = sampleData();

    const FinanceRepository::SaveResult saved = repository.save(original);
    QVERIFY2(saved.ok, qPrintable(saved.error));
    const FinanceRepository::LoadResult loaded = repository.load();

    QCOMPARE(int(loaded.status), int(FinanceRepository::LoadStatus::Loaded));
    QCOMPARE(qint64(loaded.data.opening_balance_money), qint64(original.opening_balance_money));
    QCOMPARE(loaded.data.transactions.size(), original.transactions.size());
    for (std::size_t i = 0; i < original.transactions.size(); ++i) {
      const Transaction& expected = original.transactions[i];
      const Transaction& actual = loaded.data.transactions[i];
      QCOMPARE(actual.id, expected.id);
      QCOMPARE(int(actual.type), int(expected.type));
      QCOMPARE(qint64(actual.amount_money), qint64(expected.amount_money));
      QCOMPARE(actual.category_id, expected.category_id);
      QCOMPARE(actual.date, expected.date);
      QCOMPARE(actual.description, expected.description);
    }
    QCOMPARE(loaded.data.categories.size(), original.categories.size());
    QCOMPARE(loaded.data.categories[0].name, original.categories[0].name);
    QCOMPARE(loaded.data.categories[0].color, original.categories[0].color);
    QCOMPARE(loaded.data.budgets.size(), std::size_t(1));
    QCOMPARE(qint64(loaded.data.budgets[0].limit_money), qint64(1500000));
  }

  void serializedJsonFollowsDocumentedSchema() {
    const QJsonObject document = validDocument();

    QCOMPARE(document.value(QStringLiteral("schemaVersion")).toInt(), 1);
    QCOMPARE(document.value(QStringLiteral("currency")).toString(), QStringLiteral("RUB"));
    const QJsonObject transaction =
        document.value(QStringLiteral("transactions")).toArray().at(0).toObject();
    QCOMPARE(transaction.value(QStringLiteral("type")).toString(), QStringLiteral("expense"));
    QCOMPARE(transaction.value(QStringLiteral("amountMoney")).toDouble(), 125000.0);
    QCOMPARE(transaction.value(QStringLiteral("date")).toString(), QStringLiteral("2026-11-20"));
    QCOMPARE(transaction.value(QStringLiteral("categoryId")).toInt(), 1);
  }

  void missingFileReportsNotFound() {
    QTemporaryDir dir;
    const FinanceRepository repository(dir.filePath(QStringLiteral("absent.json")));

    QCOMPARE(int(repository.load().status), int(FinanceRepository::LoadStatus::NotFound));
  }

  void corruptJsonIsReportedAndFileIsKept() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("moneyflow.json"));
    const QByteArray garbage = "{ \"schemaVersion\": 1, \"transactions\": [ ";
    writeFile(path, garbage);
    const FinanceRepository repository(path);

    const FinanceRepository::LoadResult result = repository.load();

    QCOMPARE(int(result.status), int(FinanceRepository::LoadStatus::Invalid));
    QVERIFY(result.error.contains(QStringLiteral("JSON")));
    QCOMPARE(readFile(path), garbage);
  }

  void emptyFileIsInvalid() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("moneyflow.json"));
    writeFile(path, QByteArray());

    const FinanceRepository::LoadResult result = FinanceRepository(path).load();

    QCOMPARE(int(result.status), int(FinanceRepository::LoadStatus::Invalid));
    QVERIFY2(result.error.contains(QStringLiteral("пуст")), qPrintable(result.error));
  }

  void oversizedFileIsRejected() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("moneyflow.json"));
    writeFile(path, toBytes(validDocument()));

    const FinanceRepository::LoadResult result = FinanceRepository(path, 16).load();

    QCOMPARE(int(result.status), int(FinanceRepository::LoadStatus::Invalid));
    QVERIFY2(result.error.contains(QStringLiteral("слишком большой")), qPrintable(result.error));
  }

  void rejectsInvalidDocuments() {
    struct Case {
      const char* name;
      std::function<QByteArray()> make;
      QString error_fragment;
    };
    const auto mutate = [](const QString& key, const QJsonValue& value) {
      return [key, value] { return toBytes(withTransactionField(validDocument(), key, value)); };
    };

    const std::vector<Case> cases = {
        {"root is an array", [] { return QByteArray("[]"); }, QStringLiteral("объект")},
        {"unknown schema version",
         [] {
           QJsonObject document = validDocument();
           document.insert(QStringLiteral("schemaVersion"), 2);
           return toBytes(document);
         },
         QStringLiteral("версия")},
        {"missing transactions",
         [] {
           QJsonObject document = validDocument();
           document.remove(QStringLiteral("transactions"));
           return toBytes(document);
         },
         QStringLiteral("transactions")},
        {"unknown currency",
         [] {
           QJsonObject document = validDocument();
           document.insert(QStringLiteral("currency"), QStringLiteral("USD"));
           return toBytes(document);
         },
         QStringLiteral("RUB")},
        {"transfer type", mutate(QStringLiteral("type"), QStringLiteral("transfer")),
         QStringLiteral("тип")},
        {"zero amount", mutate(QStringLiteral("amountMoney"), 0), QStringLiteral("сумма")},
        {"fractional amount", mutate(QStringLiteral("amountMoney"), 12.5), QStringLiteral("целым")},
        {"amount as text", mutate(QStringLiteral("amountMoney"), QStringLiteral("100")),
         QStringLiteral("целым")},
        {"impossible date", mutate(QStringLiteral("date"), QStringLiteral("2026-02-30")),
         QStringLiteral("дата")},
        {"unknown category", mutate(QStringLiteral("categoryId"), 42), QStringLiteral("категория")},
        {"category of other type", mutate(QStringLiteral("categoryId"), 2), QStringLiteral("тип")},
        {"duplicate transaction id", mutate(QStringLiteral("id"), 7),
         QStringLiteral("повторяющийся")},
        {"description is not text", mutate(QStringLiteral("description"), 5),
         QStringLiteral("description")},
        // 2^53: the next generated id would no longer survive a save as a JSON double
        {"id at 2^53", mutate(QStringLiteral("id"), 9007199254740992.0), QStringLiteral("целым")},
        {"id above the id limit", mutate(QStringLiteral("id"), 1000000000000001.0),
         QStringLiteral("от 1 до")},
        {"bad category color",
         [] {
           QJsonObject document = validDocument();
           QJsonArray categories = document.value(QStringLiteral("categories")).toArray();
           QJsonObject first = categories.at(0).toObject();
           first.insert(QStringLiteral("color"), QStringLiteral("red"));
           categories.replace(0, first);
           document.insert(QStringLiteral("categories"), categories);
           return toBytes(document);
         },
         QStringLiteral("#RRGGBB")},
        {"budget month out of range",
         [] {
           QJsonObject document = validDocument();
           QJsonArray budgets = document.value(QStringLiteral("budgets")).toArray();
           QJsonObject first = budgets.at(0).toObject();
           first.insert(QStringLiteral("month"), 13);
           budgets.replace(0, first);
           document.insert(QStringLiteral("budgets"), budgets);
           return toBytes(document);
         },
         QStringLiteral("месяц")},
        {"budget for income category",
         [] {
           QJsonObject document = validDocument();
           QJsonArray budgets = document.value(QStringLiteral("budgets")).toArray();
           QJsonObject first = budgets.at(0).toObject();
           first.insert(QStringLiteral("categoryId"), 2);
           budgets.replace(0, first);
           document.insert(QStringLiteral("budgets"), budgets);
           return toBytes(document);
         },
         QStringLiteral("расходов")},
    };

    for (const Case& test_case : cases) {
      const FinanceRepository::LoadResult result = FinanceRepository::deserialize(test_case.make());
      const QString context =
          QStringLiteral("%1 -> %2").arg(QString::fromUtf8(test_case.name), result.error);
      QVERIFY2(result.status == FinanceRepository::LoadStatus::Invalid, qPrintable(context));
      QVERIFY2(result.error.contains(test_case.error_fragment, Qt::CaseInsensitive),
               qPrintable(context));
    }
  }

  void movesBrokenFileAside() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("moneyflow.json"));
    writeFile(path, "not json");
    const FinanceRepository repository(path);

    const QString moved_to = repository.moveAsideBrokenFile();

    QVERIFY(!moved_to.isEmpty());
    QVERIFY(!QFile::exists(path));
    QCOMPARE(readFile(moved_to), QByteArray("not json"));
    QVERIFY(moved_to.contains(QStringLiteral(".broken-")));
  }

  // The shipped demo file must stay loadable whenever the schema or validation changes
  void sampleDataFileIsValid() {
    const FinanceRepository repository(QStringLiteral(MONEYFLOW_SOURCE_DIR) +
                                       QStringLiteral("/examples/sample-data.json"));

    const FinanceRepository::LoadResult result = repository.load();

    QVERIFY2(result.status == FinanceRepository::LoadStatus::Loaded, qPrintable(result.error));
    QVERIFY(!result.data.transactions.empty());
    QVERIFY(!result.data.budgets.empty());
  }

  void saveReportsUnwritableLocation() {
    QTemporaryDir dir;
    const QString blocker = dir.filePath(QStringLiteral("file"));
    writeFile(blocker, "x");
    // A regular file where a directory is expected makes the write fail
    const FinanceRepository repository(blocker + QStringLiteral("/moneyflow.json"));

    const FinanceRepository::SaveResult result = repository.save(sampleData());

    QVERIFY(!result.ok);
    QVERIFY(!result.error.isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestFinanceRepository)
#include "test-finance-repository.moc"
