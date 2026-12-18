#include "ui/transaction-dialog.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDateEdit>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "domain/money.h"
#include "services/finance-service.h"
#include "ui/theme.h"

TransactionDialog::TransactionDialog(const FinanceService& finance, QWidget* parent)
    : QDialog(parent), finance_(finance) {
  setWindowTitle(tr("Операция"));
  setModal(true);
  setMinimumWidth(460);
  

  title_ = theme::makeLabel(tr("Новая операция"), "PageTitle", this);

  // Sign and word on the button: the type never relies on color alone
  expense_button_ = new QPushButton(tr("− Расход"), this);
  income_button_ = new QPushButton(tr("+ Доход"), this);
  for (QPushButton* button : {expense_button_, income_button_}) {
    button->setObjectName(QStringLiteral("SegmentButton"));
    button->setCheckable(true);
    button->setAutoDefault(false);
  }
  expense_button_->setProperty("segment", "expense");
  income_button_->setProperty("segment", "income");
  auto* type_group = new QButtonGroup(this);
  type_group->addButton(expense_button_);
  type_group->addButton(income_button_);
  type_group->setExclusive(true);
  expense_button_->setChecked(true);

  auto* type_row = new QHBoxLayout;
  type_row->setSpacing(theme::kSpace);
  type_row->addWidget(expense_button_);
  type_row->addWidget(income_button_);

  amount_edit_ = new QLineEdit(this);
  amount_edit_->setObjectName(QStringLiteral("AmountEdit"));
  amount_edit_->setPlaceholderText(QStringLiteral("0,00"));
  amount_edit_->setMaxLength(20);
  amount_edit_->setAccessibleName(tr("Сумма в рублях"));
  amount_error_ = theme::makeRoleLabel(QString(), "error", this);
  amount_error_->hide();

  category_combo_ = new QComboBox(this);
  category_combo_->setAccessibleName(tr("Категория"));
  category_error_ = theme::makeRoleLabel(QString(), "error", this);
  category_error_->hide();

  date_edit_ = new QDateEdit(QDate::currentDate(), this);
  date_edit_->setCalendarPopup(true);
  date_edit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
  date_edit_->setAccessibleName(tr("Дата"));

  description_edit_ = new QLineEdit(this);
  description_edit_->setPlaceholderText(tr("Необязательно, например «Обед с коллегами»"));
  description_edit_->setMaxLength(kMaxDescriptionLength);
  description_edit_->setAccessibleName(tr("Описание"));

  form_error_ = theme::makeRoleLabel(QString(), "error", this);
  form_error_->setWordWrap(true);
  form_error_->hide();

  auto* fields = new QGridLayout;
  fields->setHorizontalSpacing(2 * theme::kSpace);
  fields->setVerticalSpacing(theme::kSpace / 2);
  fields->addWidget(theme::makeRoleLabel(tr("Категория"), "secondary", this), 0, 0);
  fields->addWidget(theme::makeRoleLabel(tr("Дата"), "secondary", this), 0, 1);
  fields->addWidget(category_combo_, 1, 0);
  fields->addWidget(date_edit_, 1, 1);
  fields->addWidget(category_error_, 2, 0, 1, 2);
  fields->setColumnStretch(0, 3);
  fields->setColumnStretch(1, 2);

  auto* cancel = new QPushButton(tr("Отмена"), this);
  cancel->setAutoDefault(false);
  auto* save = new QPushButton(tr("Сохранить"), this);
  save->setProperty("variant", "primary");
  save->setDefault(true);
  auto* buttons = new QHBoxLayout;
  buttons->addStretch();
  buttons->addWidget(cancel);
  buttons->addWidget(save);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(3 * theme::kSpace, 3 * theme::kSpace, 3 * theme::kSpace,
                             3 * theme::kSpace);
  layout->setSpacing(theme::kSpace);
  layout->addWidget(title_);
  layout->addSpacing(theme::kSpace);
  layout->addLayout(type_row);
  layout->addSpacing(theme::kSpace);
  layout->addWidget(theme::makeRoleLabel(tr("Сумма, ₽"), "secondary", this));
  layout->addWidget(amount_edit_);
  layout->addWidget(amount_error_);
  layout->addSpacing(theme::kSpace / 2);
  layout->addLayout(fields);
  layout->addSpacing(theme::kSpace / 2);
  layout->addWidget(theme::makeRoleLabel(tr("Описание"), "secondary", this));
  layout->addWidget(description_edit_);
  layout->addWidget(form_error_);
  layout->addSpacing(2 * theme::kSpace);
  layout->addLayout(buttons);

  connect(expense_button_, &QPushButton::clicked, this, &TransactionDialog::onTypeChanged);
  connect(income_button_, &QPushButton::clicked, this, &TransactionDialog::onTypeChanged);
  connect(amount_edit_, &QLineEdit::textEdited, this,
          [this] { clearFieldError(amount_error_, amount_edit_); });
  connect(category_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [this] { clearFieldError(category_error_, category_combo_); });
  connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
  connect(save, &QPushButton::clicked, this, &TransactionDialog::accept);

  // Explicit order: the form is filled top to bottom, Enter then saves
  setTabOrder(amount_edit_, category_combo_);
  setTabOrder(category_combo_, date_edit_);
  setTabOrder(date_edit_, description_edit_);
  setTabOrder(description_edit_, save);
  setTabOrder(save, cancel);

  reloadCategories(0);
  amount_edit_->setFocus();
}

