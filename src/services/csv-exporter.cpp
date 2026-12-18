#include "services/csv-exporter.h"

#include <algorithm>
#include <QLocale>
#include <QStringList>

#include "domain/money.h"

namespace {

// Without the BOM Excel opens UTF-8 files in the legacy code page and garbles Cyrillic
const QChar kByteOrderMark(0xFEFF);
const QString kLineEnd = QStringLiteral("\r\n");

// Detect system list separator: ru_RU -> ';', en_US -> ','
QChar listSeparator() {
  return QLatin1Char(',');
}

// Format amount with C locale: dot as decimal separator, no thousands separator.
// This avoids conflicts with the column separator (comma or semicolon).
QString amountColumn(std::int64_t kopecks) {
  return QLocale::c().toString(kopecks / 100.0, 'f', 2);
}

}  // namespace

QString CsvExporter::escapeField(const QString& field) {
  QString value = field;
  // A leading =, +, - or @ would be executed as a formula when the file is opened
  if (!value.isEmpty() && QStringLiteral("=+-@").contains(value.front())) {
    value.prepend(QLatin1Char('\''));
  }
  const bool needs_quotes = value.contains(QLatin1Char(';')) ||
                            value.contains(QLatin1Char(',')) ||
                            value.contains(QLatin1Char('"')) ||
                            value.contains(QLatin1Char('\n')) ||
                            value.contains(QLatin1Char('\r'));
  if (!needs_quotes) return value;

  value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
  return QLatin1Char('"') + value + QLatin1Char('"');
}

QString CsvExporter::toCsv(const std::vector<Transaction>& transactions,
                           const std::vector<Category>& categories) {
  std::vector<Transaction> sorted = transactions;
  std::sort(sorted.begin(), sorted.end(), [](const Transaction& a, const Transaction& b) {
    if (a.date != b.date) return a.date < b.date;
    return a.id < b.id;
  });

  const QChar sep = listSeparator();  // <-- здесь используется listSeparator()
  QString csv = kByteOrderMark;
  csv += QStringLiteral("Дата") + sep + QStringLiteral("Тип") + sep +
         QStringLiteral("Категория") + sep + QStringLiteral("Сумма") + sep +
         QStringLiteral("Описание") + kLineEnd;
  for (const Transaction& t : sorted) {
    const Category* category = findCategoryById(categories, t.category_id);
    const QStringList columns = {
        t.date.toString(QStringLiteral("dd.MM.yyyy")),
        t.type == TransactionType::Income ? QStringLiteral("Доход") : QStringLiteral("Расход"),
        escapeField(category ? category->name : QStringLiteral("Без категории")),
        amountColumn(t.amount_money),  // <-- возвращает "35000.00" (точка, без пробелов)
        escapeField(t.description),
    };
    csv += columns.join(sep) + kLineEnd;
  }
  return csv;
}