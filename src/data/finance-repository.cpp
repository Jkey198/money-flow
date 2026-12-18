#include "data/finance-repository.h"

#include <cmath>
#include <cstdlib>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include "domain/money.h"
#include "domain/period.h"

namespace {

constexpr int kMinYear = 2000;
constexpr int kMaxYear = 2100;
// Doubles hold every integer exactly only below 2^53
constexpr double kMaxExactInteger = 9007199254740992.0;
// Leaves room for the next generated id to stay exact after a save and reload
constexpr std::int64_t kMaxId = 1'000'000'000'000'000;

QString formatMegabytes(qint64 bytes) {
  return QString::number(double(bytes) / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" МБ");
}

// Reads typed fields and remembers the first validation error with its location
class DocumentReader {
public:
  const QString& error() const { return error_; }

  bool fail(const QString& context, const QString& message) {
    error_ = context.isEmpty() ? message : context + QStringLiteral(": ") + message;
    return false;
  }

  bool readInteger(const QJsonObject& object, const QString& key, const QString& context,
                   std::int64_t* out) {
    const QJsonValue value = object.value(key);
    if (value.isUndefined()) return missing(context, key);
    const double number = value.toDouble();
    if (!value.isDouble() || std::floor(number) != number ||
        std::fabs(number) >= kMaxExactInteger) {
      return fail(context, QStringLiteral("поле \"%1\" должно быть целым числом").arg(key));
    }
    *out = static_cast<std::int64_t>(number);
    return true;
  }

  bool readId(const QJsonObject& object, const QString& key, const QString& context,
              std::uint64_t* out) {
    std::int64_t value = 0;
    if (!readInteger(object, key, context, &value)) return false;
    if (value < 1 || value > kMaxId) {
      return fail(context,
                  QStringLiteral("поле \"%1\" должно быть от 1 до %2").arg(key).arg(kMaxId));
    }
    *out = static_cast<std::uint64_t>(value);
    return true;
  }

  bool readString(const QJsonObject& object, const QString& key, const QString& context,
                  QString* out) {
    const QJsonValue value = object.value(key);
    if (value.isUndefined()) return missing(context, key);
    if (!value.isString()) {
      return fail(context, QStringLiteral("поле \"%1\" должно быть строкой").arg(key));
    }
    *out = value.toString();
    return true;
  }

  bool readType(const QJsonObject& object, const QString& context, TransactionType* out) {
    QString text;
    if (!readString(object, QStringLiteral("type"), context, &text)) return false;
    const std::optional<TransactionType> type = transactionTypeFromString(text);
    if (!type) {
      return fail(
          context,
          QStringLiteral("недопустимый тип \"%1\" (допустимо income или expense)").arg(text));
    }
    *out = *type;
    return true;
  }

  bool readArray(const QJsonObject& object, const QString& key, QJsonArray* out) {
    const QJsonValue value = object.value(key);
    if (value.isUndefined()) return missing(QString(), key);
    if (!value.isArray()) {
      return fail(QString(), QStringLiteral("Поле \"%1\" должно быть массивом").arg(key));
    }
    *out = value.toArray();
    return true;
  }

  bool readObject(const QJsonValue& value, const QString& context, QJsonObject* out) {
    if (!value.isObject()) return fail(context, QStringLiteral("элемент должен быть объектом"));
    *out = value.toObject();
    return true;
  }

private:
  bool missing(const QString& context, const QString& key) {
    const QString message = context.isEmpty()
                                ? QStringLiteral("Отсутствует обязательное поле \"%1\"")
                                : QStringLiteral("отсутствует обязательное поле \"%1\"");
    return fail(context, message.arg(key));
  }

