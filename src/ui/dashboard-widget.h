#pragma once

#include <cstdint>

#include <QWidget>

class AnalyticsService;
class DonutChartWidget;
class FinanceService;
class PeriodSelector;
class QLabel;
class QStackedWidget;
class QVBoxLayout;
class StatCard;
struct Transaction;

// Overview: balance, month totals, expenses by category and the latest operations
class DashboardWidget : public QWidget {
  Q_OBJECT

public:
  DashboardWidget(FinanceService& finance, const AnalyticsService& analytics,
                  QWidget* parent = nullptr);

public slots:
  void refresh();

signals:
  void addTransactionRequested();
  void showAllTransactionsRequested();

private:
  void rebuildRecent();
  void editOpeningBalance();
  QWidget* createRecentRow(const Transaction& transaction);

  FinanceService& finance_;
  const AnalyticsService& analytics_;

  PeriodSelector* period_ = nullptr;
  StatCard* balance_card_ = nullptr;
  StatCard* income_card_ = nullptr;
  StatCard* expense_card_ = nullptr;
  StatCard* net_card_ = nullptr;
  QLabel* chart_title_ = nullptr;
  DonutChartWidget* donut_ = nullptr;
  QStackedWidget* recent_stack_ = nullptr;
  QVBoxLayout* recent_layout_ = nullptr;
};
