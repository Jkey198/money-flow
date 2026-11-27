#include "ui/widgets/donut-chart-widget.h"

#include <algorithm>
#include <cmath>

#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>
#include <QToolTip>

#include "domain/money.h"
#include "ui/theme.h"

namespace {

constexpr qreal kPi = 3.14159265358979323846;
constexpr qreal kHoverGrowth = 6.0;
// Surface-colored gap between neighbouring segments, in pixels along the ring
constexpr qreal kSegmentGap = 2.0;
constexpr qreal kMinSpanDegrees = 1.0;
constexpr qreal kLegendRowHeight = 28.0;
constexpr qreal kLegendMaxWidth = 280.0;

QFont fontWithSize(const QFont& base, qreal pixel_size, int weight) {
  QFont font = base;
  font.setPixelSize(int(std::round(pixel_size)));
  font.setWeight(weight);
  return font;
}

}  // namespace

DonutChartWidget::DonutChartWidget(QWidget* parent)
    : QWidget(parent), empty_text_(tr("Пока нет расходов")) {
  setMouseTracking(true);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setAccessibleName(tr("Кольцевая диаграмма по категориям"));
}

void DonutChartWidget::setSlices(std::vector<DonutSlice> slices) {
  slices_ = std::move(slices);
  total_ = 0;
  for (const DonutSlice& slice : slices_) {
    total_ = money::saturatingAdd(total_, slice.amount_money);
  }

  QStringList description;
  for (int i = 0; i < int(slices_.size()); ++i) {
    description << QStringLiteral("%1: %2 (%3)")
                       .arg(slices_[i].label, money::format(slices_[i].amount_money),
                            percentText(i));
  }
  setAccessibleDescription(description.join(QStringLiteral("; ")));

  if (hovered_ >= int(slices_.size())) hovered_ = -1;
  update();
}

void DonutChartWidget::setCaption(const QString& caption) {
  caption_ = caption;
  update();
}

void DonutChartWidget::setEmptyText(const QString& text) {
  empty_text_ = text;
  update();
}

QSize DonutChartWidget::sizeHint() const {
  return {520, 280};
}

QSize DonutChartWidget::minimumSizeHint() const {
  return {240, 200};
}

DonutChartWidget::Geometry DonutChartWidget::geometry() const {
  Geometry result;
  const QRectF area =
      QRectF(rect()).adjusted(theme::kSpace, theme::kSpace, -theme::kSpace, -theme::kSpace);
  const bool has_legend = slices_.size() > 0 && total_ > 0;
  const bool legend_on_right = area.width() >= area.height() * 1.6;
  result.row_height = kLegendRowHeight;
  // Whole rows only, so the legend never ends with a half-drawn row
  const auto legend_height_for = [&](qreal available) {
    const qreal rows = std::min<qreal>(std::floor(available / result.row_height), slices_.size());
    return rows * result.row_height;
  };

  QRectF ring_area = area;
  if (has_legend && legend_on_right) {
    const qreal legend_width = std::min(kLegendMaxWidth, area.width() * 0.48);
    const qreal legend_height = legend_height_for(area.height());
    result.legend = QRectF(area.right() - legend_width, area.center().y() - legend_height / 2,
                           legend_width, legend_height);
    ring_area.setRight(result.legend.left() - 3 * theme::kSpace);
  } else if (has_legend) {
    const qreal legend_height = legend_height_for(area.height() * 0.45);
    result.legend = QRectF(area.left(), area.bottom() - legend_height, area.width(), legend_height);
    ring_area.setBottom(result.legend.top() - 2 * theme::kSpace);
  }

  const qreal diameter = std::max<qreal>(0, std::min(ring_area.width(), ring_area.height()));
  result.ring = QRectF(0, 0, diameter, diameter);
  result.ring.moveCenter(ring_area.center());
  result.thickness = std::max<qreal>(14.0, diameter * 0.15);
  return result;
}

qreal DonutChartWidget::fractionOf(int index) const {
  if (total_ <= 0 || index < 0 || index >= int(slices_.size())) return 0.0;
  return qreal(slices_[index].amount_money) / qreal(total_);
}

