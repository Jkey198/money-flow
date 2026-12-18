#include "ui/main-window.h"
#include <iterator>
#include <QButtonGroup>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>
#include "services/csv-exporter.h"
#include "services/finance-service.h"
#include "ui/analytics-widget.h"
#include "ui/budgets-widget.h"
#include "ui/dashboard-widget.h"
#include "ui/theme.h"
#include "ui/transaction-dialog.h"
#include "ui/transactions-widget.h"

namespace {
constexpr int kStatusTimeoutMs = 4000;

struct NavigationItem {
    QString text;
    const char* icon;
};
}  // namespace

MainWindow::MainWindow(FinanceService& finance, QWidget* parent)
    : QMainWindow(parent), finance_(finance), analytics_(finance) {
    setWindowTitle(QStringLiteral("MoneyFlow"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/logo.svg")));
    setMinimumSize(1040, 700);
    resize(1280, 820);

    dashboard_ = new DashboardWidget(finance_, analytics_, this);
    transactions_ = new TransactionsWidget(finance_, this);
    analytics_page_ = new AnalyticsWidget(finance_, analytics_, this);
    budgets_ = new BudgetsWidget(finance_, analytics_, this);

    pages_ = new QStackedWidget(this);
    pages_->addWidget(dashboard_);
    pages_->addWidget(transactions_);
    pages_->addWidget(analytics_page_);
    pages_->addWidget(budgets_);

    auto* central = new QWidget(this);
    auto* layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(createSidebar());
    layout->addWidget(pages_, 1);
    setCentralWidget(central);

    status_label_ = new QLabel(this);
    statusBar()->addWidget(status_label_, 1);
    statusBar()->setSizeGripEnabled(false);

    connect(dashboard_, &DashboardWidget::addTransactionRequested, this, &MainWindow::addTransaction);
    connect(dashboard_, &DashboardWidget::showAllTransactionsRequested, this,
            [this] { showPage(TransactionsPage); });
    connect(transactions_, &TransactionsWidget::addTransactionRequested, this,
            &MainWindow::addTransaction);
    connect(transactions_, &TransactionsWidget::editTransactionRequested, this,
            &MainWindow::editTransaction);
    connect(&finance_, &FinanceService::operationFailed, this,
            [this](const QString& message) { showStatus(message, true); });

    applyTheme();
    showPage(DashboardPage);
}

void MainWindow::applyTheme() {
    setPalette(theme::palette());
    const QString styleSheet = theme::loadStyleSheet(QStringLiteral(":/styles/dark.qss"));
    setStyleSheet(styleSheet);
    update();
}

void MainWindow::toggleTheme() {
    theme::Mode newMode = (theme::mode() == theme::Mode::Dark) 
        ? theme::Mode::Light 
        : theme::Mode::Dark;
    theme::setMode(newMode);
    applyTheme();
    showStatus(newMode == theme::Mode::Dark 
        ? tr("Тёмная тема включена") 
        : tr("Светлая тема включена"));
}

QWidget* MainWindow::createSidebar() {
    auto* sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("Sidebar"));
    sidebar->setAttribute(Qt::WA_StyledBackground);
    sidebar->setFixedWidth(232);

    auto* logo = new QLabel(sidebar);
    logo->setPixmap(QIcon(QStringLiteral(":/icons/logo.svg")).pixmap(32, 32));

    auto* brand_text = new QVBoxLayout;
    brand_text->setSpacing(0);
    brand_text->addWidget(theme::makeLabel(QStringLiteral("MoneyFlow"), "BrandName", sidebar));
    brand_text->addWidget(theme::makeLabel(tr("личные финансы"), "BrandCaption", sidebar));

    auto* brand = new QHBoxLayout;
    brand->setSpacing(theme::kSpace * 3 / 2);
    brand->addWidget(logo);
    brand->addLayout(brand_text);
    brand->addStretch();

    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(2 * theme::kSpace, 3 * theme::kSpace, 2 * theme::kSpace,
                               2 * theme::kSpace);
    layout->setSpacing(theme::kSpace / 2);
    layout->addLayout(brand);
    layout->addSpacing(3 * theme::kSpace);

    // Order matches the Page enum
    const NavigationItem items[] = {
        {tr("Обзор"), ":/icons/dashboard.svg"},
        {tr("Операции"), ":/icons/operations.svg"},
        {tr("Аналитика"), ":/icons/analytics.svg"},
        {tr("Бюджеты"), ":/icons/budgets.svg"},
    };

    navigation_ = new QButtonGroup(this);
    navigation_->setExclusive(true);
    for (int page = 0; page < int(std::size(items)); ++page) {
        auto* button =
            new QPushButton(QIcon(QLatin1String(items[page].icon)), items[page].text, sidebar);
        button->setObjectName(QStringLiteral("NavButton"));
        button->setCheckable(true);
        button->setIconSize(QSize(20, 20));
        button->setCursor(Qt::PointingHandCursor);
        navigation_->addButton(button, page);
        layout->addWidget(button);
    }
    connect(navigation_, QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked), this,
            [this](QAbstractButton* button) { showPage(navigation_->id(button)); });

    layout->addStretch();

    // Кнопка смены темы
    auto* theme_button = new QPushButton(tr("Сменить тему"), sidebar);
    theme_button->setProperty("variant", "ghost");
    theme_button->setCursor(Qt::PointingHandCursor);
    connect(theme_button, &QPushButton::clicked, this, &MainWindow::toggleTheme);
    layout->addWidget(theme_button);

    auto* export_button = new QPushButton(tr("Экспорт в CSV"), sidebar);
    export_button->setProperty("variant", "ghost");
    connect(export_button, &QPushButton::clicked, this, &MainWindow::exportCsv);
    layout->addWidget(export_button);

    data_path_label_ = theme::makeLabel(QString(), "SidebarHint", sidebar);
    data_path_label_->setWordWrap(true);
    data_path_label_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(data_path_label_);

    return sidebar;
}

