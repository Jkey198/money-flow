#include "ui/widgets/trend-chart-widget.h"

#include <algorithm>

#include <QFontMetricsF>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

#include "domain/money.h"
#include "ui/theme.h"

namespace {

constexpr qreal kLegendHeight = 24;
constexpr qreal kLabelHeight = 22;
constexpr qreal kBarGap = 3;
constexpr qreal kMinBarHeight = 2;

QString shortMonthName(int month) {
  return QLocale(QLocale::Russian).standaloneMonthName(month, QLocale::ShortFormat);
}

}  // namespace

TrendChartWidget::TrendChartWidget(QWidget* parent) : QWidget(parent) {
  setMouseTracking(true);
  setAccessibleName(tr("Доходы и расходы по месяцам"));
}

void TrendChartWidget::setMonths(std::vector<MonthTotal> months) {
  months_ = std::move(months);
  hovered_ = -1;
  update();
}

QSize TrendChartWidget::sizeHint() const {
  return {480, 190};
}

QSize TrendChartWidget::minimumSizeHint() const {
  return {280, 140};
}

QRectF TrendChartWidget::plotRect() const {
  return QRectF(0, kLegendHeight, width(), height() - kLegendHeight - kLabelHeight);
}

std::int64_t TrendChartWidget::maxValue() const {
  std::int64_t result = 0;
  for (const MonthTotal& month : months_) {
    result = std::max({result, month.income_money, month.expenses_money});
  }
  return result;
}

int TrendChartWidget::monthAt(const QPointF& position) const {
  if (months_.empty() || position.x() < 0 || position.x() >= width()) return -1;
  const qreal slot = qreal(width()) / qreal(months_.size());
  return std::min(int(position.x() / slot), int(months_.size()) - 1);
}

QString TrendChartWidget::tooltipFor(int index) const {
  const MonthTotal& month = months_[index];
  return tr("%1 %2\nДоходы: %3\nРасходы: %4")
      .arg(shortMonthName(month.month))
      .arg(month.year)
      .arg(money::format(month.income_money), money::format(month.expenses_money));
}

void TrendChartWidget::setHovered(int index, const QPoint& global_position) {
  if (index == hovered_) return;
  hovered_ = index;
  if (hovered_ >= 0) {
    QToolTip::showText(global_position, tooltipFor(hovered_), this);
  } else {
    QToolTip::hideText();
  }
  update();
}

void TrendChartWidget::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);

  const QColor income = theme::color("income");
  const QColor expense = theme::color("expense");
  const QFontMetricsF metrics(font());

  // Legend names the series, so color is never the only carrier
  qreal x = 0;
  const qreal legend_y = kLegendHeight / 2;
  for (const auto& [color, text] : {std::pair<QColor, QString>{income, tr("Доходы")},
                                    std::pair<QColor, QString>{expense, tr("Расходы")}}) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(x, legend_y - 5, 10, 10), 2, 2);
    painter.setPen(theme::color("text-secondary"));
    painter.drawText(QPointF(x + 16, legend_y + metrics.ascent() / 2 - 1), text);
    x += 16 + metrics.horizontalAdvance(text) + 20;
  }

  const QRectF plot = plotRect();
  painter.setPen(QPen(theme::color("border"), 1));
  painter.drawLine(QPointF(plot.left(), plot.bottom()), QPointF(plot.right(), plot.bottom()));
  if (months_.empty()) return;

  const std::int64_t max_value = std::max<std::int64_t>(maxValue(), 1);
  const qreal slot = plot.width() / qreal(months_.size());
  const qreal bar_width = std::min<qreal>(28, (slot * 0.7 - kBarGap) / 2);

  for (int i = 0; i < int(months_.size()); ++i) {
    const MonthTotal& month = months_[i];
    const qreal center = plot.left() + slot * (i + 0.5);
    const bool dimmed = hovered_ != -1 && hovered_ != i;

    const auto drawBar = [&](std::int64_t value, const QColor& base, qreal left) {
      if (value <= 0) return;
      QColor color = base;
      if (dimmed) color.setAlphaF(0.4);
      const qreal height = std::max(kMinBarHeight, plot.height() * qreal(value) / qreal(max_value));
      painter.setPen(Qt::NoPen);
      painter.setBrush(color);
      painter.drawRoundedRect(QRectF(left, plot.bottom() - height, bar_width, height), 3, 3);
    };
    drawBar(month.income_money, income, center - kBarGap / 2 - bar_width);
    drawBar(month.expenses_money, expense, center + kBarGap / 2);

    painter.setPen(theme::color(hovered_ == i ? "text-primary" : "text-secondary"));
    painter.drawText(QRectF(center - slot / 2, plot.bottom() + 2, slot, kLabelHeight - 2),
                     Qt::AlignHCenter | Qt::AlignVCenter, shortMonthName(month.month));
  }
}

void TrendChartWidget::mouseMoveEvent(QMouseEvent* event) {
  setHovered(monthAt(event->pos()), event->globalPos());
  QWidget::mouseMoveEvent(event);
}

void TrendChartWidget::leaveEvent(QEvent* event) {
  setHovered(-1, QPoint());
  QWidget::leaveEvent(event);
}
