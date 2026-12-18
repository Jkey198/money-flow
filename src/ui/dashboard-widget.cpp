#include "ui/dashboard-widget.h"

#include <cstdlib>

#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "domain/money.h"
#include "services/analytics-service.h"
#include "services/finance-service.h"
#include "ui/theme.h"
#include "ui/widgets/donut-chart-widget.h"
#include "ui/widgets/period-selector.h"
#include "ui/widgets/stat-card.h"

namespace {

constexpr std::size_t kRecentCount = 7;

}  // namespace

DashboardWidget::DashboardWidget(FinanceService& finance, const AnalyticsService& analytics,
                                 QWidget* parent)
    : QWidget(parent), finance_(finance), analytics_(analytics) {
  setObjectName(QStringLiteral("Page"));

  period_ = new PeriodSelector(this);
  auto* add_button =
      new QPushButton(QIcon(QStringLiteral(":/icons/plus.svg")), tr("Добавить операцию"), this);
  add_button->setProperty("variant", "primary");

  auto* balance_button = new QPushButton(tr("Начальный остаток"), this);
  balance_button->setProperty("variant", "ghost");

  auto* header = new QHBoxLayout;
  header->setSpacing(theme::kSpace);
  header->addWidget(theme::makeLabel(tr("Обзор"), "PageTitle", this));
  header->addStretch();
  header->addWidget(period_);
  header->addSpacing(2 * theme::kSpace);
  header->addWidget(balance_button);
  header->addWidget(add_button);

  balance_card_ = new StatCard(tr("Баланс сейчас"), this);
  income_card_ = new StatCard(QString(), this);
  expense_card_ = new StatCard(QString(), this);
  net_card_ = new StatCard(QString(), this);
  auto* cards = new QHBoxLayout;
  cards->setSpacing(2 * theme::kSpace);
  for (StatCard* card : {balance_card_, income_card_, expense_card_, net_card_}) {
    cards->addWidget(card);
  }

  QFrame* chart_card = theme::makeCard(this);
  chart_title_ = theme::makeLabel(QString(), "CardTitle", chart_card);
  donut_ = new DonutChartWidget(chart_card);
  auto* chart_layout = new QVBoxLayout(chart_card);
  chart_layout->setContentsMargins(theme::kCardPadding, theme::kCardPadding, theme::kCardPadding,
                                   theme::kCardPadding);
  chart_layout->setSpacing(theme::kSpace);
  chart_layout->addWidget(chart_title_);
  chart_layout->addWidget(donut_, 1);

  QFrame* recent_card = theme::makeCard(this);
  auto* show_all = new QPushButton(tr("Все операции →"), recent_card);
  show_all->setProperty("variant", "ghost");
  auto* recent_header = new QHBoxLayout;
  recent_header->addWidget(theme::makeLabel(tr("Последние операции"), "CardTitle", recent_card));
  recent_header->addStretch();
  recent_header->addWidget(show_all);

  auto* recent_list = new QWidget(recent_card);
  recent_layout_ = new QVBoxLayout(recent_list);
  recent_layout_->setContentsMargins(0, 0, 0, 0);
  recent_layout_->setSpacing(0);
  recent_layout_->addStretch();

  auto* recent_empty = theme::makeRoleLabel(
      tr("Операций пока нет.\nНажмите «Добавить операцию», чтобы записать первый доход "
         "или расход."),
      "muted", recent_card);
  recent_empty->setWordWrap(true);
  recent_empty->setAlignment(Qt::AlignCenter);

  recent_stack_ = new QStackedWidget(recent_card);
  recent_stack_->addWidget(recent_list);
  recent_stack_->addWidget(recent_empty);

  auto* recent_card_layout = new QVBoxLayout(recent_card);
  recent_card_layout->setContentsMargins(theme::kCardPadding, theme::kCardPadding,
                                         theme::kCardPadding, theme::kCardPadding);
  recent_card_layout->setSpacing(theme::kSpace);
  recent_card_layout->addLayout(recent_header);
  recent_card_layout->addWidget(recent_stack_, 1);

  auto* content = new QHBoxLayout;
  content->setSpacing(2 * theme::kSpace);
  content->addWidget(chart_card, 3);
  content->addWidget(recent_card, 2);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(theme::kPagePadding, theme::kPagePadding, theme::kPagePadding,
                             theme::kPagePadding);
  layout->setSpacing(3 * theme::kSpace);
  layout->addLayout(header);
  layout->addLayout(cards);
  layout->addLayout(content, 1);

  connect(add_button, &QPushButton::clicked, this, &DashboardWidget::addTransactionRequested);
  connect(show_all, &QPushButton::clicked, this, &DashboardWidget::showAllTransactionsRequested);
  connect(balance_button, &QPushButton::clicked, this, &DashboardWidget::editOpeningBalance);
  connect(period_, &PeriodSelector::periodChanged, this, &DashboardWidget::refresh);
  connect(&finance_, &FinanceService::transactionsChanged, this, &DashboardWidget::refresh);

  refresh();
}

