#include "loantablemodel.h"

#include <QBrush>
#include <QColor>
#include <QDateTime>

namespace {

constexpr const char *kDateTimeFormat = "yyyy-MM-dd HH:mm";

/// 未归还记录的剩余天数（向上取整，至少 1 天）；已归还不显示。
int remainingDays(const lib::LoanInfo &loan)
{
    const qint64 secs = QDateTime::currentDateTime().secsTo(loan.dueAt);
    if (secs <= 0)
        return 1;
    return int((secs + 86399) / 86400);
}

QString remainingText(const lib::LoanInfo &loan)
{
    if (loan.isReturned() || !loan.dueAt.isValid())
        return QStringLiteral("-");
    if (loan.isOverdue)
        return QStringLiteral("超期 %1 天").arg(qMax(1, loan.overdueDays));
    return QStringLiteral("剩 %1 天").arg(remainingDays(loan));
}

} // namespace

LoanTableModel::LoanTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void LoanTableModel::setLoans(const QList<lib::LoanInfo> &loans)
{
    beginResetModel();
    m_loans = loans;
    endResetModel();
}

int LoanTableModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_loans.size());
}

int LoanTableModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return ColumnCount;
}

QVariant LoanTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_loans.size())
        return QVariant();

    const lib::LoanInfo &loan = m_loans.at(index.row());
    const int column = index.column();

    switch (role) {
    case Qt::DisplayRole:
        switch (column) {
        case ColCode: return loan.bookCode;
        case ColTitle: return loan.bookTitle;
        case ColBorrowedAt:
            return loan.borrowedAt.isValid()
                ? loan.borrowedAt.toString(QString::fromLatin1(kDateTimeFormat))
                : QStringLiteral("-");
        case ColDueAt:
            return loan.dueAt.isValid()
                ? loan.dueAt.toString(QString::fromLatin1(kDateTimeFormat))
                : QStringLiteral("-");
        case ColRemaining:
            return remainingText(loan);
        case ColStatus:
            return loan.isReturned()
                ? QStringLiteral("已归还 %1").arg(
                      loan.returnedAt.toString(QString::fromLatin1(kDateTimeFormat)))
                : QStringLiteral("未归还");
        default: break;
        }
        break;

    case Qt::EditRole:
        // 供排序使用：时间列给 QDateTime，剩余/超期列按"越紧急越小"给数字
        if (column == ColBorrowedAt)
            return loan.borrowedAt;
        if (column == ColDueAt)
            return loan.dueAt;
        if (column == ColRemaining) {
            if (loan.isReturned())
                return 0;
            if (loan.isOverdue)
                return -qMax(1, loan.overdueDays);
            return remainingDays(loan);
        }
        if (column == ColStatus)
            return loan.isReturned() ? 1 : 0;
        return data(index, Qt::DisplayRole);

    case Qt::TextAlignmentRole:
        if (column == ColDueAt || column == ColRemaining)
            return int(Qt::AlignCenter);
        return int(Qt::AlignLeft | Qt::AlignVCenter);

    case Qt::ForegroundRole:
        if (loan.isReturned())
            return QBrush(QColor(0x9A, 0x9A, 0x9A)); // 已归还的历史记录变灰
        if (loan.isOverdue)
            return QBrush(QColor(0xC6, 0x28, 0x28)); // 当前超期标红
        return QVariant();

    case Qt::ToolTipRole:
        if (loan.isReturned())
            return QStringLiteral("已归还，无需再次归还");
        if (loan.isOverdue)
            return QStringLiteral("已超过应还时间 %1 天，请尽快归还")
                .arg(qMax(1, loan.overdueDays));
        return QStringLiteral("尚未归还，可点击下方按钮归还");

    case Qt::UserRole:
        return loan.id; // 隐藏的借阅记录 ID，还书时用

    default:
        break;
    }

    return QVariant();
}

QVariant LoanTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();

    if (orientation == Qt::Horizontal) {
        switch (section) {
        case ColCode: return QStringLiteral("图书编号");
        case ColTitle: return QStringLiteral("书名");
        case ColBorrowedAt: return QStringLiteral("借出时间");
        case ColDueAt: return QStringLiteral("应还日期");
        case ColRemaining: return QStringLiteral("剩余/超期");
        case ColStatus: return QStringLiteral("归还状态");
        default: break;
        }
        return QVariant();
    }

    return section + 1;
}

int LoanTableModel::loanIdAt(int row) const
{
    if (row < 0 || row >= m_loans.size())
        return 0;
    return m_loans.at(row).id;
}

const lib::LoanInfo *LoanTableModel::loanAt(int row) const
{
    if (row < 0 || row >= m_loans.size())
        return nullptr;
    return &m_loans.at(row);
}
