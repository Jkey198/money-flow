#include "domain/default-categories.h"

std::vector<Category> defaultCategories() {
  // Colors follow the validated categorical order (CVD-safe on the dark card surface);
  // they are assigned once and stay with the category, never re-cycled by rank.
  return {
      {1, QStringLiteral("Продукты"), TransactionType::Expense, QStringLiteral("#3987e5")},
      {2, QStringLiteral("Кафе и рестораны"), TransactionType::Expense, QStringLiteral("#d95926")},
      {3, QStringLiteral("Транспорт"), TransactionType::Expense, QStringLiteral("#199e70")},
      {4, QStringLiteral("Жильё и ЖКХ"), TransactionType::Expense, QStringLiteral("#c98500")},
      {5, QStringLiteral("Развлечения"), TransactionType::Expense, QStringLiteral("#d55181")},
      {6, QStringLiteral("Здоровье"), TransactionType::Expense, QStringLiteral("#008300")},
      {7, QStringLiteral("Покупки"), TransactionType::Expense, QStringLiteral("#9085e9")},
      {8, QStringLiteral("Связь и подписки"), TransactionType::Expense, QStringLiteral("#e66767")},
      {9, QStringLiteral("Прочие расходы"), TransactionType::Expense,
       QString::fromLatin1(kNeutralCategoryColor)},
      {10, QStringLiteral("Зарплата"), TransactionType::Income, QStringLiteral("#3987e5")},
      {11, QStringLiteral("Стипендия"), TransactionType::Income, QStringLiteral("#d95926")},
      {12, QStringLiteral("Фриланс"), TransactionType::Income, QStringLiteral("#199e70")},
      {13, QStringLiteral("Подарки"), TransactionType::Income, QStringLiteral("#c98500")},
      {14, QStringLiteral("Прочие доходы"), TransactionType::Income,
       QString::fromLatin1(kNeutralCategoryColor)},
  };
}

FinanceData defaultFinanceData() {
  FinanceData data;
  data.categories = defaultCategories();
  return data;
}
