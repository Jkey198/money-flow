#include "ui/widgets/period-selector.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QToolButton>

#include "ui/theme.h"

PeriodSelector::PeriodSelector(QWidget* parent) : QWidget(parent) {
  const QDate today = QDate::currentDate();
  first_day_ = QDate(today.year(), today.month(), 1);

  previous_button_ = new QToolButton(this);
  previous_button_->setObjectName(QStringLiteral("IconButton"));
  previous_button_->setIcon(QIcon(QStringLiteral(":/icons/chevron-left.svg")));
  previous_button_->setToolTip(tr("Предыдущий месяц"));
  previous_button_->setAccessibleName(tr("Предыдущий месяц"));

  label_ = new QLabel(this);
  label_->setObjectName(QStringLiteral("PeriodLabel"));
  label_->setAlignment(Qt::AlignCenter);

  next_button_ = new QToolButton(this);
  next_button_->setObjectName(QStringLiteral("IconButton"));
  next_button_->setIcon(QIcon(QStringLiteral(":/icons/chevron-right.svg")));
  next_button_->setToolTip(tr("Следующий месяц"));
  next_button_->setAccessibleName(tr("Следующий месяц"));

  current_button_ = new QPushButton(tr("Текущий месяц"), this);
  current_button_->setProperty("variant", "ghost");

  auto* layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(theme::kSpace / 2);
  layout->addWidget(previous_button_);
  layout->addWidget(label_);
  layout->addWidget(next_button_);
  layout->addSpacing(theme::kSpace);
  layout->addWidget(current_button_);

  connect(previous_button_, &QToolButton::clicked, this, [this] { shift(-1); });
  connect(next_button_, &QToolButton::clicked, this, [this] { shift(1); });
  connect(current_button_, &QPushButton::clicked, this, [this] {
    const QDate now = QDate::currentDate();
    setMonth(now.year(), now.month());
  });

  updateLabel();
}

void PeriodSelector::setMonth(int year, int month) {
  const QDate first_day(year, month, 1);
  if (!first_day.isValid() || first_day == first_day_) return;
  first_day_ = first_day;
  updateLabel();
  emit periodChanged(year, month);
}

QString PeriodSelector::monthPhrase(int year, int month) {
  const QString name = QLocale(QLocale::Russian).standaloneMonthName(month).toLower();
  if (year == QDate::currentDate().year()) return name;
  return name + QLatin1Char(' ') + QString::number(year);
}

QString PeriodSelector::monthTitle(int year, int month) {
  QString name = QLocale(QLocale::Russian).standaloneMonthName(month);
  if (!name.isEmpty()) name[0] = name.at(0).toUpper();
  return name + QLatin1Char(' ') + QString::number(year);
}

void PeriodSelector::shift(int months) {
  const QDate target = first_day_.addMonths(months);
  setMonth(target.year(), target.month());
}

void PeriodSelector::updateLabel() {
  label_->setText(monthTitle(year(), month()));
  const QDate now = QDate::currentDate();
  current_button_->setVisible(year() != now.year() || month() != now.month());
}
