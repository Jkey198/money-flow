#pragma once

#include <QWidget>

#include "domain/finance-types.h"

class AnalyticsService;
class DonutChartWidget;
class FinanceService;
class PeriodSelector;
class QLabel;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class TrendChartWidget;

// Month breakdown by category: donut chart plus the same numbers as a table
class AnalyticsWidget : public QWidget {
  Q_OBJECT

public:
  AnalyticsWidget(const FinanceService& finance, const AnalyticsService& analytics,
                  QWidget* parent = nullptr);

public slots:
  void refresh();

private:
  void setType(TransactionType type);

  const FinanceService& finance_;
  const AnalyticsService& analytics_;
  TransactionType type_ = TransactionType::Expense;

  PeriodSelector* period_ = nullptr;
  QPushButton* expense_button_ = nullptr;
  QPushButton* income_button_ = nullptr;
  QLabel* chart_title_ = nullptr;
  QLabel* summary_ = nullptr;
  DonutChartWidget* donut_ = nullptr;
  QStackedWidget* table_stack_ = nullptr;
  QTableWidget* table_ = nullptr;
  TrendChartWidget* trend_ = nullptr;
};
