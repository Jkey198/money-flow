#include "services/finance-service.h"

#include <algorithm>
#include <iterator>
#include <numeric>

#include "domain/money.h"

namespace {

constexpr int kMinBudgetYear = 2000;
constexpr int kMaxBudgetYear = 2100;

template <typename Item>
std::uint64_t nextIdAfter(const std::vector<Item>& items) {
  const auto max_item = std::max_element(items.begin(), items.end(),
                                         [](const Item& a, const Item& b) { return a.id < b.id; });
  return max_item == items.end() ? 1 : max_item->id + 1;
}

}  // namespace

FinanceService::FinanceService(QObject* parent) : QObject(parent) {}

void FinanceService::reset(FinanceData data) {
  data_ = std::move(data);
  next_transaction_id_ = nextIdAfter(data_.transactions);
  next_budget_id_ = nextIdAfter(data_.budgets);
  emit transactionsChanged();
  emit budgetsChanged();
}

bool FinanceService::setOpeningBalance(std::int64_t balance_money) {
  if (balance_money > money::kMaxAmountKopecks || balance_money < -money::kMaxAmountKopecks) {
    return fail(
        tr("Слишком большой остаток: максимум %1").arg(money::format(money::kMaxAmountKopecks)));
  }
  if (balance_money == data_.opening_balance_money) return true;

  data_.opening_balance_money = balance_money;
  emit transactionsChanged();
  return true;
}

const Transaction* FinanceService::findTransaction(std::uint64_t id) const {
  const auto it = std::find_if(data_.transactions.begin(), data_.transactions.end(),
                               [id](const Transaction& t) { return t.id == id; });
  return it == data_.transactions.end() ? nullptr : &*it;
}

const Category* FinanceService::findCategory(std::uint64_t id) const {
  return findCategoryById(data_.categories, id);
}

const Category* FinanceService::findCategoryByName(const QString& name) const {
  // Qualified call: the member of the same name would otherwise hide the domain helper
  return ::findCategoryByName(data_.categories, name);
}

std::vector<Category> FinanceService::categoriesOfType(TransactionType type) const {
  std::vector<Category> result;
  std::copy_if(data_.categories.begin(), data_.categories.end(), std::back_inserter(result),
               [type](const Category& c) { return c.type == type; });
  return result;
}

QString FinanceService::validate(const Transaction& transaction) const {
  if (transaction.amount_money <= 0) return tr("Сумма должна быть больше нуля");
  if (transaction.amount_money > money::kMaxAmountKopecks) {
    return tr("Слишком большая сумма: максимум %1").arg(money::format(money::kMaxAmountKopecks));
  }
  if (!transaction.date.isValid()) return tr("Укажите корректную дату");

  const Category* category = findCategory(transaction.category_id);
  if (category == nullptr) return tr("Выберите категорию");
  if (category->type != transaction.type) {
    return transaction.type == TransactionType::Income
               ? tr("Категория «%1» предназначена для расходов").arg(category->name)
               : tr("Категория «%1» предназначена для доходов").arg(category->name);
  }
  // Measured after trimming, exactly as the text will be stored
  if (transaction.description.trimmed().size() > kMaxDescriptionLength) {
    return tr("Описание не должно быть длиннее %1 символов").arg(kMaxDescriptionLength);
  }
  return {};
}

bool FinanceService::addTransaction(const Transaction& transaction) {
  const QString error = validate(transaction);
  if (!error.isEmpty()) return fail(error);

  Transaction stored = transaction;
  stored.id = next_transaction_id_++;
  stored.description = stored.description.trimmed();
  data_.transactions.push_back(stored);
  emit transactionsChanged();
  return true;
}

bool FinanceService::updateTransaction(std::uint64_t id, const Transaction& updated) {
  const auto it = std::find_if(data_.transactions.begin(), data_.transactions.end(),
                               [id](const Transaction& t) { return t.id == id; });
  if (it == data_.transactions.end()) return fail(tr("Операция не найдена"));

  const QString error = validate(updated);
  if (!error.isEmpty()) return fail(error);

  *it = updated;
  it->id = id;
  it->description = it->description.trimmed();
  emit transactionsChanged();
  return true;
}

