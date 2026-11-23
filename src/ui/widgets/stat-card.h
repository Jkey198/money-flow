#pragma once

#include <QFrame>

class QLabel;

// Dashboard metric: title, big value and a short caption
class StatCard : public QFrame {
  Q_OBJECT

public:
  enum class Tone { Neutral, Income, Expense };

  explicit StatCard(const QString& title, QWidget* parent = nullptr);

  void setTitle(const QString& title);
  void setValue(const QString& value, Tone tone = Tone::Neutral);
  void setCaption(const QString& caption);

private:
  QLabel* title_ = nullptr;
  QLabel* value_ = nullptr;
  QLabel* caption_ = nullptr;
};
