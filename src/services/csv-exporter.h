#pragma once

#include <vector>

#include <QString>

#include "domain/category.h"
#include "domain/transaction.h"

// Spreadsheet export; stateless. The format targets Russian-locale Excel and LibreOffice:
// ';' separator, decimal comma, UTF-8 with BOM.
class CsvExporter {
public:
  static QString toCsv(const std::vector<Transaction>& transactions,
                       const std::vector<Category>& categories);

  // Quotes a field when needed and neutralizes spreadsheet formulas
  static QString escapeField(const QString& field);
};
