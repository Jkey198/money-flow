#include "ui/budgets-widget.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "domain/money.h"
#include "services/analytics-service.h"
#include "services/finance-service.h"
#include "ui/budget-dialog.h"
#include "ui/theme.h"
#include "ui/widgets/period-selector.h"

namespace {

// Warn before the limit is actually hit
constexpr double kWarningRatio = 0.8;
constexpr int kProgressScale = 1000;

}  // namespace

BudgetsWidget::BudgetsWidget(FinanceService& finance, const AnalyticsService& analytics,
                             QWidget* parent)
    : QWidget(parent), finance_(finance), analytics_(analytics) {
  setObjectName(QStringLiteral("Page"));

  period_ = new PeriodSelector(this);
  auto* add_button =
      new QPushButton(QIcon(QStringLiteral(":/icons/plus.svg")), tr("Добавить лимит"), this);
  add_button->setProperty("variant", "primary");

  auto* copy_button = new QPushButton(tr("Скопировать с прошлого месяца"), this);

  auto* header = new QHBoxLayout;
  header->setSpacing(theme::kSpace);
  header->addWidget(theme::makeLabel(tr("Бюджеты"), "PageTitle", this));
  header->addStretch();
  header->addWidget(period_);
  header->addSpacing(2 * theme::kSpace);
  header->addWidget(copy_button);
  header->addWidget(add_button);

  summary_ = theme::makeRoleLabel(QString(), "secondary", this);

  // Rows live in a scroll area so a long list never squeezes the page
  auto* rows_container = new QWidget(this);
  rows_layout_ = new QVBoxLayout(rows_container);
  rows_layout_->setContentsMargins(0, 0, 0, 0);
  rows_layout_->setSpacing(theme::kSpace * 3 / 2);
  rows_layout_->addStretch();
  auto* scroll = new QScrollArea(this);
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidget(rows_container);

  QFrame* empty_card = theme::makeCard(this);
  auto* empty_add = new QPushButton(tr("Задать первый лимит"), empty_card);
  empty_add->setProperty("variant", "primary");
  auto* empty_title =
      theme::makeLabel(tr("На этот месяц лимиты не заданы"), "EmptyTitle", empty_card);
  auto* empty_text = theme::makeRoleLabel(
      tr("Лимит помогает не выйти за рамки: MoneyFlow покажет, сколько осталось, "
         "и предупредит о превышении."),
      "muted", empty_card);
  empty_text->setWordWrap(true);
  empty_text->setAlignment(Qt::AlignCenter);
  auto* empty_layout = new QVBoxLayout(empty_card);
  empty_layout->setContentsMargins(5 * theme::kSpace, 5 * theme::kSpace, 5 * theme::kSpace,
                                   5 * theme::kSpace);
  empty_layout->setSpacing(theme::kSpace);
  empty_layout->addStretch();
  empty_layout->addWidget(empty_title, 0, Qt::AlignHCenter);
  empty_layout->addWidget(empty_text);
  empty_layout->addSpacing(theme::kSpace);
  empty_layout->addWidget(empty_add, 0, Qt::AlignHCenter);
  empty_layout->addStretch();

  stack_ = new QStackedWidget(this);
  stack_->addWidget(scroll);
  stack_->addWidget(empty_card);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(theme::kPagePadding, theme::kPagePadding, theme::kPagePadding,
                             theme::kPagePadding);
  layout->setSpacing(2 * theme::kSpace);
  layout->addLayout(header);
  layout->addWidget(summary_);
  layout->addWidget(stack_, 1);

  connect(add_button, &QPushButton::clicked, this, &BudgetsWidget::addBudget);
  connect(copy_button, &QPushButton::clicked, this, &BudgetsWidget::copyFromPreviousMonth);
  connect(empty_add, &QPushButton::clicked, this, &BudgetsWidget::addBudget);
  connect(period_, &PeriodSelector::periodChanged, this, &BudgetsWidget::refresh);
  connect(&finance_, &FinanceService::transactionsChanged, this, &BudgetsWidget::refresh);
  connect(&finance_, &FinanceService::budgetsChanged, this, &BudgetsWidget::refresh);

  refresh();
}

void BudgetsWidget::refresh() {
  // deleteLater: refresh may run from a click handler of a button inside one of these rows
  while (rows_layout_->count() > 1) {
    QLayoutItem* item = rows_layout_->takeAt(0);
    if (QWidget* row = item->widget()) {
      row->hide();
      row->deleteLater();
    }
    delete item;
  }

  const std::vector<BudgetProgress> progress =
      analytics_.budgetProgress(period_->year(), period_->month());
  for (int i = 0; i < int(progress.size()); ++i) {
    rows_layout_->insertWidget(i, createRow(progress[i]));
  }

  const auto exceeded = std::count_if(progress.begin(), progress.end(),
                                      [](const BudgetProgress& p) { return p.isExceeded(); });
  const QString month = PeriodSelector::monthPhrase(period_->year(), period_->month());
  if (progress.empty()) {
    summary_->setText(tr("Лимиты на %1").arg(month));
  } else if (exceeded == 0) {
    summary_->setText(tr("Лимитов на %1: %2. Все в рамках.").arg(month).arg(progress.size()));
  } else {
    summary_->setText(
        tr("Лимитов на %1: %2. Превышено: %3.").arg(month).arg(progress.size()).arg(exceeded));
  }
  stack_->setCurrentIndex(progress.empty() ? 1 : 0);
}