  QString error_;
};

bool readCategories(DocumentReader& reader, const QJsonArray& array, FinanceData* data) {
  static const QRegularExpression kColorPattern(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
  std::set<std::uint64_t> ids;
  for (int i = 0; i < array.size(); ++i) {
    const QString context = QStringLiteral("categories[%1]").arg(i);
    QJsonObject object;
    Category category;
    if (!reader.readObject(array.at(i), context, &object) ||
        !reader.readId(object, QStringLiteral("id"), context, &category.id) ||
        !reader.readString(object, QStringLiteral("name"), context, &category.name) ||
        !reader.readType(object, context, &category.type) ||
        !reader.readString(object, QStringLiteral("color"), context, &category.color)) {
      return false;
    }
    if (!ids.insert(category.id).second) {
      return reader.fail(context, QStringLiteral("повторяющийся id %1").arg(category.id));
    }
    category.name = category.name.trimmed();
    if (category.name.isEmpty()) return reader.fail(context, QStringLiteral("пустое название"));
    if (category.name.size() > kMaxCategoryNameLength) {
      return reader.fail(
          context, QStringLiteral("название длиннее %1 символов").arg(kMaxCategoryNameLength));
    }
    if (!kColorPattern.match(category.color).hasMatch()) {
      return reader.fail(context, QStringLiteral("цвет должен быть в формате #RRGGBB"));
    }
    data->categories.push_back(category);
  }
  return true;
}

bool readTransactions(DocumentReader& reader, const QJsonArray& array, FinanceData* data) {
  std::set<std::uint64_t> ids;
  for (int i = 0; i < array.size(); ++i) {
    const QString context = QStringLiteral("transactions[%1]").arg(i);
    QJsonObject object;
    Transaction transaction;
    QString date_text;
    if (!reader.readObject(array.at(i), context, &object) ||
        !reader.readId(object, QStringLiteral("id"), context, &transaction.id) ||
        !reader.readType(object, context, &transaction.type) ||
        !reader.readInteger(object, QStringLiteral("amountMoney"), context,
                            &transaction.amount_money) ||
        !reader.readId(object, QStringLiteral("categoryId"), context, &transaction.category_id) ||
        !reader.readString(object, QStringLiteral("date"), context, &date_text)) {
      return false;
    }
    // Description is optional: an empty comment may be omitted
    if (object.contains(QStringLiteral("description")) &&
        !reader.readString(object, QStringLiteral("description"), context,
                           &transaction.description)) {
      return false;
    }

    if (!ids.insert(transaction.id).second) {
      return reader.fail(context, QStringLiteral("повторяющийся id %1").arg(transaction.id));
    }
    if (transaction.amount_money <= 0 || transaction.amount_money > money::kMaxAmountKopecks) {
      return reader.fail(context, QStringLiteral("сумма должна быть больше нуля и не больше %1")
                                      .arg(money::format(money::kMaxAmountKopecks)));
    }
    const std::optional<QDate> date = parseIsoDate(date_text);
    if (!date) {
      return reader.fail(
          context,
          QStringLiteral("некорректная дата \"%1\" (ожидается ГГГГ-ММ-ДД)").arg(date_text));
    }
    transaction.date = *date;
    const Category* category = findCategoryById(data->categories, transaction.category_id);
    if (category == nullptr) {
      return reader.fail(
          context, QStringLiteral("категория с id %1 не найдена").arg(transaction.category_id));
    }
    if (category->type != transaction.type) {
      return reader.fail(
          context,
          QStringLiteral("тип операции не совпадает с типом категории «%1»").arg(category->name));
    }
    if (transaction.description.size() > kMaxDescriptionLength) {
      return reader.fail(context,
                         QStringLiteral("описание длиннее %1 символов").arg(kMaxDescriptionLength));
    }
    data->transactions.push_back(transaction);
  }
  return true;
}

bool readBudgets(DocumentReader& reader, const QJsonArray& array, FinanceData* data) {
  std::set<std::uint64_t> ids;
  std::set<std::tuple<std::uint64_t, int, int>> months;
  for (int i = 0; i < array.size(); ++i) {
    const QString context = QStringLiteral("budgets[%1]").arg(i);
    QJsonObject object;
    Budget budget;
    std::int64_t year = 0;
    std::int64_t month = 0;
    if (!reader.readObject(array.at(i), context, &object) ||
        !reader.readId(object, QStringLiteral("id"), context, &budget.id) ||
        !reader.readId(object, QStringLiteral("categoryId"), context, &budget.category_id) ||
        !reader.readInteger(object, QStringLiteral("year"), context, &year) ||
        !reader.readInteger(object, QStringLiteral("month"), context, &month) ||
        !reader.readInteger(object, QStringLiteral("limitMoney"), context, &budget.limit_money)) {
      return false;
    }
    if (!ids.insert(budget.id).second) {
      return reader.fail(context, QStringLiteral("повторяющийся id %1").arg(budget.id));
    }
    const Category* category = findCategoryById(data->categories, budget.category_id);
    if (category == nullptr) {
      return reader.fail(context,
                         QStringLiteral("категория с id %1 не найдена").arg(budget.category_id));
    }
    if (category->type != TransactionType::Expense) {
      return reader.fail(context,
                         QStringLiteral("лимит можно задать только для категории расходов"));
    }
    if (year < kMinYear || year > kMaxYear) {
      return reader.fail(context, QStringLiteral("некорректный год %1").arg(year));
    }
    if (month < 1 || month > 12) {
      return reader.fail(context, QStringLiteral("месяц должен быть от 1 до 12"));
    }
    if (budget.limit_money <= 0 || budget.limit_money > money::kMaxAmountKopecks) {
      return reader.fail(context, QStringLiteral("лимит должен быть больше нуля и не больше %1")
                                      .arg(money::format(money::kMaxAmountKopecks)));
    }
    budget.year = int(year);
    budget.month = int(month);
    if (!months.emplace(budget.category_id, budget.year, budget.month).second) {
      return reader.fail(context, QStringLiteral("повторный лимит для этой категории и месяца"));
    }
    data->budgets.push_back(budget);
  }
  return true;
}

FinanceRepository::LoadResult invalid(const QString& error) {
  FinanceRepository::LoadResult result;
  result.status = FinanceRepository::LoadStatus::Invalid;
  result.error = error;
  return result;
}

}  // namespace

FinanceRepository::FinanceRepository(QString file_path, qint64 max_file_size)
    : file_path_(std::move(file_path)), max_file_size_(max_file_size) {}

QString FinanceRepository::defaultFilePath() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         QStringLiteral("/moneyflow.json");
}