bool FinanceService::removeTransaction(std::uint64_t id) {
  const auto it = std::find_if(data_.transactions.begin(), data_.transactions.end(),
                               [id](const Transaction& t) { return t.id == id; });
  if (it == data_.transactions.end()) return fail(tr("Операция не найдена"));

  data_.transactions.erase(it);
  emit transactionsChanged();
  return true;
}

std::int64_t FinanceService::incomeForPeriod(const QDate& from, const QDate& to) const {
  return sumFor(TransactionType::Income, from, to);
}

std::int64_t FinanceService::expensesForPeriod(const QDate& from, const QDate& to) const {
  return sumFor(TransactionType::Expense, from, to);
}

std::int64_t FinanceService::netForPeriod(const QDate& from, const QDate& to) const {
  return money::saturatingAdd(incomeForPeriod(from, to), -expensesForPeriod(from, to));
}

std::int64_t FinanceService::expensesForCategory(std::uint64_t category_id, const QDate& from,
                                                 const QDate& to) const {
  return std::accumulate(data_.transactions.begin(), data_.transactions.end(), std::int64_t{0},
                         [&](std::int64_t sum, const Transaction& t) {
                           const bool matches = t.type == TransactionType::Expense &&
                                                t.category_id == category_id && t.date >= from &&
                                                t.date <= to;
                           return matches ? money::saturatingAdd(sum, t.amount_money) : sum;
                         });
}

std::int64_t FinanceService::balanceAt(const QDate& date) const {
  return std::accumulate(
      data_.transactions.begin(), data_.transactions.end(), data_.opening_balance_money,
      [&date](std::int64_t balance, const Transaction& t) {
        if (t.date > date) return balance;
        return t.type == TransactionType::Income ? money::saturatingAdd(balance, t.amount_money)
                                                 : money::saturatingAdd(balance, -t.amount_money);
      });
}

bool FinanceService::setBudget(std::uint64_t category_id, int year, int month,
                               std::int64_t limit_money) {
  const Category* category = findCategory(category_id);
  if (category == nullptr) return fail(tr("Выберите категорию"));
  if (category->type != TransactionType::Expense) {
    return fail(tr("Лимит можно задать только для категории расходов"));
  }
  if (month < 1 || month > 12 || year < kMinBudgetYear || year > kMaxBudgetYear) {
    return fail(tr("Некорректный месяц бюджета"));
  }
  if (limit_money <= 0) return fail(tr("Лимит должен быть больше нуля"));
  if (limit_money > money::kMaxAmountKopecks) return fail(tr("Слишком большой лимит"));

  const auto existing =
      std::find_if(data_.budgets.begin(), data_.budgets.end(), [&](const Budget& b) {
        return b.category_id == category_id && b.year == year && b.month == month;
      });
  if (existing != data_.budgets.end()) {
    existing->limit_money = limit_money;
  } else {
    data_.budgets.push_back({next_budget_id_++, category_id, year, month, limit_money});
  }
  emit budgetsChanged();
  return true;
}

bool FinanceService::removeBudget(std::uint64_t id) {
  const auto it = std::find_if(data_.budgets.begin(), data_.budgets.end(),
                               [id](const Budget& b) { return b.id == id; });
  if (it == data_.budgets.end()) return fail(tr("Лимит не найден"));

  data_.budgets.erase(it);
  emit budgetsChanged();
  return true;
}

std::vector<Budget> FinanceService::budgetsForMonth(int year, int month) const {
  std::vector<Budget> result;
  std::copy_if(data_.budgets.begin(), data_.budgets.end(), std::back_inserter(result),
               [=](const Budget& b) { return b.year == year && b.month == month; });
  return result;
}

std::int64_t FinanceService::sumFor(TransactionType type, const QDate& from,
                                    const QDate& to) const {
  return std::accumulate(data_.transactions.begin(), data_.transactions.end(), std::int64_t{0},
                         [&](std::int64_t sum, const Transaction& t) {
                           const bool matches = t.type == type && t.date >= from && t.date <= to;
                           return matches ? money::saturatingAdd(sum, t.amount_money) : sum;
                         });
}

bool FinanceService::fail(const QString& message) {
  emit operationFailed(message);
  return false;
}
