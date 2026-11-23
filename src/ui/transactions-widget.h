#pragma once

#include <cstdint>
#include <optional>

#include <QWidget>

#include "services/filter-criteria.h"

class FinanceService;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTableView;
class TransactionTableModel;

// Operations page: search, filters, sortable table, edit and delete.
// FilterCriteria is the single filter state; the filter controls write into it.
class TransactionsWidget : public QWidget {
  Q_OBJECT

public:
  explicit TransactionsWidget(FinanceService& finance, QWidget* parent = nullptr);

public slots:
  void refresh();

signals:
  void addTransactionRequested();
  void editTransactionRequested(std::uint64_t id);

private:
  void readControls();
  void reloadCategoryFilter();
  void resetFilters();
  void sortByColumn(int column);
  void updateSortIndicator();
  void updateActions();
  void editSelected();
  void removeSelected();
  std::optional<std::uint64_t> selectedId() const;

  FinanceService& finance_;
  FilterCriteria criteria_;
  // Set while resetFilters() moves the controls, so each change is not re-read
  bool syncing_ = false;

  QLabel* count_label_ = nullptr;
  QLineEdit* search_edit_ = nullptr;
  QComboBox* type_filter_ = nullptr;
  QComboBox* category_filter_ = nullptr;
  QComboBox* period_filter_ = nullptr;
  QPushButton* reset_button_ = nullptr;
  QStackedWidget* stack_ = nullptr;
  TransactionTableModel* model_ = nullptr;
  QTableView* table_ = nullptr;
  QLabel* empty_title_ = nullptr;
  QLabel* empty_text_ = nullptr;
  QPushButton* empty_action_ = nullptr;
  QPushButton* edit_button_ = nullptr;
  QPushButton* remove_button_ = nullptr;
};
