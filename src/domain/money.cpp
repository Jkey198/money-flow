#include "domain/money.h"

#include <limits>

namespace money {

namespace {

const QChar kNoBreakSpace(0x00A0);
const QChar kMinusSign(0x2212);
const QChar kRubleSign(0x20BD);

ParseResult failure(const QString& message) {
  ParseResult result;
  result.error = message;
  return result;
}

QString invalidCharactersMessage() {
  return QStringLiteral(
      "Сумма должна содержать только цифры и один разделитель — запятую или точку");
}

QString tooLargeMessage() {
  return QStringLiteral("Слишком большая сумма: максимум 10 000 000 000 ₽");
}

// Unsigned magnitude avoids overflow when negating INT64_MIN
QString formatMagnitude(std::uint64_t magnitude) {
  const QString digits = QString::number(magnitude / 100);
  QString grouped;
  grouped.reserve(digits.size() + digits.size() / 3);
  for (int i = 0; i < digits.size(); ++i) {
    if (i > 0 && (digits.size() - i) % 3 == 0) grouped.append(kNoBreakSpace);
    grouped.append(digits.at(i));
  }
  return grouped + QLatin1Char(',') +
         QStringLiteral("%1").arg(magnitude % 100, 2, 10, QLatin1Char('0'));
}

std::uint64_t magnitudeOf(std::int64_t kopecks) {
  const auto bits = static_cast<std::uint64_t>(kopecks);
  return kopecks < 0 ? ~bits + 1 : bits;
}

}  // namespace

ParseResult parse(const QString& text) {
  // Spaces of any kind are accepted as thousands separators
  QString cleaned;
  cleaned.reserve(text.size());
  for (const QChar ch : text) {
    if (!ch.isSpace()) cleaned.append(ch);
  }
  if (cleaned.endsWith(kRubleSign)) cleaned.chop(1);

  if (cleaned.isEmpty()) return failure(QStringLiteral("Введите сумму"));
  if (cleaned.startsWith(QLatin1Char('-')) || cleaned.startsWith(kMinusSign)) {
    return failure(QStringLiteral("Сумма должна быть больше нуля"));
  }

  int separator = -1;
  for (int i = 0; i < cleaned.size(); ++i) {
    const QChar ch = cleaned.at(i);
    if (ch == QLatin1Char(',') || ch == QLatin1Char('.')) {
      if (separator != -1) return failure(invalidCharactersMessage());
      separator = i;
    } else if (ch < QLatin1Char('0') || ch > QLatin1Char('9')) {
      return failure(invalidCharactersMessage());
    }
  }

  const QString integer_part = separator == -1 ? cleaned : cleaned.left(separator);
  const QString fraction_part = separator == -1 ? QString() : cleaned.mid(separator + 1);
  if (integer_part.isEmpty() && fraction_part.isEmpty()) {
    return failure(invalidCharactersMessage());
  }
  if (fraction_part.size() > 2) {
    return failure(QStringLiteral("Не больше двух знаков после запятой"));
  }

  constexpr std::int64_t kMaxRubles = kMaxAmountKopecks / 100;
  std::int64_t rubles = 0;
  for (const QChar ch : integer_part) {
    // Bail out before the value can grow past int64
    rubles = rubles * 10 + (ch.unicode() - '0');
    if (rubles > kMaxRubles) return failure(tooLargeMessage());
  }

  std::int64_t fraction = 0;
  if (!fraction_part.isEmpty()) {
    fraction = fraction_part.toLongLong();
    if (fraction_part.size() == 1) fraction *= 10;
  }

  ParseResult result;
  result.kopecks = rubles * 100 + fraction;
  if (result.kopecks > kMaxAmountKopecks) return failure(tooLargeMessage());
  if (result.kopecks == 0) return failure(QStringLiteral("Сумма должна быть больше нуля"));
  return result;
}

QString format(std::int64_t kopecks) {
  const QString sign = kopecks < 0 ? QString(kMinusSign) : QString();
  return sign + formatMagnitude(magnitudeOf(kopecks)) + kNoBreakSpace + kRubleSign;
}

QString formatSigned(std::int64_t kopecks) {
  if (kopecks > 0) return QLatin1Char('+') + format(kopecks);
  return format(kopecks);
}

QString formatForEditing(std::int64_t kopecks) {
  const std::uint64_t magnitude = magnitudeOf(kopecks);
  const QString sign = kopecks < 0 ? QStringLiteral("-") : QString();
  return sign + QString::number(magnitude / 100) + QLatin1Char(',') +
         QStringLiteral("%1").arg(magnitude % 100, 2, 10, QLatin1Char('0'));
}

std::int64_t saturatingAdd(std::int64_t a, std::int64_t b) {
  constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
  constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
  if (b > 0 && a > kMax - b) return kMax;
  if (b < 0 && a < kMin - b) return kMin;
  return a + b;
}

}  // namespace money