QWidget* BudgetsWidget::createRow(const BudgetProgress& progress) {
  QFrame* card = theme::makeCard();

  auto* dot = new QLabel(card);
  dot->setPixmap(theme::dotIcon(QColor(progress.category_color)).pixmap(12, 12));
  auto* name = theme::makeLabel(progress.category_name, "CardTitle", card);

  // State is spelled out in words, color only reinforces it
  auto* status = new QLabel(card);
  status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  const double ratio = progress.ratio();
  if (progress.isExceeded()) {
    status->setText(tr("Превышение на %1").arg(money::format(-progress.remaining())));
    status->setProperty("tone", "danger");
  } else if (ratio >= kWarningRatio) {
    status->setText(tr("Осталось %1 — почти исчерпан").arg(money::format(progress.remaining())));
    status->setProperty("tone", "warning");
  } else {
    status->setText(tr("Осталось %1").arg(money::format(progress.remaining())));
    status->setProperty("role", "secondary");
  }

  auto* top = new QHBoxLayout;
  top->setSpacing(theme::kSpace);
  top->addWidget(dot);
  top->addWidget(name);
  top->addStretch();
  top->addWidget(status);

  auto* bar = new QProgressBar(card);
  bar->setRange(0, kProgressScale);
  bar->setValue(int(std::round(std::min(ratio, 1.0) * kProgressScale)));
  bar->setTextVisible(false);
  const char* bar_state = "ok";
  if (progress.isExceeded()) {
    bar_state = "exceeded";
  } else if (ratio >= kWarningRatio) {
    bar_state = "warning";
  }
  bar->setProperty("state", bar_state);
  bar->setAccessibleName(tr("Использовано %1 %").arg(int(std::round(ratio * 100))));

  auto* spent = theme::makeRoleLabel(
      tr("Потрачено %1 из %2 · %3 %")
          .arg(money::format(progress.spent_money), money::format(progress.budget.limit_money))
          .arg(int(std::round(ratio * 100))),
      "muted", card);
  auto* edit = new QPushButton(tr("Изменить"), card);
  edit->setProperty("variant", "ghost");
  auto* remove = new QPushButton(tr("Удалить"), card);
  remove->setProperty("variant", "ghost");

  auto* bottom = new QHBoxLayout;
  bottom->setSpacing(theme::kSpace / 2);
  bottom->addWidget(spent);
  bottom->addStretch();
  bottom->addWidget(edit);
  bottom->addWidget(remove);

  auto* layout = new QVBoxLayout(card);
  layout->setContentsMargins(theme::kCardPadding, theme::kCardPadding, theme::kCardPadding,
                             theme::kSpace);
  layout->setSpacing(theme::kSpace * 3 / 2);
  layout->addLayout(top);
  layout->addWidget(bar);
  layout->addLayout(bottom);

  const Budget budget = progress.budget;
  connect(edit, &QPushButton::clicked, this, [this, budget] { editBudget(budget); });
  connect(remove, &QPushButton::clicked, this, [this, budget] { removeBudget(budget); });
  return card;
}

void BudgetsWidget::addBudget() {
  // Offer only categories that have no limit yet this month
  std::set<std::uint64_t> taken;
  for (const Budget& budget : finance_.budgetsForMonth(period_->year(), period_->month())) {
    taken.insert(budget.category_id);
  }
  std::vector<Category> available;
  for (const Category& category : finance_.categoriesOfType(TransactionType::Expense)) {
    if (taken.count(category.id) == 0) available.push_back(category);
  }

  BudgetDialog dialog(available, PeriodSelector::monthPhrase(period_->year(), period_->month()),
                      this);
  if (dialog.exec() != QDialog::Accepted) return;
  finance_.setBudget(dialog.categoryId(), period_->year(), period_->month(), dialog.limitMoney());
}

void BudgetsWidget::copyFromPreviousMonth() {
  const QDate previous = QDate(period_->year(), period_->month(), 1).addMonths(-1);
  std::set<std::uint64_t> taken;
  for (const Budget& budget : finance_.budgetsForMonth(period_->year(), period_->month())) {
    taken.insert(budget.category_id);
  }

  // Limits already set this month win: copying never overwrites
  int copied = 0;
  for (const Budget& budget : finance_.budgetsForMonth(previous.year(), previous.month())) {
    if (taken.count(budget.category_id) != 0) continue;
    if (finance_.setBudget(budget.category_id, period_->year(), period_->month(),
                           budget.limit_money)) {
      ++copied;
    }
  }
  if (copied == 0) {
    QMessageBox::information(
        this, tr("Копирование лимитов"),
        tr("Нечего копировать: в прошлом месяце нет лимитов или все они уже заданы в этом."));
  }
}

void BudgetsWidget::editBudget(const Budget& budget) {
  BudgetDialog dialog(finance_.categoriesOfType(TransactionType::Expense),
                      PeriodSelector::monthPhrase(budget.year, budget.month), this);
  dialog.setBudget(budget);
  if (dialog.exec() != QDialog::Accepted) return;
  finance_.setBudget(budget.category_id, budget.year, budget.month, dialog.limitMoney());
}

void BudgetsWidget::removeBudget(const Budget& budget) {
  const Category* category = finance_.findCategory(budget.category_id);
  const QString name = category ? category->name : QString();
  const auto answer = QMessageBox::question(
      this, tr("Удалить лимит"),
      tr("Удалить лимит для категории «%1»? Операции останутся без изменений.").arg(name),
      QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
  if (answer == QMessageBox::Yes) finance_.removeBudget(budget.id);
}
