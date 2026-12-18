#include <QApplication>
#include <QCommandLineParser>
#include <QDate>
#include <QDir>
#include <QIcon>
#include <QMessageBox>
#include <QPushButton>
#include <QStyleFactory>

#include "data/demo-data.h"
#include "data/finance-repository.h"
#include "domain/default-categories.h"
#include "services/finance-service.h"
#include "ui/main-window.h"
#include "ui/theme.h"

namespace {

// examples/sample-data.json, embedded so --demo works from any directory
constexpr char kDemoResource[] = ":/demo/sample-data.json";
constexpr char kDemoFileName[] = "moneyflow-demo.json";

struct LaunchOptions {
  QString data_path;
  // Set for --data: a missing file there is usually a typo or a skipped copy step
  bool explicit_path = false;
  bool demo = false;
};

LaunchOptions parseLaunchOptions(const QApplication& app) {
  QCommandLineParser parser;
  parser.setApplicationDescription(QStringLiteral("MoneyFlow — менеджер личных финансов"));
  parser.addHelpOption();
  parser.addVersionOption();
  const QCommandLineOption data_option(
      QStringLiteral("data"),
      QStringLiteral("Путь к файлу данных (по умолчанию — каталог данных приложения)."),
      QStringLiteral("path"));
  const QCommandLineOption demo_option(
      QStringLiteral("demo"),
      QStringLiteral("Открыть свежую копию демо-данных во временном файле (вместо --data)."));
  parser.addOptions({data_option, demo_option});
  parser.process(app);

  LaunchOptions options;
  if (parser.isSet(demo_option)) {
    options.data_path = QDir(QDir::tempPath()).filePath(QString::fromLatin1(kDemoFileName));
    options.demo = true;
  } else if (parser.isSet(data_option)) {
    options.data_path = QDir::current().absoluteFilePath(parser.value(data_option));
    options.explicit_path = true;
  } else {
    options.data_path = FinanceRepository::defaultFilePath();
  }
  return options;
}

// Rewrites the demo file on every launch, so edits from a previous demo never leak in.
// Dates follow the calendar: the demo always fills the current and the previous month.
bool writeDemoData(const FinanceRepository& repository) {
  const FinanceRepository source(QString::fromLatin1(kDemoResource));
  const FinanceRepository::LoadResult loaded = source.load();
  QString error = loaded.error;
  if (loaded.status == FinanceRepository::LoadStatus::Loaded) {
    const FinanceRepository::SaveResult saved =
        repository.save(alignDemoDataToToday(loaded.data, QDate::currentDate()));
    if (saved.ok) return true;
    error = saved.error;
  }
  QMessageBox::critical(nullptr, QObject::tr("Демо-данные"),
                        QObject::tr("Не удалось подготовить демо-данные: %1").arg(error));
  return false;
}

bool confirmNewFile(const QString& path) {
  QMessageBox box(QMessageBox::Question, QObject::tr("Файл данных не найден"),
                  QObject::tr("Файла %1 нет.").arg(QDir::toNativeSeparators(path)));
  box.setInformativeText(
      QObject::tr("Создать новый файл без операций? Чтобы посмотреть приложение на "
                  "демо-данных, запустите его с флагом --demo."));
  QPushButton* create = box.addButton(QObject::tr("Создать файл"), QMessageBox::AcceptRole);
  box.addButton(QObject::tr("Выйти"), QMessageBox::RejectRole);
  box.exec();
  return box.clickedButton() == create;
}

// Shown in the status bar once the window is up
struct StartupNotice {
  QString text;
  bool is_error = false;
};

// Never overwrites a file it could not read: the user either quits to fix it
// or the broken file is moved aside before a fresh one is written
bool loadInitialData(const FinanceRepository& repository, FinanceService& finance,
                     bool confirm_new_file, StartupNotice* notice) {
  const FinanceRepository::LoadResult loaded = repository.load();
  switch (loaded.status) {
    case FinanceRepository::LoadStatus::Loaded:
      finance.reset(loaded.data);
      return true;

    case FinanceRepository::LoadStatus::NotFound: {
      if (confirm_new_file && !confirmNewFile(repository.filePath())) return false;
      finance.reset(defaultFinanceData());
      const FinanceRepository::SaveResult saved = repository.save(finance.data());
      if (saved.ok) {
        notice->text = QObject::tr("Создан новый файл данных без операций");
      } else {
        notice->text = QObject::tr("Не удалось создать файл данных: %1").arg(saved.error);
        notice->is_error = true;
      }
      return true;
    }

    case FinanceRepository::LoadStatus::Invalid: {
      QMessageBox box(QMessageBox::Critical, QObject::tr("Файл данных повреждён"),
                      QObject::tr("MoneyFlow не может прочитать файл данных и не будет его "
                                  "перезаписывать."));
      const QString path = QDir::toNativeSeparators(repository.filePath());
      box.setInformativeText(QObject::tr("%1\n\nФайл: %2").arg(loaded.error, path));
      QPushButton* start_fresh =
          box.addButton(QObject::tr("Начать с пустыми данными"), QMessageBox::AcceptRole);
      box.addButton(QObject::tr("Выйти"), QMessageBox::RejectRole);
      box.exec();
      if (box.clickedButton() != start_fresh) return false;

      const QString moved_to = repository.moveAsideBrokenFile();
      if (moved_to.isEmpty()) {
        QMessageBox::critical(nullptr, QObject::tr("Файл данных повреждён"),
                              QObject::tr("Не удалось переименовать повреждённый файл. "
                                          "Переместите его вручную и запустите MoneyFlow снова."));
        return false;
      }
      finance.reset(defaultFinanceData());
      const FinanceRepository::SaveResult saved = repository.save(finance.data());
      const QString backup = QDir::toNativeSeparators(moved_to);
      if (saved.ok) {
        notice->text = QObject::tr("Повреждённый файл сохранён как %1").arg(backup);
      } else {
        notice->text = QObject::tr(
                           "Повреждённый файл сохранён как %1, но новый файл создать "
                           "не удалось: %2")
                           .arg(backup, saved.error);
        notice->is_error = true;
      }
      return true;
    }
  }
  return false;
}

}  // namespace

