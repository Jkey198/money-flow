#include "ui/analytics-widget.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include "domain/money.h"
#include "services/analytics-service.h"
#include "services/finance-service.h"
#include "ui/theme.h"
#include "ui/widgets/donut-chart-widget.h"
#include "ui/widgets/period-selector.h"
#include "ui/widgets/trend-chart-widget.h"

namespace {

constexpr int kTrendMonths = 6;

enum Column { CategoryColumn, AmountColumn, ShareColumn, ColumnCount };

QPushButton* makeSegment(const QString& text, const char* segment, QWidget* parent) {
  auto* button = new QPushButton(text, parent);
  button->setObjectName(QStringLiteral("SegmentButton"));
  button->setProperty("segment", QLatin1String(segment));
  button->setCheckable(true);
  button->setMinimumWidth(120);
  return button;
}

}  // namespace

AnalyticsWidget::AnalyticsWidget(const FinanceService& finance, const AnalyticsService& analytics,
                                 QWidget* parent)
    : QWidget(parent), finance_(finance), analytics_(analytics) {
  setObjectName(QStringLiteral("Page"));

  expense_button_ = makeSegment(tr("− Расходы"), "expense", this);
  income_button_ = makeSegment(tr("+ Доходы"), "income", this);
  expense_button_->setChecked(true);
  auto* type_group = new QButtonGroup(this);
  type_group->addButton(expense_button_);
  type_group->addButton(income_button_);
  type_group->setExclusive(true);

  period_ = new PeriodSelector(this);

  auto* header = new QHBoxLayout;
  header->setSpacing(theme::kSpace);
  header->addWidget(theme::makeLabel(tr("Аналитика"), "PageTitle", this));
  header->addStretch();
  header->addWidget(expense_button_);
  header->addWidget(income_button_);
  header->addSpacing(2 * theme::kSpace);
  header->addWidget(period_);

  // Chart card
  QFrame* chart_card = theme::makeCard(this);
  chart_title_ = theme::makeLabel(QString(), "CardTitle", chart_card);
  summary_ = theme::makeRoleLabel(QString(), "secondary", chart_card);
  summary_->setWordWrap(true);
  donut_ = new DonutChartWidget(chart_card);
  auto* chart_layout = new QVBoxLayout(chart_card);
  chart_layout->setContentsMargins(theme::kCardPadding, theme::kCardPadding, theme::kCardPadding,
                                   theme::kCardPadding);
  chart_layout->setSpacing(theme::kSpace);
  chart_layout->addWidget(chart_title_);
  chart_layout->addWidget(summary_);
  chart_layout->addWidget(donut_, 1);

  // Table card: the accessible, exact view of the same numbers
  QFrame* table_card = theme::makeCard(this);
  table_ = new QTableWidget(0, ColumnCount, table_card);
  table_->setHorizontalHeaderLabels({tr("Категория"), tr("Сумма"), tr("Доля")});
  table_->horizontalHeader()->setSectionResizeMode(CategoryColumn, QHeaderView::Stretch);
  table_->horizontalHeader()->setSectionResizeMode(AmountColumn, QHeaderView::ResizeToContents);
  table_->horizontalHeader()->setSectionResizeMode(ShareColumn, QHeaderView::ResizeToContents);
  table_->horizontalHeader()->setHighlightSections(false);
  // Headers line up with their values: names to the left, numbers to the right
  table_->horizontalHeaderItem(CategoryColumn)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  table_->horizontalHeaderItem(AmountColumn)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
  table_->horizontalHeaderItem(ShareColumn)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
  table_->verticalHeader()->hide();
  table_->verticalHeader()->setDefaultSectionSize(36);
  table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table_->setSelectionMode(QAbstractItemView::NoSelection);
  table_->setFocusPolicy(Qt::NoFocus);
  table_->setShowGrid(false);

  auto* table_empty =
      theme::makeRoleLabel(tr("За выбранный месяц операций нет"), "muted", table_card);
  table_empty->setAlignment(Qt::AlignCenter);
  table_stack_ = new QStackedWidget(table_card);
  table_stack_->addWidget(table_);
  table_stack_->addWidget(table_empty);

  auto* table_layout = new QVBoxLayout(table_card);
  table_layout->setContentsMargins(theme::kCardPadding, theme::kCardPadding, theme::kCardPadding,
                                   theme::kCardPadding);
  table_layout->setSpacing(theme::kSpace);
  table_layout->addWidget(theme::makeLabel(tr("По категориям"), "CardTitle", table_card));
  table_layout->addWidget(table_stack_, 1);

  auto* content = new QHBoxLayout;
  content->setSpacing(2 * theme::kSpace);
  content->addWidget(chart_card, 3);
  content->addWidget(table_card, 2);

  // Trend card: the last months up to the selected one, independent of the type switch
  QFrame* trend_card = theme::makeCard(this);
  trend_ = new TrendChartWidget(trend_card);
  auto* trend_layout = new QVBoxLayout(trend_card);
  trend_layout->setContentsMargins(theme::kCardPadding, theme::kCardPadding, theme::kCardPadding,
                                   theme::kCardPadding);
  trend_layout->setSpacing(theme::kSpace);
  trend_layout->addWidget(
      theme::makeLabel(tr("Динамика за %1 месяцев").arg(kTrendMonths), "CardTitle", trend_card));
  trend_layout->addWidget(trend_);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(theme::kPagePadding, theme::kPagePadding, theme::kPagePadding,
                             theme::kPagePadding);
  layout->setSpacing(3 * theme::kSpace);
  layout->addLayout(header);
  layout->addLayout(content, 1);
  layout->addWidget(trend_card);

  connect(expense_button_, &QPushButton::clicked, this,
          [this] { setType(TransactionType::Expense); });
  connect(income_button_, &QPushButton::clicked, this,
          [this] { setType(TransactionType::Income); });
  connect(period_, &PeriodSelector::periodChanged, this, &AnalyticsWidget::refresh);
  connect(&finance_, &FinanceService::transactionsChanged, this, &AnalyticsWidget::refresh);

  refresh();
}

