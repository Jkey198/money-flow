#include "ui/transactions-widget.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTableView>
#include <QVBoxLayout>

#include "domain/money.h"
#include "domain/period.h"
#include "services/filter-engine.h"
#include "services/finance-service.h"
#include "ui/theme.h"
#include "ui/transaction-table-model.h"

namespace {

enum PeriodPreset { AllTime, ThisMonth, LastMonth, Last30Days, ThisYear };
enum TypeFilter { AnyType, ExpenseOnly, IncomeOnly };

struct DateRange {
  QDate from;
  QDate to;
};

DateRange presetRange(int preset, const QDate& today) {
  switch (preset) {
    case ThisMonth: {
      const Period month = Period::monthOf(today);
      return {month.from, month.to};
    }
    case LastMonth: {
      const Period month = Period::monthOf(today.addMonths(-1));
      return {month.from, month.to};
    }
    case Last30Days:
      return {today.addDays(-29), today};
    case ThisYear:
      return {QDate(today.year(), 1, 1), QDate(today.year(), 12, 31)};
    default:
      return {};
  }
}

// 1 операция, 2 операции, 5 операций
QString operationsWord(int count) {
  const int last_two = count % 100;
  const int last = count % 10;
  if (last_two >= 11 && last_two <= 14) return QStringLiteral("операций");
  if (last == 1) return QStringLiteral("операция");
  if (last >= 2 && last <= 4) return QStringLiteral("операции");
  return QStringLiteral("операций");
}

}  // namespace

