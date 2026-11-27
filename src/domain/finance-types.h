#pragma once

#include <optional>

#include <QString>

enum class TransactionType { Income, Expense };

// Canonical spelling used in the JSON data file
inline QString transactionTypeToString(TransactionType type) {
  return type == TransactionType::Income ? QStringLiteral("income") : QStringLiteral("expense");
}

inline std::optional<TransactionType> transactionTypeFromString(const QString& text) {
  const QString normalized = text.trimmed().toLower();
  if (normalized == QLatin1String("income")) return TransactionType::Income;
  if (normalized == QLatin1String("expense")) return TransactionType::Expense;
  return std::nullopt;
}
