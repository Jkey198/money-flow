#pragma once

#include <cstdint>
#include <vector>

#include <QDate>
#include <QObject>
#include <QString>

#include "domain/finance-data.h"

// Single source of truth for operations, categories and budgets.
// Widgets never keep their own copies: they re-read from here on the change signals.
class FinanceService : public QObject {
  Q_OBJECT

public:
  explicit FinanceService(QObject* parent = nullptr);

  // Replaces the whole state, e.g. after loading from disk
  void reset(FinanceData data);
  const FinanceData& data() const { return data_; }

  const std::vector<Transaction>& transactions() const { return data_.transactions; }
  const std::vector<Category>& categories() const { return data_.categories; }
  const std::vector<Budget>& budgets() const { return data_.budgets; }
  std::int64_t openingBalance() const { return data_.opening_balance_money; }
  // May be negative (debt at the start); changes every balance, so it signals like an operation
  bool setOpeningBalance(std::int64_t balance_money);

  const Transaction* findTransaction(std::uint64_t id) const;
  const Category* findCategory(std::uint64_t id) const;
  // Case-insensitive, ignores surrounding spaces
  const Category* findCategoryByName(const QString& name) const;
  std::vector<Category> categoriesOfType(TransactionType type) const;

  // Empty string when the transaction can be stored
  QString validate(const Transaction& transaction) const;

  // The id field of the argument is ignored: the service assigns a fresh one
  bool addTransaction(const Transaction& transaction);
  bool updateTransaction(std::uint64_t id, const Transaction& updated);
  bool removeTransaction(std::uint64_t id);

  std::int64_t incomeForPeriod(const QDate& from, const QDate& to) const;
  std::int64_t expensesForPeriod(const QDate& from, const QDate& to) const;
  // Result for the period (income minus expenses) — not the balance
  std::int64_t netForPeriod(const QDate& from, const QDate& to) const;
  std::int64_t expensesForCategory(std::uint64_t category_id, const QDate& from,
                                   const QDate& to) const;
  // Opening balance plus everything that happened up to and including the date
  std::int64_t balanceAt(const QDate& date) const;

  // Creates the limit or replaces the existing one for the same category and month
  bool setBudget(std::uint64_t category_id, int year, int month, std::int64_t limit_money);
  bool removeBudget(std::uint64_t id);
  std::vector<Budget> budgetsForMonth(int year, int month) const;

signals:
  void transactionsChanged();
  void budgetsChanged();
  void operationFailed(const QString& message);

private:
  std::int64_t sumFor(TransactionType type, const QDate& from, const QDate& to) const;
  bool fail(const QString& message);

  FinanceData data_;
  std::uint64_t next_transaction_id_ = 1;
  std::uint64_t next_budget_id_ = 1;
};
