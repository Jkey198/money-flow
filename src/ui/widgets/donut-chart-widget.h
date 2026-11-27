#pragma once

#include <cstdint>
#include <vector>

#include <QColor>
#include <QRectF>
#include <QString>
#include <QWidget>

struct DonutSlice {
  QString label;
  std::int64_t amount_money = 0;
  QColor color;
};

// Donut chart with a legend. Hovering a legend row highlights its slice.
// Receives ready-made slices: it never reads transactions itself.
class DonutChartWidget : public QWidget {
  Q_OBJECT

public:
  explicit DonutChartWidget(QWidget* parent = nullptr);

  void setSlices(std::vector<DonutSlice> slices);
  // Text under the total in the centre, e.g. "расходы за ноябрь"
  void setCaption(const QString& caption);
  void setEmptyText(const QString& text);

  int hoveredSlice() const { return hovered_; }

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

signals:
  // -1 when the pointer leaves the legend rows
  void hoveredSliceChanged(int index);

protected:
  void paintEvent(QPaintEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void leaveEvent(QEvent* event) override;

private:
  struct Geometry {
    QRectF ring;
    qreal thickness = 0;
    QRectF legend;
    qreal row_height = 0;
  };

  Geometry geometry() const;
  int legendRowAt(const QPointF& position) const;
  void setHovered(int index, const QPoint& global_position);
  qreal fractionOf(int index) const;
  QString percentText(int index) const;

  void paintRing(QPainter& painter, const Geometry& geometry) const;
  void paintCenter(QPainter& painter, const Geometry& geometry) const;
  void paintLegend(QPainter& painter, const Geometry& geometry) const;
  void paintEmpty(QPainter& painter, const Geometry& geometry) const;

  std::vector<DonutSlice> slices_;
  std::int64_t total_ = 0;
  int hovered_ = -1;
  QString caption_;
  QString empty_text_;
};
