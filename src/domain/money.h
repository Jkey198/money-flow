#pragma once

#include <cstdint>

#include <QString>

namespace money {

// 10 billion rubles per operation: keeps any realistic sum far from int64 overflow
constexpr std::int64_t kMaxAmountKopecks = 1'000'000'000'000;

struct ParseResult {
  std::int64_t kopecks = 0;
  QString error;

  bool ok() const { return error.isEmpty(); }
};

// Parses user input such as "1 250,50" or "99.90" into a positive amount of kopecks
ParseResult parse(const QString& text);

// "1 250,00 ₽" with no-break spaces, "−" for negative values
QString format(std::int64_t kopecks);

// Same as format() but always shows the sign: "+1 250,00 ₽"
QString formatSigned(std::int64_t kopecks);

// "1250,00": compact form used to prefill input fields
QString formatForEditing(std::int64_t kopecks);

std::int64_t saturatingAdd(std::int64_t a, std::int64_t b);

}  // namespace money
