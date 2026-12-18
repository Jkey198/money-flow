#pragma once

#include <vector>

#include <QWidget>

#include "services/analytics-service.h"

// Paired income/expense bars for a few consecutive months. Receives ready-made totals:
// it never reads transactions itself.
class TrendChartWidget : public QWidget {
  Q_OBJECT

public:
  explicit TrendChartWidget(QWidget* parent = nullptr);

  void setMonths(std::vector<MonthTotal> months);
  int hoveredMonth() const { return hovered_; }

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void leaveEvent(QEvent* event) override;

private:
  QRectF plotRect() const;
  int monthAt(const QPointF& position) const;
  std::int64_t maxValue() const;
  QString tooltipFor(int index) const;
  void setHovered(int index, const QPoint& global_position);

  std::vector<MonthTotal> months_;
  int hovered_ = -1;
};
