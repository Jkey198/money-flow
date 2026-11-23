#include "ui/transaction-table-model.h"

#include <QColor>
#include <QLocale>

#include "domain/money.h"
#include "services/finance-service.h"
#include "ui/theme.h"

TransactionTableModel::TransactionTableModel(const FinanceService& finance, QObject* parent)
    : QAbstractTableModel(parent), finance_(finance) {}

void TransactionTableModel::setTransactions(std::vector<Transaction> transactions) {
  beginResetModel();
  rows_ = std::move(transactions);
  endResetModel();
}

const Transaction* TransactionTableModel::transactionAt(int row) const {
  return row >= 0 && row < int(rows_.size()) ? &rows_[row] : nullptr;
}

int TransactionTableModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : int(rows_.size());
}

int TransactionTableModel::columnCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : ColumnCount;
}

QVariant TransactionTableModel::data(const QModelIndex& index, int role) const {
  const Transaction* transaction = transactionAt(index.row());
  if (transaction == nullptr) return {};
  const bool income = transaction->type == TransactionType::Income;

  if (role == kIdRole) return QVariant::fromValue<qulonglong>(transaction->id);

  switch (index.column()) {
    case DateColumn:
      if (role == Qt::DisplayRole) return transaction->date.toString(QStringLiteral("dd.MM.yyyy"));
      if (role == Qt::ToolTipRole) {
        return QLocale(QLocale::Russian).toString(transaction->date, QLocale::LongFormat);
      }
      break;
    case CategoryColumn: {
      // Looked up here only: data() runs for every cell and role while painting
      if (role != Qt::DisplayRole && role != Qt::DecorationRole) break;
      const Category* category = finance_.findCategory(transaction->category_id);
      if (role == Qt::DisplayRole) return category ? category->name : tr("Без категории");
      if (category) return theme::dotIcon(QColor(category->color));
      break;
    }
    case DescriptionColumn:
      if (role == Qt::DisplayRole || role == Qt::ToolTipRole) {
        if (!transaction->description.isEmpty()) return transaction->description;
        return role == Qt::DisplayRole ? QStringLiteral("—") : QVariant();
      }
      if (role == Qt::ForegroundRole && transaction->description.isEmpty()) {
        return theme::color("text-muted");
      }
      break;
    case TypeColumn:
      if (role == Qt::DisplayRole) return income ? tr("Доход") : tr("Расход");
      if (role == Qt::ForegroundRole) return theme::color("text-secondary");
      break;
    case AmountColumn:
      // Sign and color together: meaning never relies on color alone
      if (role == Qt::DisplayRole) {
        return money::formatSigned(income ? transaction->amount_money : -transaction->amount_money);
      }
      if (role == Qt::ForegroundRole) return theme::color(income ? "income" : "expense");
      if (role == Qt::TextAlignmentRole) return int(Qt::AlignRight | Qt::AlignVCenter);
      break;
    default:
      break;
  }
  return {};
}

QVariant TransactionTableModel::headerData(int section, Qt::Orientation orientation,
                                           int role) const {
  if (orientation != Qt::Horizontal) return {};
  if (role == Qt::TextAlignmentRole) {
    return section == AmountColumn ? int(Qt::AlignRight | Qt::AlignVCenter)
                                   : int(Qt::AlignLeft | Qt::AlignVCenter);
  }
  if (role != Qt::DisplayRole) return {};
  switch (section) {
    case DateColumn:
      return tr("Дата");
    case CategoryColumn:
      return tr("Категория");
    case DescriptionColumn:
      return tr("Описание");
    case TypeColumn:
      return tr("Тип");
    case AmountColumn:
      return tr("Сумма");
    default:
      return {};
  }
}
