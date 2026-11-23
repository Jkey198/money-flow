#pragma once

#include <QColor>
#include <QFile>
#include <QFrame>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QRegularExpression>
#include <QString>
#include <QStyle>
#include <QVariant>

// Design tokens: the only place with raw colors. dark.qss refers to them as @token,
// custom-painted widgets read them through color().
namespace theme {

struct Token {
  const char* name;
  const char* value;
};

// Contrast checked against surface-card (#1E2128): text-primary 13.9:1, text-secondary 7.4:1,
// text-muted 5.2:1, income 7.7:1, expense 6.4:1, border-input 3.4:1, white on accent 4.5:1
// clang-format off
constexpr Token kTokens[] = {
    {"window", "#121418"},
    {"sidebar", "#171A1F"},
    {"surface-card", "#1E2128"},
    {"surface-raised", "#262A32"},
    {"surface-hover", "#2C313A"},
    {"surface-pressed", "#333945"},
    {"selection", "#2B3766"},
    {"border", "#2E333D"},
    {"border-input", "#6B7385"},
    {"text-primary", "#ECEEF2"},
    {"text-secondary", "#A9B0BC"},
    {"text-muted", "#8A92A1"},
    {"text-disabled", "#5F6673"},
    {"text-on-accent", "#FFFFFF"},
    {"accent", "#4F6BED"},
    {"accent-hover", "#4560DB"},
    {"accent-pressed", "#3B53C4"},
    {"accent-soft", "#7B93FF"},
    {"income", "#35C99A"},
    {"expense", "#FF7B6B"},
    {"danger", "#FF8A80"},
    {"danger-surface", "#3A2226"},
    {"warning", "#F2B84B"},
};
// clang-format on

// 8 px grid
constexpr int kSpace = 8;
constexpr int kPagePadding = 3 * kSpace;
constexpr int kCardPadding = 2 * kSpace;
constexpr int kCardRadius = 12;

inline const Token* findToken(const QString& name) {
  for (const Token& token : kTokens) {
    if (name == QLatin1String(token.name)) return &token;
  }
  return nullptr;
}

// For code: an unknown name is a programming error
inline QColor color(const char* name) {
  const Token* token = findToken(QLatin1String(name));
  Q_ASSERT_X(token != nullptr, "theme::color", name);
  return token ? QColor(QLatin1String(token->value)) : QColor(Qt::magenta);
}

// Loads a style sheet and replaces every @token with its value. Unknown names (a typo, or an
// "@" in a comment) stay as written and produce a warning instead of aborting the app.
inline QString loadStyleSheet(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
  const QString source = QString::fromUtf8(file.readAll());

  static const QRegularExpression kPlaceholder(QStringLiteral("@([a-z-]+)"));
  QString result;
  int last = 0;
  auto it = kPlaceholder.globalMatch(source);
  while (it.hasNext()) {
    const QRegularExpressionMatch match = it.next();
    result += source.midRef(last, match.capturedStart() - last);
    if (const Token* token = findToken(match.captured(1))) {
      result += QLatin1String(token->value);
    } else {
      qWarning("theme: unknown style token %s", qPrintable(match.captured(0)));
      result += match.captured(0);
    }
    last = match.capturedEnd();
  }
  result += source.midRef(last);
  return result;
}

// Palette for parts the style sheet does not reach (calendar popup, message boxes)
inline QPalette palette() {
  QPalette result;
  result.setColor(QPalette::Window, color("window"));
  result.setColor(QPalette::WindowText, color("text-primary"));
  result.setColor(QPalette::Base, color("surface-raised"));
  result.setColor(QPalette::AlternateBase, color("surface-card"));
  result.setColor(QPalette::Text, color("text-primary"));
  result.setColor(QPalette::Button, color("surface-raised"));
  result.setColor(QPalette::ButtonText, color("text-primary"));
  result.setColor(QPalette::Highlight, color("accent"));
  result.setColor(QPalette::HighlightedText, color("text-on-accent"));
  result.setColor(QPalette::ToolTipBase, color("surface-raised"));
  result.setColor(QPalette::ToolTipText, color("text-primary"));
  result.setColor(QPalette::PlaceholderText, color("text-muted"));
  result.setColor(QPalette::Link, color("accent-soft"));
  for (const QPalette::ColorRole role :
       {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
    result.setColor(QPalette::Disabled, role, color("text-disabled"));
  }
  return result;
}

// Dynamic properties drive QSS selectors such as QLabel[tone="income"];
// a changed property needs a re-polish to take effect
inline void setStyleProperty(QWidget* widget, const char* name, const QVariant& value) {
  if (widget->property(name) == value) return;
  widget->setProperty(name, value);
  widget->style()->unpolish(widget);
  widget->style()->polish(widget);
}

inline QFrame* makeCard(QWidget* parent = nullptr) {
  auto* card = new QFrame(parent);
  card->setObjectName(QStringLiteral("Card"));
  return card;
}

inline QLabel* makeLabel(const QString& text, const char* object_name, QWidget* parent = nullptr) {
  auto* label = new QLabel(text, parent);
  label->setObjectName(QLatin1String(object_name));
  return label;
}

inline QLabel* makeRoleLabel(const QString& text, const char* role, QWidget* parent = nullptr) {
  auto* label = new QLabel(text, parent);
  label->setProperty("role", QLatin1String(role));
  return label;
}

// Category color marker for combo boxes and tables; identity is never color-only,
// the name is always printed next to it
inline QIcon dotIcon(const QColor& color) {
  // Table models ask for icons on every repaint
  static QHash<QRgb, QIcon> cache;
  const auto cached = cache.constFind(color.rgba());
  if (cached != cache.constEnd()) return *cached;

  constexpr int kSize = 12;
  QPixmap pixmap(kSize * 2, kSize * 2);
  pixmap.setDevicePixelRatio(2.0);
  pixmap.fill(Qt::transparent);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  painter.setBrush(color);
  painter.drawRoundedRect(QRectF(1, 1, kSize - 2, kSize - 2), 3, 3);
  painter.end();
  // Same pixmap when selected: the style would otherwise tint the category color
  QIcon icon(pixmap);
  icon.addPixmap(pixmap, QIcon::Selected);
  return *cache.insert(color.rgba(), icon);
}

}  // namespace theme