TransactionsWidget::TransactionsWidget(FinanceService& finance, QWidget* parent)
    : QWidget(parent), finance_(finance) {
  setObjectName(QStringLiteral("Page"));

  // Header
  count_label_ = theme::makeRoleLabel(QString(), "muted", this);
  auto* add_button =
      new QPushButton(QIcon(QStringLiteral(":/icons/plus.svg")), tr("Добавить операцию"), this);
  add_button->setProperty("variant", "primary");
  auto* header = new QHBoxLayout;
  header->setSpacing(2 * theme::kSpace);
  header->addWidget(theme::makeLabel(tr("Операции"), "PageTitle", this));
  header->addWidget(count_label_, 0, Qt::AlignBottom);
  header->addStretch();
  header->addWidget(add_button);

  // Filters
  search_edit_ = new QLineEdit(this);
  search_edit_->setPlaceholderText(tr("Поиск по описанию и категории"));
  search_edit_->setClearButtonEnabled(true);
  search_edit_->setAccessibleName(tr("Поиск"));

  type_filter_ = new QComboBox(this);
  type_filter_->addItems({tr("Все типы"), tr("Только расходы"), tr("Только доходы")});
  type_filter_->setAccessibleName(tr("Тип операции"));

  category_filter_ = new QComboBox(this);
  category_filter_->setMinimumWidth(190);
  category_filter_->setAccessibleName(tr("Категория"));
  reloadCategoryFilter();

  period_filter_ = new QComboBox(this);
  period_filter_->addItems({tr("За всё время"), tr("Этот месяц"), tr("Прошлый месяц"),
                            tr("Последние 30 дней"), tr("Этот год")});
  period_filter_->setAccessibleName(tr("Период"));

  reset_button_ = new QPushButton(tr("Сбросить"), this);
  reset_button_->setProperty("variant", "ghost");

  auto* filters = new QHBoxLayout;
  filters->setSpacing(theme::kSpace);
  filters->addWidget(search_edit_, 1);
  filters->addWidget(type_filter_);
  filters->addWidget(category_filter_);
  filters->addWidget(period_filter_);
  filters->addWidget(reset_button_);

  // Table and empty state
  model_ = new TransactionTableModel(finance_, this);
  table_ = new QTableView(this);
  table_->setModel(model_);
  table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_->setSelectionMode(QAbstractItemView::SingleSelection);
  table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table_->setShowGrid(false);
  table_->setWordWrap(false);
  table_->setTextElideMode(Qt::ElideRight);
  table_->setMouseTracking(true);
  table_->setContextMenuPolicy(Qt::CustomContextMenu);
  table_->verticalHeader()->hide();
  table_->verticalHeader()->setDefaultSectionSize(40);
  QHeaderView* columns = table_->horizontalHeader();
  columns->setSectionsClickable(true);
  columns->setSortIndicatorShown(true);
  columns->setHighlightSections(false);
  columns->setSectionResizeMode(TransactionTableModel::DateColumn, QHeaderView::Fixed);
  columns->resizeSection(TransactionTableModel::DateColumn, 112);
  columns->setSectionResizeMode(TransactionTableModel::CategoryColumn, QHeaderView::Interactive);
  columns->resizeSection(TransactionTableModel::CategoryColumn, 210);
  columns->setSectionResizeMode(TransactionTableModel::DescriptionColumn, QHeaderView::Stretch);
  columns->setSectionResizeMode(TransactionTableModel::TypeColumn, QHeaderView::Fixed);
  columns->resizeSection(TransactionTableModel::TypeColumn, 96);
  columns->setSectionResizeMode(TransactionTableModel::AmountColumn, QHeaderView::Fixed);
  columns->resizeSection(TransactionTableModel::AmountColumn, 170);
  columns->setToolTip(tr("Щёлкните по «Дата» или «Сумма», чтобы отсортировать"));

  QFrame* empty_card = theme::makeCard(this);
  empty_title_ = theme::makeLabel(QString(), "EmptyTitle", empty_card);
  empty_text_ = theme::makeRoleLabel(QString(), "muted", empty_card);
  empty_text_->setWordWrap(true);
  empty_text_->setAlignment(Qt::AlignCenter);
  empty_action_ = new QPushButton(empty_card);
  empty_action_->setProperty("variant", "primary");
  auto* empty_layout = new QVBoxLayout(empty_card);
  empty_layout->setContentsMargins(5 * theme::kSpace, 5 * theme::kSpace, 5 * theme::kSpace,
                                   5 * theme::kSpace);
  empty_layout->setSpacing(theme::kSpace);
  empty_layout->addStretch();
  empty_layout->addWidget(empty_title_, 0, Qt::AlignHCenter);
  empty_layout->addWidget(empty_text_);
  empty_layout->addSpacing(theme::kSpace);
  empty_layout->addWidget(empty_action_, 0, Qt::AlignHCenter);
  empty_layout->addStretch();

  stack_ = new QStackedWidget(this);
  stack_->addWidget(table_);
  stack_->addWidget(empty_card);

  // Row actions
  edit_button_ = new QPushButton(tr("Изменить"), this);
  remove_button_ = new QPushButton(tr("Удалить"), this);
  remove_button_->setProperty("variant", "danger");
  auto* actions = new QHBoxLayout;
  actions->setSpacing(theme::kSpace);
  actions->addWidget(theme::makeRoleLabel(
      tr("Двойной щелчок или Enter — изменить, Delete — удалить"), "muted", this));
  actions->addStretch();
  actions->addWidget(edit_button_);
  actions->addWidget(remove_button_);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(theme::kPagePadding, theme::kPagePadding, theme::kPagePadding,
                             theme::kPagePadding);
  layout->setSpacing(2 * theme::kSpace);
  layout->addLayout(header);
  layout->addLayout(filters);
  layout->addWidget(stack_, 1);
  layout->addLayout(actions);

  // Wiring
  connect(add_button, &QPushButton::clicked, this, &TransactionsWidget::addTransactionRequested);
  connect(search_edit_, &QLineEdit::textChanged, this, &TransactionsWidget::readControls);
  for (QComboBox* combo : {type_filter_, category_filter_, period_filter_}) {
    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &TransactionsWidget::readControls);
  }
  connect(reset_button_, &QPushButton::clicked, this, &TransactionsWidget::resetFilters);
  connect(columns, &QHeaderView::sectionClicked, this, &TransactionsWidget::sortByColumn);
  connect(table_, &QTableView::doubleClicked, this, &TransactionsWidget::editSelected);
  connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
          &TransactionsWidget::updateActions);
  connect(table_, &QTableView::customContextMenuRequested, this, [this](const QPoint& position) {
    if (!table_->indexAt(position).isValid()) return;
    QMenu menu(this);
    menu.addAction(tr("Изменить"), this, &TransactionsWidget::editSelected);
    menu.addAction(tr("Удалить"), this, &TransactionsWidget::removeSelected);
    menu.exec(table_->viewport()->mapToGlobal(position));
  });
  connect(edit_button_, &QPushButton::clicked, this, &TransactionsWidget::editSelected);
  connect(remove_button_, &QPushButton::clicked, this, &TransactionsWidget::removeSelected);
  connect(empty_action_, &QPushButton::clicked, this, [this] {
    if (criteria_.isFiltering()) {
      resetFilters();
    } else {
      emit addTransactionRequested();
    }
  });
  for (const QKeySequence& key :
       {QKeySequence(QKeySequence::Delete), QKeySequence(Qt::Key_Backspace)}) {
    auto* shortcut = new QShortcut(key, table_, nullptr, nullptr, Qt::WidgetShortcut);
    connect(shortcut, &QShortcut::activated, this, &TransactionsWidget::removeSelected);
  }
  for (const QKeySequence& key : {QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)}) {
    auto* shortcut = new QShortcut(key, table_, nullptr, nullptr, Qt::WidgetShortcut);
    connect(shortcut, &QShortcut::activated, this, &TransactionsWidget::editSelected);
  }
  connect(&finance_, &FinanceService::transactionsChanged, this, &TransactionsWidget::refresh);

  refresh();
}