QString DonutChartWidget::percentText(int index) const {
  const qreal percent = fractionOf(index) * 100.0;
  const QLocale locale(QLocale::Russian);
  if (percent > 0 && percent < 0.1) {
    return QStringLiteral("<0,1") + QChar(0x00A0) + QLatin1Char('%');
  }
  return locale.toString(percent, 'f', 1) + QChar(0x00A0) + QLatin1Char('%');
}

void DonutChartWidget::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  const Geometry layout = geometry();
  if (layout.ring.width() < 2 * layout.thickness) return;

  if (total_ <= 0) {
    paintEmpty(painter, layout);
    return;
  }
  paintRing(painter, layout);
  paintCenter(painter, layout);
  paintLegend(painter, layout);
}

void DonutChartWidget::paintRing(QPainter& painter, const Geometry& layout) const {
  // Inset leaves room for the hovered segment to grow outwards
  const qreal inset = layout.thickness / 2 + kHoverGrowth / 2;
  const QRectF arc_rect = layout.ring.adjusted(inset, inset, -inset, -inset);
  const qreal mid_radius = arc_rect.width() / 2;
  const qreal gap_degrees =
      slices_.size() > 1 ? (kSegmentGap / std::max<qreal>(mid_radius, 1.0)) * 180.0 / kPi : 0.0;

  // Qt angles run counter-clockwise from 3 o'clock; slices go clockwise from 12 o'clock
  qreal start = 90.0;
  for (int i = 0; i < int(slices_.size()); ++i) {
    const qreal sweep = fractionOf(i) * 360.0;
    const qreal visible = std::max(kMinSpanDegrees, sweep - gap_degrees);
    QColor color = slices_[i].color;
    if (hovered_ != -1 && hovered_ != i) color.setAlphaF(0.4);
    const qreal width = layout.thickness + (hovered_ == i ? kHoverGrowth : 0.0);
    painter.setPen(QPen(color, width, Qt::SolidLine, Qt::FlatCap));
    painter.drawArc(arc_rect, int(std::round((start - gap_degrees / 2) * 16)),
                    int(std::round(-visible * 16)));
    start -= sweep;
  }
}

void DonutChartWidget::paintCenter(QPainter& painter, const Geometry& layout) const {
  const qreal inner_diameter = layout.ring.width() - 2 * layout.thickness - kHoverGrowth;
  const qreal text_width = inner_diameter * 0.82;
  QRectF box(0, 0, text_width, inner_diameter * 0.6);
  box.moveCenter(layout.ring.center());

  const bool hovering = hovered_ >= 0;
  const QString headline =
      hovering ? money::format(slices_[hovered_].amount_money) : money::format(total_);
  const QString first_line = hovering ? slices_[hovered_].label : QString();
  const QString last_line = hovering ? percentText(hovered_) : caption_;

  const QFont value_font =
      fontWithSize(font(), std::max<qreal>(14.0, inner_diameter * 0.12), QFont::DemiBold);
  const QFont small_font = fontWithSize(font(), 12, QFont::Normal);
  const QFontMetricsF value_metrics(value_font);
  const QFontMetricsF small_metrics(small_font);

  const qreal value_height = value_metrics.height();
  const qreal small_height = small_metrics.height();
  const qreal block = value_height + small_height * (first_line.isEmpty() ? 1 : 2) + 4;
  qreal y = box.center().y() - block / 2;

  painter.setPen(theme::color("text-secondary"));
  painter.setFont(small_font);
  if (!first_line.isEmpty()) {
    const QString elided = small_metrics.elidedText(first_line, Qt::ElideRight, text_width);
    painter.drawText(QRectF(box.left(), y, text_width, small_height), Qt::AlignCenter, elided);
    y += small_height + 2;
  }

  painter.setPen(theme::color("text-primary"));
  painter.setFont(value_font);
  painter.drawText(QRectF(box.left() - 20, y, text_width + 40, value_height), Qt::AlignCenter,
                   value_metrics.elidedText(headline, Qt::ElideRight, text_width + 40));
  y += value_height + 2;

  painter.setPen(theme::color("text-muted"));
  painter.setFont(small_font);
  painter.drawText(QRectF(box.left(), y, text_width, small_height), Qt::AlignCenter,
                   small_metrics.elidedText(last_line, Qt::ElideRight, text_width));
}

