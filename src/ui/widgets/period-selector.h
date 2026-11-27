#pragma once

#include <QDate>
#include <QWidget>

#include "domain/period.h"

class QLabel;
class QPushButton;
class QToolButton;

// "‹ Ноябрь 2026 ›" month switcher shared by the dashboard, analytics and budgets pages
class PeriodSelector : public QWidget {
  Q_OBJECT

public:
  explicit PeriodSelector(QWidget* parent = nullptr);

  int year() const { return first_day_.year(); }
  int month() const { return first_day_.month(); }
  Period period() const { return Period::month(year(), month()); }

  void setMonth(int year, int month);

  // "ноябрь" or "ноябрь 2025" when the year differs from the current one
  static QString monthPhrase(int year, int month);
  // "Ноябрь 2026"
  static QString monthTitle(int year, int month);

signals:
  void periodChanged(int year, int month);

private:
  void shift(int months);
  void updateLabel();

  QToolButton* previous_button_ = nullptr;
  QLabel* label_ = nullptr;
  QToolButton* next_button_ = nullptr;
  QPushButton* current_button_ = nullptr;
  QDate first_day_;
};