void TransactionsWidget::refresh() {
  const std::optional<std::uint64_t> selected = selectedId();
  const std::vector<Transaction> rows =
      FilterEngine::apply(finance_.transactions(), finance_.categories(), criteria_);
  model_->setTransactions(rows);

  // Keep the selection across refreshes so edits do not lose the user's place
  if (selected) {
    for (int row = 0; row < model_->rowCount(); ++row) {
      if (model_->transactionAt(row)->id == *selected) {
        table_->selectRow(row);
        break;
      }
    }
  }

  const int total = int(finance_.transactions().size());
  const int shown = int(rows.size());
  count_label_->setText(criteria_.isFiltering()
                            ? tr("Найдено %1 из %2").arg(shown).arg(total)
                            : tr("Всего %1 %2").arg(total).arg(operationsWord(total)));

  if (rows.empty()) {
    if (total == 0) {
      empty_title_->setText(tr("Операций пока нет"));
      empty_text_->setText(
          tr("Добавьте первый доход или расход — баланс и аналитика "
             "пересчитаются автоматически."));
      empty_action_->setText(tr("Добавить операцию"));
    } else {
      empty_title_->setText(tr("Ничего не найдено"));
      empty_text_->setText(
          tr("Под текущие условия не подходит ни одна операция. "
             "Измените поиск или сбросьте фильтры."));
      empty_action_->setText(tr("Сбросить фильтры"));
    }
  }
  stack_->setCurrentIndex(rows.empty() ? 1 : 0);
  reset_button_->setEnabled(criteria_.isFiltering() || criteria_.sort_field != SortField::Date ||
                            criteria_.sort_order != SortOrder::Descending);
  updateSortIndicator();
  updateActions();
}

void TransactionsWidget::readControls() {
  if (syncing_) return;

  criteria_.search = search_edit_->text();
  switch (type_filter_->currentIndex()) {
    case ExpenseOnly:
      criteria_.type = TransactionType::Expense;
      break;
    case IncomeOnly:
      criteria_.type = TransactionType::Income;
      break;
    default:
      criteria_.type.reset();
      break;
  }
  const std::uint64_t category_id = category_filter_->currentData().toULongLong();
  criteria_.category_id =
      category_id == 0 ? std::nullopt : std::optional<std::uint64_t>(category_id);

  const DateRange range = presetRange(period_filter_->currentIndex(), QDate::currentDate());
  criteria_.from = range.from;
  criteria_.to = range.to;
  refresh();
}

