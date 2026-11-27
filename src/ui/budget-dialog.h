#pragma once

#include <cstdint>
#include <vector>

#include <QDialog>

#include "domain/budget.h"
#include "domain/category.h"

class QComboBox;
class QLabel;
class QLineEdit;

// Asks for an expense category and a monthly limit; validates input next to the fields
class BudgetDialog : public QDialog {
  Q_OBJECT

public:
  BudgetDialog(const std::vector<Category>& categories, const QString& month_title,
               QWidget* parent = nullptr);

  // Edit mode: the category is fixed, only the limit changes
  void setBudget(const Budget& budget);

  std::uint64_t categoryId() const;
  std::int64_t limitMoney() const { return limit_money_; }

public slots:
  void accept() override;

private:
  QComboBox* category_combo_ = nullptr;
  QLineEdit* limit_edit_ = nullptr;
  QLabel* limit_error_ = nullptr;
  QLabel* category_error_ = nullptr;
  std::int64_t limit_money_ = 0;
};