void TransactionDialog::setTransaction(const Transaction& transaction) {
  title_->setText(tr("Изменить операцию"));
  result_ = transaction;
  const bool income = transaction.type == TransactionType::Income;
  (income ? income_button_ : expense_button_)->setChecked(true);
  reloadCategories(transaction.category_id);
  amount_edit_->setText(money::formatForEditing(transaction.amount_money));
  date_edit_->setDate(transaction.date);
  description_edit_->setText(transaction.description);
  amount_edit_->selectAll();
}

TransactionType TransactionDialog::selectedType() const {
  return income_button_->isChecked() ? TransactionType::Income : TransactionType::Expense;
}

void TransactionDialog::onTypeChanged() {
  const QString default_name = (selectedType() == TransactionType::Expense)
      ? tr("Обед с коллегами")
      : tr("Подарок от друга");
  reloadCategories(0, default_name);
  
  description_edit_->setPlaceholderText(
      tr("Необязательно, например «%1»").arg(default_name));
  
  if (amount_edit_->text().isEmpty()) amount_edit_->setFocus();
}

void TransactionDialog::reloadCategories(std::uint64_t preferred_id, const QString& default_name) {
  category_combo_->clear();
  for (const Category& category : finance_.categoriesOfType(selectedType())) {
    category_combo_->addItem(theme::dotIcon(QColor(category.color)), category.name,
                             QVariant::fromValue<qulonglong>(category.id));
  }
  int preferred = category_combo_->findData(QVariant::fromValue<qulonglong>(preferred_id));
  if (preferred >= 0) {
    category_combo_->setCurrentIndex(preferred);
    return;
  }
  if (!default_name.isEmpty()) {
    preferred = category_combo_->findText(default_name);
    if (preferred >= 0) {
      category_combo_->setCurrentIndex(preferred);
      return;
    }
  }
  category_combo_->setCurrentIndex(0);
}

void TransactionDialog::showFieldError(QLabel* label, QWidget* field, const QString& message) {
  label->setText(message);
  label->show();
  theme::setStyleProperty(field, "invalid", true);
}

void TransactionDialog::clearFieldError(QLabel* label, QWidget* field) {
  label->hide();
  theme::setStyleProperty(field, "invalid", false);
  form_error_->hide();
}

void TransactionDialog::accept() {
  bool valid = true;
  const money::ParseResult amount = money::parse(amount_edit_->text());
  if (!amount.ok()) {
    showFieldError(amount_error_, amount_edit_, amount.error);
    valid = false;
  }
  if (category_combo_->currentIndex() < 0) {
    showFieldError(category_error_, category_combo_, tr("Выберите категорию"));
    valid = false;
  }
  if (!valid) {
    (amount.ok() ? static_cast<QWidget*>(category_combo_) : amount_edit_)->setFocus();
    return;
  }

  Transaction candidate = result_;
  candidate.type = selectedType();
  candidate.amount_money = amount.kopecks;
  candidate.category_id = category_combo_->currentData().toULongLong();
  candidate.date = date_edit_->date();
  candidate.description = description_edit_->text().trimmed();

  // Same rules the service enforces, so the dialog never closes on data the service rejects
  const QString error = finance_.validate(candidate);
  if (!error.isEmpty()) {
    form_error_->setText(error);
    form_error_->show();
    return;
  }
  result_ = candidate;
  QDialog::accept();
}
