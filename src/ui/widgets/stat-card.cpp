#include "ui/widgets/stat-card.h"

#include <QLabel>
#include <QVBoxLayout>

#include "ui/theme.h"

StatCard::StatCard(const QString& title, QWidget* parent) : QFrame(parent) {
  setObjectName(QStringLiteral("Card"));
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

  title_ = theme::makeLabel(title, "StatTitle", this);
  value_ = theme::makeLabel(QStringLiteral("—"), "StatValue", this);
  value_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  caption_ = theme::makeLabel(QString(), "StatCaption", this);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(theme::kCardPadding + theme::kSpace / 2, theme::kCardPadding,
                             theme::kCardPadding, theme::kCardPadding);
  layout->setSpacing(theme::kSpace / 2);
  layout->addWidget(title_);
  layout->addWidget(value_);
  layout->addWidget(caption_);
}

void StatCard::setTitle(const QString& title) {
  title_->setText(title);
}

void StatCard::setValue(const QString& value, Tone tone) {
  value_->setText(value);
  QLatin1String tone_name("");
  switch (tone) {
    case Tone::Income:
      tone_name = QLatin1String("income");
      break;
    case Tone::Expense:
      tone_name = QLatin1String("expense");
      break;
    case Tone::Neutral:
      break;
  }
  theme::setStyleProperty(value_, "tone", tone_name);
  setAccessibleName(title_->text() + QStringLiteral(": ") + value);
}

void StatCard::setCaption(const QString& caption) {
  caption_->setText(caption);
}
