#pragma once

#include <optional>

#include <QDate>
#include <QString>

// Strict YYYY-MM-DD: Qt::ISODate alone also accepts forms with a time part
inline std::optional<QDate> parseIsoDate(const QString& text) {
  const QDate date = QDate::fromString(text, Qt::ISODate);
  if (!date.isValid() || text.size() != 10) return std::nullopt;
  return date;
}

// Inclusive date range
struct Period {
  QDate from;
  QDate to;

  static Period month(int year, int month) {
    const QDate first(year, month, 1);
    return {first, QDate(year, month, first.daysInMonth())};
  }

  static Period monthOf(const QDate& date) { return month(date.year(), date.month()); }

  bool contains(const QDate& date) const { return date >= from && date <= to; }
};