int main(int argc, char* argv[]) {
  QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
  QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
  QApplication app(argc, argv);
  // Application name defines the AppDataLocation folder for the data file
  QApplication::setApplicationName(QStringLiteral("MoneyFlow"));
  QApplication::setApplicationVersion(QStringLiteral(MONEYFLOW_VERSION));
  QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/logo.svg")));

  // Fusion renders the same on every OS, so the style sheet looks identical for the whole team
  QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
  QApplication::setPalette(theme::palette());
  app.setStyleSheet(theme::loadStyleSheet(QStringLiteral(":/styles/dark.qss")));

  const LaunchOptions options = parseLaunchOptions(app);
  const FinanceRepository repository(options.data_path);
  if (options.demo && !writeDemoData(repository)) return 1;

  FinanceService finance;
  StartupNotice startup_notice;
  if (!loadInitialData(repository, finance, options.explicit_path, &startup_notice)) return 1;
  if (options.demo) {
    startup_notice.text =
        QObject::tr("Открыты демо-данные. Следующий запуск с --demo начнёт их заново");
  }

  MainWindow window(finance);
  window.setDataFilePath(repository.filePath());

  // Autosave after every confirmed change; a failed save is reported, never hidden
  const auto save = [&repository, &finance, &window] {
    const FinanceRepository::SaveResult result = repository.save(finance.data());
    if (result.ok) {
      window.showStatus(QObject::tr("Изменения сохранены"));
    } else {
      window.showStatus(QObject::tr("Не удалось сохранить данные: %1").arg(result.error), true);
    }
  };
  QObject::connect(&finance, &FinanceService::transactionsChanged, &window, save);
  QObject::connect(&finance, &FinanceService::budgetsChanged, &window, save);

  if (!startup_notice.text.isEmpty()) {
    window.showStatus(startup_notice.text, startup_notice.is_error);
  }
  window.show();
  return app.exec();
}