FinanceRepository::LoadResult FinanceRepository::load() const {
  const QFileInfo info(file_path_);
  if (!info.exists()) {
    LoadResult result;
    result.status = LoadStatus::NotFound;
    return result;
  }
  if (info.size() > max_file_size_) {
    return invalid(QStringLiteral("Файл данных слишком большой: %1 (максимум %2)")
                       .arg(formatMegabytes(info.size()), formatMegabytes(max_file_size_)));
  }

  QFile file(file_path_);
  if (!file.open(QIODevice::ReadOnly)) {
    return invalid(QStringLiteral("Не удалось открыть файл данных: %1").arg(file.errorString()));
  }
  return deserialize(file.readAll());
}

FinanceRepository::SaveResult FinanceRepository::save(const FinanceData& data) const {
  const QFileInfo info(file_path_);
  if (!QDir().mkpath(info.absolutePath())) {
    return {false, QStringLiteral("Не удалось создать каталог %1").arg(info.absolutePath())};
  }

  QSaveFile file(file_path_);
  if (!file.open(QIODevice::WriteOnly)) {
    return {false,
            QStringLiteral("Не удалось открыть файл для записи: %1").arg(file.errorString())};
  }
  const QByteArray bytes = serialize(data);
  if (file.write(bytes) != bytes.size()) {
    const QString reason = file.errorString();
    file.cancelWriting();
    return {false, QStringLiteral("Не удалось записать данные: %1").arg(reason)};
  }
  if (!file.commit()) {
    return {false, QStringLiteral("Не удалось сохранить файл: %1").arg(file.errorString())};
  }
  return {true, QString()};
}

QString FinanceRepository::moveAsideBrokenFile() const {
  const QFileInfo info(file_path_);
  const QString stem = info.absolutePath() + QLatin1Char('/') + info.completeBaseName() +
                       QStringLiteral(".broken-") +
                       QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
  QString target = stem + QStringLiteral(".json");
  for (int attempt = 1; QFile::exists(target); ++attempt) {
    target = stem + QStringLiteral("-%1.json").arg(attempt);
  }
  return QFile::rename(file_path_, target) ? target : QString();
}