void DashboardWidget::refresh() {
  const QDate today = QDate::currentDate();
  const Period period = period_->period();
  const QString month = PeriodSelector::monthPhrase(period_->year(), period_->month());
  const QLocale locale(QLocale::Russian);

  // Labels say exactly what is measured: the balance is not the month result
  const std::int64_t balance = finance_.balanceAt(today);
  balance_card_->setValue(money::format(balance),
                          balance < 0 ? StatCard::Tone::Expense : StatCard::Tone::Neutral);
  balance_card_->setCaption(
      tr("с учётом операций по %1").arg(locale.toString(today, QStringLiteral("d MMMM"))));

  income_card_->setTitle(tr("Доходы за %1").arg(month));
  income_card_->setValue(money::formatSigned(finance_.incomeForPeriod(period.from, period.to)),
                         StatCard::Tone::Income);
  income_card_->setCaption(tr("поступило за месяц"));

  expense_card_->setTitle(tr("Расходы за %1").arg(month));
  expense_card_->setValue(money::formatSigned(-finance_.expensesForPeriod(period.from, period.to)),
                          StatCard::Tone::Expense);
  expense_card_->setCaption(tr("потрачено за месяц"));

  const std::int64_t net = finance_.netForPeriod(period.from, period.to);
  net_card_->setTitle(tr("Итог за %1").arg(month));
  StatCard::Tone net_tone = StatCard::Tone::Neutral;
  if (net > 0) {
    net_tone = StatCard::Tone::Income;
  } else if (net < 0) {
    net_tone = StatCard::Tone::Expense;
  }
  net_card_->setValue(money::formatSigned(net), net_tone);
  net_card_->setCaption(tr("доходы минус расходы"));

  chart_title_->setText(tr("Расходы по категориям за %1").arg(month));
  donut_->setCaption(tr("расходы за %1").arg(month));
  std::vector<DonutSlice> slices;
  for (const CategoryTotal& total :
       analytics_.totalsByCategory(TransactionType::Expense, period.from, period.to)) {
    slices.push_back({total.name, total.amount_money, QColor(total.color)});
  }
  donut_->setSlices(slices);

  rebuildRecent();
}

void DashboardWidget::editOpeningBalance() {
  QString text = money::formatForEditing(std::abs(finance_.openingBalance()));
  if (finance_.openingBalance() < 0) text.prepend(QChar(0x2212));

  while (true) {
    bool accepted = false;
    text = QInputDialog::getText(this, tr("Начальный остаток"),
                                 tr("Сколько денег было до первой операции, ₽\n"
                                    "(отрицательное число означает долг):"),
                                 QLineEdit::Normal, text, &accepted)
               .trimmed();
    if (!accepted) return;

    // money::parse accepts positive amounts only, so the sign and zero are handled here
    const bool negative = text.startsWith(QLatin1Char('-')) || text.startsWith(QChar(0x2212));
    const QString digits = negative ? text.mid(1) : text;
    std::int64_t kopecks = 0;
    static const QRegularExpression kZero(QStringLiteral("^[0\\s]*([,.]0*)?$"));
    if (!kZero.match(digits).hasMatch()) {
      const money::ParseResult parsed = money::parse(digits);
      if (!parsed.ok()) {
        QMessageBox::warning(this, tr("Начальный остаток"), parsed.error);
        continue;
      }
      kopecks = negative ? -parsed.kopecks : parsed.kopecks;
    }
    // On failure the service reports the reason through operationFailed
    if (finance_.setOpeningBalance(kopecks)) return;
  }
}

void DashboardWidget::rebuildRecent() {
  while (recent_layout_->count() > 1) {
    QLayoutItem* item = recent_layout_->takeAt(0);
    if (QWidget* row = item->widget()) {
      row->hide();
      row->deleteLater();
    }
    delete item;
  }

  const std::vector<Transaction> recent = analytics_.recentTransactions(kRecentCount);
  for (int i = 0; i < int(recent.size()); ++i) {
    recent_layout_->insertWidget(i, createRecentRow(recent[i]));
  }
  recent_stack_->setCurrentIndex(recent.empty() ? 1 : 0);
}

QWidget* DashboardWidget::createRecentRow(const Transaction& transaction) {
  const Category* category = finance_.findCategory(transaction.category_id);
  const QString category_name = category ? category->name : tr("Без категории");
  const bool income = transaction.type == TransactionType::Income;
  const QLocale locale(QLocale::Russian);

  auto* row = new QWidget;
  auto* dot = new QLabel(row);
  if (category) dot->setPixmap(theme::dotIcon(QColor(category->color)).pixmap(12, 12));

  const QString headline =
      transaction.description.isEmpty() ? category_name : transaction.description;
  // Ignored width lets long descriptions shrink instead of pushing the amount out
  auto* title = new QLabel(headline, row);
  title->setToolTip(headline);
  title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  auto* details = theme::makeRoleLabel(
      QStringLiteral("%1 · %2").arg(category_name,
                                    locale.toString(transaction.date, QStringLiteral("d MMM"))),
      "muted", row);
  details->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

  auto* text = new QVBoxLayout;
  text->setSpacing(2);
  text->addWidget(title);
  text->addWidget(details);

  auto* amount = new QLabel(
      money::formatSigned(income ? transaction.amount_money : -transaction.amount_money), row);
  amount->setProperty("tone", income ? "income" : "expense");
  amount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

  auto* layout = new QHBoxLayout(row);
  layout->setContentsMargins(0, theme::kSpace, 0, theme::kSpace);
  layout->setSpacing(theme::kSpace * 3 / 2);
  layout->addWidget(dot);
  layout->addLayout(text, 1);
  layout->addWidget(amount);
  return row;
}
