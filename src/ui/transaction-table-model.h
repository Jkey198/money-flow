#pragma once

#include <cstdint>
#include <vector>

#include <QAbstractTableModel>

#include "domain/transaction.h"

class FinanceService;

// Presents an already filtered and sorted list of operations to a QTableView
class TransactionTableModel : public QAbstractTableModel {
  Q_OBJECT

public:
  enum Column {
    DateColumn,
    CategoryColumn,
    DescriptionColumn,
    TypeColumn,
    AmountColumn,
    ColumnCount
  };
  static constexpr int kIdRole = Qt::UserRole + 1;

  explicit TransactionTableModel(const FinanceService& finance, QObject* parent = nullptr);

  void setTransactions(std::vector<Transaction> transactions);
  const Transaction* transactionAt(int row) const;

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  int columnCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role = Qt::DisplayRole) const override;

private:
  const FinanceService& finance_;
  std::vector<Transaction> rows_;
};
