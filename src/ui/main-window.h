#pragma once

#include <cstdint>

#include <QMainWindow>

#include "services/analytics-service.h"

class AnalyticsWidget;
class BudgetsWidget;
class DashboardWidget;
class FinanceService;
class QButtonGroup;
class QLabel;
class QStackedWidget;
class TransactionsWidget;

// Single application window: sidebar navigation and a stack of pages.
// Pages talk to the services directly and refresh on their change signals.
class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  enum Page { DashboardPage, TransactionsPage, AnalyticsPage, BudgetsPage };

  explicit MainWindow(FinanceService& finance, QWidget* parent = nullptr);

  void setDataFilePath(const QString& path);
  // Errors stay until the next message; info fades after a few seconds
  void showStatus(const QString& message, bool is_error = false);

public slots:
  void addTransaction();
  void editTransaction(std::uint64_t id);
  void showPage(int page);
  void toggleTheme();

private:
  QWidget* createSidebar();
  void exportCsv();
  void applyTheme();

  FinanceService& finance_;
  AnalyticsService analytics_;

  QButtonGroup* navigation_ = nullptr;
  QStackedWidget* pages_ = nullptr;
  DashboardWidget* dashboard_ = nullptr;
  TransactionsWidget* transactions_ = nullptr;
  AnalyticsWidget* analytics_page_ = nullptr;
  BudgetsWidget* budgets_ = nullptr;
  QLabel* status_label_ = nullptr;
  QLabel* data_path_label_ = nullptr;
  int status_generation_ = 0;
  
};
