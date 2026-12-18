#pragma once

#include <QWidget>

#include "domain/budget.h"

class AnalyticsService;
class FinanceService;
class PeriodSelector;
class QLabel;
class QStackedWidget;
class QVBoxLayout;
struct BudgetProgress;

// Monthly limits per expense category with progress computed from operations
class BudgetsWidget : public QWidget {
  Q_OBJECT

public:
  BudgetsWidget(FinanceService& finance, const AnalyticsService& analytics,
                QWidget* parent = nullptr);

public slots:
  void refresh();
  void addBudget();
  void copyFromPreviousMonth();

private:
  void editBudget(const Budget& budget);
  void removeBudget(const Budget& budget);
  QWidget* createRow(const BudgetProgress& progress);

  FinanceService& finance_;
  const AnalyticsService& analytics_;

  PeriodSelector* period_ = nullptr;
  QLabel* summary_ = nullptr;
  QStackedWidget* stack_ = nullptr;
  QVBoxLayout* rows_layout_ = nullptr;
};
