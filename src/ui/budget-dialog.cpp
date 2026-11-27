#include "ui/budget-dialog.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "domain/money.h"
#include "ui/theme.h"

BudgetDialog::BudgetDialog(const std::vector<Category>& categories, const QString& month_title,
                           QWidget* parent)
    : QDialog(parent) {
  setWindowTitle(tr("Лимит на месяц"));
  setModal(true);
  setMinimumWidth(400);

  category_combo_ = new QComboBox(this);
  for (const Category& category : categories) {
    category_combo_->addItem(theme::dotIcon(QColor(category.color)), category.name,
                             QVariant::fromValue<qulonglong>(category.id));
  }
  category_error_ = theme::makeRoleLabel(QString(), "error", this);
  category_error_->hide();

  limit_edit_ = new QLineEdit(this);
  limit_edit_->setPlaceholderText(tr("Например, 15 000"));
  limit_edit_->setMaxLength(20);
  limit_error_ = theme::makeRoleLabel(QString(), "error", this);
  limit_error_->hide();

  auto* cancel = new QPushButton(tr("Отмена"), this);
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
  layout->addWidget(theme::makeLabel(tr("Лимит на %1").arg(month_title), "CardTitle", this));
  layout->addWidget(theme::makeRoleLabel(
      tr("Потраченная сумма считается по операциям этого месяца автоматически."), "muted", this));
  layout->addSpacing(theme::kSpace);
  layout->addWidget(theme::makeRoleLabel(tr("Категория расходов"), "secondary", this));
  layout->addWidget(category_combo_);
  layout->addWidget(category_error_);
  layout->addSpacing(theme::kSpace / 2);
  layout->addWidget(theme::makeRoleLabel(tr("Лимит, ₽"), "secondary", this));
  layout->addWidget(limit_edit_);
  layout->addWidget(limit_error_);
  layout->addSpacing(2 * theme::kSpace);
  layout->addLayout(buttons);

  connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
  connect(save, &QPushButton::clicked, this, &BudgetDialog::accept);
  connect(limit_edit_, &QLineEdit::textEdited, this, [this] {
    limit_error_->hide();
    theme::setStyleProperty(limit_edit_, "invalid", false);
  });

  if (categories.empty()) {
    category_error_->setText(tr("Для всех категорий расходов лимит на этот месяц уже задан"));
    category_error_->show();
    save->setEnabled(false);
  }
}

void BudgetDialog::setBudget(const Budget& budget) {
  const int index = category_combo_->findData(QVariant::fromValue<qulonglong>(budget.category_id));
  if (index >= 0) category_combo_->setCurrentIndex(index);
  category_combo_->setEnabled(false);
  limit_edit_->setText(money::formatForEditing(budget.limit_money));
  limit_edit_->selectAll();
}

std::uint64_t BudgetDialog::categoryId() const {
  return category_combo_->currentData().toULongLong();
}

void BudgetDialog::accept() {
  if (category_combo_->currentIndex() < 0) {
    category_error_->setText(tr("Выберите категорию"));
    category_error_->show();
    return;
  }
  const money::ParseResult parsed = money::parse(limit_edit_->text());
  if (!parsed.ok()) {
    // Keep the input as typed so the user can fix it
    limit_error_->setText(parsed.error);
    limit_error_->show();
    theme::setStyleProperty(limit_edit_, "invalid", true);
    limit_edit_->setFocus();
    return;
  }
  limit_money_ = parsed.kopecks;
  QDialog::accept();
}
