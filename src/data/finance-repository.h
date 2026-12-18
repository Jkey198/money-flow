#pragma once

#include <QByteArray>
#include <QString>

#include "domain/finance-data.h"

// Loads and saves FinanceData as a versioned JSON document (Repository pattern).
// A file that fails validation is never overwritten implicitly.
class FinanceRepository {
public:
  static constexpr int kSchemaVersion = 1;
  static constexpr qint64 kDefaultMaxFileSize = 20 * 1024 * 1024;

  enum class LoadStatus { Loaded, NotFound, Invalid };

  struct LoadResult {
    LoadStatus status = LoadStatus::Invalid;
    FinanceData data;
    QString error;
  };

  struct SaveResult {
    bool ok = false;
    QString error;
  };

  explicit FinanceRepository(QString file_path, qint64 max_file_size = kDefaultMaxFileSize);

  // <AppDataLocation>/moneyflow.json; QCoreApplication::applicationName must be set first
  static QString defaultFilePath();

  const QString& filePath() const { return file_path_; }

  LoadResult load() const;
  // Atomic: either the whole new document lands on disk or the old file stays intact
  SaveResult save(const FinanceData& data) const;
  // Renames an unreadable file to "<name>.broken-<timestamp>.json"; returns the new path or empty
  QString moveAsideBrokenFile() const;

  static QByteArray serialize(const FinanceData& data);
  static LoadResult deserialize(const QByteArray& bytes);

private:
  QString file_path_;
  qint64 max_file_size_;
};