QByteArray FinanceRepository::serialize(const FinanceData& data) {
  QJsonArray transactions;
  for (const Transaction& t : data.transactions) {
    transactions.append(QJsonObject{
        {QStringLiteral("id"), qint64(t.id)},
        {QStringLiteral("type"), transactionTypeToString(t.type)},
        {QStringLiteral("amountMoney"), qint64(t.amount_money)},
        {QStringLiteral("categoryId"), qint64(t.category_id)},
        {QStringLiteral("date"), t.date.toString(Qt::ISODate)},
        {QStringLiteral("description"), t.description},
    });
  }

  QJsonArray categories;
  for (const Category& c : data.categories) {
    categories.append(QJsonObject{
        {QStringLiteral("id"), qint64(c.id)},
        {QStringLiteral("name"), c.name},
        {QStringLiteral("type"), transactionTypeToString(c.type)},
        {QStringLiteral("color"), c.color},
    });
  }

  QJsonArray budgets;
  for (const Budget& b : data.budgets) {
    budgets.append(QJsonObject{
        {QStringLiteral("id"), qint64(b.id)},
        {QStringLiteral("categoryId"), qint64(b.category_id)},
        {QStringLiteral("year"), b.year},
        {QStringLiteral("month"), b.month},
        {QStringLiteral("limitMoney"), qint64(b.limit_money)},
    });
  }

  const QJsonObject root{
      {QStringLiteral("schemaVersion"), kSchemaVersion},
      {QStringLiteral("currency"), data.currency},
      {QStringLiteral("openingBalanceMoney"), qint64(data.opening_balance_money)},
      {QStringLiteral("transactions"), transactions},
      {QStringLiteral("categories"), categories},
      {QStringLiteral("budgets"), budgets},
  };
  return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

FinanceRepository::LoadResult FinanceRepository::deserialize(const QByteArray& bytes) {
  if (bytes.trimmed().isEmpty()) return invalid(QStringLiteral("Файл данных пуст"));

  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse_error);
  if (parse_error.error != QJsonParseError::NoError) {
    return invalid(QStringLiteral("Некорректный JSON: %1 (позиция %2)")
                       .arg(parse_error.errorString())
                       .arg(parse_error.offset));
  }
  if (!document.isObject()) {
    return invalid(QStringLiteral("Корневой элемент файла должен быть JSON-объектом"));
  }

  const QJsonObject root = document.object();
  DocumentReader reader;
  std::int64_t version = 0;
  if (!reader.readInteger(root, QStringLiteral("schemaVersion"), QString(), &version)) {
    return invalid(reader.error());
  }
  if (version != kSchemaVersion) {
    return invalid(QStringLiteral("Неподдерживаемая версия формата файла: %1 (поддерживается %2)")
                       .arg(version)
                       .arg(kSchemaVersion));
  }

  LoadResult result;
  FinanceData& data = result.data;
  QJsonArray categories;
  QJsonArray transactions;
  QJsonArray budgets;
  if (!reader.readString(root, QStringLiteral("currency"), QString(), &data.currency) ||
      !reader.readInteger(root, QStringLiteral("openingBalanceMoney"), QString(),
                          &data.opening_balance_money) ||
      !reader.readArray(root, QStringLiteral("categories"), &categories) ||
      !reader.readArray(root, QStringLiteral("transactions"), &transactions) ||
      !reader.readArray(root, QStringLiteral("budgets"), &budgets)) {
    return invalid(reader.error());
  }
  if (data.currency != QLatin1String("RUB")) {
    return invalid(QStringLiteral("Поддерживается только валюта RUB, в файле указано \"%1\"")
                       .arg(data.currency));
  }
  if (std::llabs(data.opening_balance_money) > money::kMaxAmountKopecks) {
    return invalid(QStringLiteral("Слишком большой начальный остаток"));
  }
  // Categories first: transactions and budgets reference them
  if (!readCategories(reader, categories, &data) ||
      !readTransactions(reader, transactions, &data) || !readBudgets(reader, budgets, &data)) {
    return invalid(reader.error());
  }

  result.status = LoadStatus::Loaded;
  return result;
}
