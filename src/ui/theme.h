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

namespace theme {

enum class Mode {
    Dark,
    Light
};

struct Token {
    const char* name;
    const char* dark_value;
    const char* light_value;
};

// clang-format off
constexpr Token kTokens[] = {
    { "window",          "#121418", "#F3EEE3" },
    { "sidebar",         "#171A1F", "#EAE3D3" },
    { "surface-card",    "#1E2128", "#FBF8F1" },
    { "surface-raised",  "#262A32", "#EFE9DB" },
    { "surface-hover",   "#2C313A", "#E6DFCE" },
    { "surface-pressed", "#333945", "#DBD3BF" },
    { "selection",       "#2B3766", "#D5DEF5" },
    { "border",          "#2E333D", "#D9D1BF" },
    { "border-input",    "#6B7385", "#8F8672" },
    { "text-primary",    "#ECEEF2", "#1F2430" },
    { "text-secondary",  "#A9B0BC", "#4A4F5C" },
    { "text-muted",      "#8A92A1", "#646876" },
    { "text-disabled",   "#5F6673", "#A39F94" },
    { "text-on-accent",  "#FFFFFF", "#A39F94" },
    { "accent",          "#4F6BED", "#4357D1" },
    { "accent-hover",    "#4560DB", "#4560DB" },
    { "accent-pressed",  "#3B53C4", "#3B53C4" },
    { "accent-soft",     "#7B93FF", "#7B93FF" },
    { "income",          "#35C99A", "#047857" },
    { "expense",         "#FF7B6B", "#C2272D" },
    { "danger",          "#FF8A80", "#C53030" },
    { "danger-surface",  "#3A2226", "#F8DEDA" },
    { "warning",         "#F2B84B", "#92570A" },
};
// clang-format on

constexpr int kSpace = 8;
constexpr int kPagePadding = 3 * kSpace;
constexpr int kCardPadding = 2 * kSpace;
constexpr int kCardRadius = 12;

inline Mode& currentMode() {
    static Mode mode = Mode::Dark;
    return mode;
}

inline void setMode(Mode mode) {
    currentMode() = mode;
}

inline Mode mode() {
    return currentMode();
}

inline const Token* findToken(const QString& name) {
    for (const Token& token : kTokens) {
        if (name == QLatin1String(token.name)) return &token;
    }
    return nullptr;
}

inline QColor color(const char* name) {
    const Token* token = findToken(QLatin1String(name));
    Q_ASSERT_X(token != nullptr, "theme::color", name);
    if (!token) return QColor(Qt::magenta);
    const char* value = (currentMode() == Mode::Dark) ? token->dark_value : token->light_value;
    return QColor(QLatin1String(value));
}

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
            const char* value = (currentMode() == Mode::Dark) ? token->dark_value : token->light_value;
            result += QLatin1String(value);
        } else {
            qWarning("theme: unknown style token %s", qPrintable(match.captured(0)));
            result += match.captured(0);
        }
        last = match.capturedEnd();
    }
    result += source.midRef(last);
    return result;
}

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

inline QIcon dotIcon(const QColor& color) {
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
    QIcon icon(pixmap);
    icon.addPixmap(pixmap, QIcon::Selected);
    return *cache.insert(color.rgba(), icon);
}

}  // namespace theme