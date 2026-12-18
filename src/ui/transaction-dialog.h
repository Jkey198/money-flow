#pragma once

#include <QDialog>

#include "domain/transaction.h"

class FinanceService;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;

// "Новая операция" / "Изменить операцию" form. Errors are shown next to the fields and the
// input is never cleared on error. Storing the result is up to the caller.
class TransactionDialog : public QDialog {
  Q_OBJECT

public:
  explicit TransactionDialog(const FinanceService& finance, QWidget* parent = nullptr);

  void setTransaction(const Transaction& transaction);
  // Valid after the dialog was accepted
  Transaction transaction() const { return result_; }

public slots:
  void accept() override;

private:
  TransactionType selectedType() const;
  void onTypeChanged();
  void reloadCategories(std::uint64_t preferred_id, const QString& default_name = QString() );
  void showFieldError(QLabel* label, QWidget* field, const QString& message);
  void clearFieldError(QLabel* label, QWidget* field);

  const FinanceService& finance_;
  Transaction result_;

  QLabel* title_ = nullptr;
  QPushButton* expense_button_ = nullptr;
  QPushButton* income_button_ = nullptr;
  QLineEdit* amount_edit_ = nullptr;
  QLabel* amount_error_ = nullptr;
  QComboBox* category_combo_ = nullptr;
  QLabel* category_error_ = nullptr;
  QDateEdit* date_edit_ = nullptr;
  QLineEdit* description_edit_ = nullptr;
  QLabel* form_error_ = nullptr;
};