void MainWindow::exportCsv() {
    const QString default_name =
        QStringLiteral("moneyflow-%1.csv").arg(QDate::currentDate().toString(Qt::ISODate));
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Экспорт операций"), QDir::home().filePath(default_name), tr("Таблица CSV (*.csv)"));
    if (path.isEmpty()) return;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, tr("Экспорт операций"),
                             tr("Не удалось открыть файл: %1").arg(file.errorString()));
        return;
    }
    file.write(CsvExporter::toCsv(finance_.transactions(), finance_.categories()).toUtf8());
    if (!file.commit()) {
        QMessageBox::warning(this, tr("Экспорт операций"),
                             tr("Не удалось записать файл: %1").arg(file.errorString()));
        return;
    }
    showStatus(tr("Экспортировано операций: %1").arg(finance_.transactions().size()));
}

void MainWindow::setDataFilePath(const QString& path) {
    data_path_label_->setText(tr("Данные: %1").arg(QDir::toNativeSeparators(path)));
    data_path_label_->setToolTip(QDir::toNativeSeparators(path));
}

void MainWindow::showStatus(const QString& message, bool is_error) {
    const int generation = ++status_generation_;
    status_label_->setText(message);
    theme::setStyleProperty(status_label_, "tone", is_error ? "danger" : "");
    if (is_error) return;
    QTimer::singleShot(kStatusTimeoutMs, this, [this, generation] {
        if (generation == status_generation_) status_label_->clear();
    });
}

void MainWindow::showPage(int page) {
    if (page < DashboardPage || page > BudgetsPage) return;
    pages_->setCurrentIndex(page);
    if (QAbstractButton* button = navigation_->button(page)) button->setChecked(true);
}

void MainWindow::addTransaction() {
    TransactionDialog dialog(finance_, this);
    if (dialog.exec() == QDialog::Accepted) finance_.addTransaction(dialog.transaction());
}

void MainWindow::editTransaction(std::uint64_t id) {
    const Transaction* existing = finance_.findTransaction(id);
    if (existing == nullptr) return;
    TransactionDialog dialog(finance_, this);
    dialog.setTransaction(*existing);
    if (dialog.exec() == QDialog::Accepted) finance_.updateTransaction(id, dialog.transaction());
}