void DonutChartWidget::paintLegend(QPainter& painter, const Geometry& layout) const {
  if (layout.legend.isEmpty()) return;

  const QFont label_font = fontWithSize(font(), 13, QFont::Normal);
  const QFont value_font = fontWithSize(font(), 13, QFont::DemiBold);
  const QFontMetricsF label_metrics(label_font);
  const QFontMetricsF value_metrics(value_font);
  const qreal percent_width = label_metrics.horizontalAdvance(QStringLiteral("100,0 %")) + 4;
  const int visible_rows = int(layout.legend.height() / layout.row_height);

  for (int i = 0; i < int(slices_.size()) && i < visible_rows; ++i) {
    const QRectF row(layout.legend.left(), layout.legend.top() + i * layout.row_height,
                     layout.legend.width(), layout.row_height);
    if (i == hovered_) {
      QPainterPath highlight;
      highlight.addRoundedRect(row, 6, 6);
      painter.fillPath(highlight, theme::color("surface-hover"));
    }

    const QRectF dot(row.left() + 8, row.center().y() - 5, 10, 10);
    QPainterPath dot_path;
    dot_path.addRoundedRect(dot, 3, 3);
    painter.fillPath(dot_path, slices_[i].color);

    const QString amount = money::format(slices_[i].amount_money);
    const qreal amount_width = value_metrics.horizontalAdvance(amount);
    const QRectF percent_rect(row.right() - 8 - percent_width, row.top(), percent_width,
                              row.height());
    const QRectF amount_rect(percent_rect.left() - 8 - amount_width, row.top(), amount_width,
                             row.height());
    const QRectF label_rect(dot.right() + 8, row.top(), amount_rect.left() - dot.right() - 16,
                            row.height());

    // Long names are elided here; the tooltip shows them in full
    painter.setFont(label_font);
    painter.setPen(theme::color("text-primary"));
    painter.drawText(
        label_rect, Qt::AlignVCenter | Qt::AlignLeft,
        label_metrics.elidedText(slices_[i].label, Qt::ElideRight, label_rect.width()));
    painter.setFont(value_font);
    painter.drawText(amount_rect, Qt::AlignVCenter | Qt::AlignRight, amount);
    painter.setFont(label_font);
    painter.setPen(theme::color("text-muted"));
    painter.drawText(percent_rect, Qt::AlignVCenter | Qt::AlignRight, percentText(i));
  }
}

void DonutChartWidget::paintEmpty(QPainter& painter, const Geometry& layout) const {
  const qreal inset = layout.thickness / 2 + kHoverGrowth / 2;
  painter.setPen(QPen(theme::color("border"), layout.thickness, Qt::SolidLine, Qt::FlatCap));
  painter.drawEllipse(layout.ring.adjusted(inset, inset, -inset, -inset));

  painter.setPen(theme::color("text-muted"));
  painter.setFont(fontWithSize(font(), 13, QFont::Normal));
  painter.drawText(layout.ring, Qt::AlignCenter | Qt::TextWordWrap, empty_text_);
}

// Only legend rows react to the pointer; the ring itself stays static
int DonutChartWidget::legendRowAt(const QPointF& position) const {
  if (total_ <= 0) return -1;
  const Geometry layout = geometry();
  if (!layout.legend.contains(position)) return -1;

  // Rows that did not fit are not drawn, so they must not be hoverable either
  const int visible_rows = int(layout.legend.height() / layout.row_height);
  const int row = int((position.y() - layout.legend.top()) / layout.row_height);
  return row >= 0 && row < std::min(int(slices_.size()), visible_rows) ? row : -1;
}

void DonutChartWidget::setHovered(int index, const QPoint& global_position) {
  if (index == hovered_) return;
  hovered_ = index;
  update();
  emit hoveredSliceChanged(index);

  if (index < 0) {
    QToolTip::hideText();
    return;
  }
  const DonutSlice& slice = slices_[index];
  QToolTip::showText(
      global_position,
      QStringLiteral("<b>%1</b><br>%2 · %3")
          .arg(slice.label.toHtmlEscaped(), money::format(slice.amount_money), percentText(index)),
      this);
}

void DonutChartWidget::mouseMoveEvent(QMouseEvent* event) {
  setHovered(legendRowAt(event->pos()), event->globalPos());
  QWidget::mouseMoveEvent(event);
}

void DonutChartWidget::leaveEvent(QEvent* event) {
  setHovered(-1, QPoint());
  QWidget::leaveEvent(event);
}