void AnalyticsWidget::setType(TransactionType type) {
  if (type == type_) return;
  type_ = type;
  refresh();
}

void AnalyticsWidget::refresh() {
  const Period period = period_->period();
  const bool expenses = type_ == TransactionType::Expense;
  const QString month = PeriodSelector::monthPhrase(period_->year(), period_->month());
  const std::vector<CategoryTotal> totals =
      analytics_.totalsByCategory(type_, period.from, period.to);

  chart_title_->setText(expenses ? tr("Расходы за %1").arg(month) : tr("Доходы за %1").arg(month));
  donut_->setCaption(expenses ? tr("расходы за %1").arg(month) : tr("доходы за %1").arg(month));
  donut_->setEmptyText(expenses ? tr("Пока нет расходов") : tr("Пока нет доходов"));

  std::vector<DonutSlice> slices;
  std::int64_t total = 0;
  for (const CategoryTotal& item : totals) {
    slices.push_back({item.name, item.amount_money, QColor(item.color)});
    total = money::saturatingAdd(total, item.amount_money);
  }
  donut_->setSlices(slices);

  const QLocale locale(QLocale::Russian);
  if (totals.empty()) {
    summary_->setText(tr("Добавьте операции, и здесь появится распределение по категориям."));
  } else {
    const qreal top_share = 100.0 * qreal(totals.front().amount_money) / qreal(total);
    summary_->setText(
        tr("Всего %1. Больше всего — «%2»: %3 %")
            .arg(money::format(total), totals.front().name, locale.toString(top_share, 'f', 1)));
  }

  trend_->setMonths(analytics_.monthlyTotals(period.from, kTrendMonths));

  table_->setRowCount(int(totals.size()));
  for (int row = 0; row < int(totals.size()); ++row) {
    const CategoryTotal& item = totals[row];
    auto* name = new QTableWidgetItem(theme::dotIcon(QColor(item.color)), item.name);
    name->setToolTip(item.name);
    auto* amount = new QTableWidgetItem(money::format(item.amount_money));
    amount->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    const qreal share = 100.0 * qreal(item.amount_money) / qreal(total);
    auto* share_item = new QTableWidgetItem(locale.toString(share, 'f', 1) + QStringLiteral(" %"));
    share_item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    share_item->setForeground(theme::color("text-secondary"));
    table_->setItem(row, CategoryColumn, name);
    table_->setItem(row, AmountColumn, amount);
    table_->setItem(row, ShareColumn, share_item);
  }
  table_stack_->setCurrentIndex(totals.empty() ? 1 : 0);
}