void TransactionsWidget::reloadCategoryFilter() {
  category_filter_->clear();
  category_filter_->addItem(tr("Все категории"), QVariant::fromValue<qulonglong>(0));
  for (const TransactionType type : {TransactionType::Expense, TransactionType::Income}) {
    for (const Category& category : finance_.categoriesOfType(type)) {
      category_filter_->addItem(theme::dotIcon(QColor(category.color)), category.name,
                                QVariant::fromValue<qulonglong>(category.id));
    }
  }
}

void TransactionsWidget::resetFilters() {
  criteria_ = FilterCriteria{};
  syncing_ = true;
  search_edit_->clear();
  type_filter_->setCurrentIndex(AnyType);
  category_filter_->setCurrentIndex(0);
  period_filter_->setCurrentIndex(AllTime);
  syncing_ = false;
  refresh();
}

void TransactionsWidget::sortByColumn(int column) {
  SortField field;
  if (column == TransactionTableModel::DateColumn) {
    field = SortField::Date;
  } else if (column == TransactionTableModel::AmountColumn) {
    field = SortField::Amount;
  } else {
    updateSortIndicator();
    return;
  }

  if (criteria_.sort_field == field) {
    criteria_.sort_order =
        criteria_.sort_order == SortOrder::Ascending ? SortOrder::Descending : SortOrder::Ascending;
  } else {
    criteria_.sort_field = field;
    criteria_.sort_order = SortOrder::Descending;
  }
  refresh();
}

void TransactionsWidget::updateSortIndicator() {
  const int column = criteria_.sort_field == SortField::Amount ? TransactionTableModel::AmountColumn
                                                               : TransactionTableModel::DateColumn;
  table_->horizontalHeader()->setSortIndicator(column, criteria_.sort_order == SortOrder::Ascending
                                                           ? Qt::AscendingOrder
                                                           : Qt::DescendingOrder);
}

void TransactionsWidget::updateActions() {
  const bool has_selection = selectedId().has_value();
  edit_button_->setEnabled(has_selection);
  remove_button_->setEnabled(has_selection);
}

std::optional<std::uint64_t> TransactionsWidget::selectedId() const {
  if (table_ == nullptr || table_->selectionModel() == nullptr) return std::nullopt;
  const QModelIndexList rows = table_->selectionModel()->selectedRows();
  if (rows.isEmpty()) return std::nullopt;
  const Transaction* transaction = model_->transactionAt(rows.first().row());
  return transaction ? std::optional<std::uint64_t>(transaction->id) : std::nullopt;
}

void TransactionsWidget::editSelected() {
  if (const auto id = selectedId()) emit editTransactionRequested(*id);
}

void TransactionsWidget::removeSelected() {
  const auto id = selectedId();
  if (!id) return;
  const Transaction* transaction = finance_.findTransaction(*id);
  if (transaction == nullptr) return;

  const bool income = transaction->type == TransactionType::Income;
  const QString amount =
      money::formatSigned(income ? transaction->amount_money : -transaction->amount_money);
  const QString date = transaction->date.toString(QStringLiteral("dd.MM.yyyy"));
  // Single multi-arg call: a "%1" typed into the description is never re-substituted
  const QString subject =
      transaction->description.isEmpty()
          ? tr("операцию на %1 от %2").arg(amount, date)
          : tr("операцию «%1» на %2 от %3").arg(transaction->description, amount, date);

  const auto answer =
      QMessageBox::question(this, tr("Удалить операцию"),
                            tr("Удалить %1?\nБаланс и аналитика будут пересчитаны.").arg(subject),
                            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
  if (answer == QMessageBox::Yes) finance_.removeTransaction(*id);
}
