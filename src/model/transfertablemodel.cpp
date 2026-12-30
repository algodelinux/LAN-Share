/*
    LANShare - LAN file transfer.
    Copyright (C) 2016 Abdul Aris R. <abdularisrahmanudin10@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/


#include "transfertablemodel.h"
#include "util.h"

TransferTableModel::TransferTableModel(QObject *parent) :
    QAbstractTableModel(parent)
{
}

TransferTableModel::~TransferTableModel()
{
    for (Transfer* t : mTransfers) {
        delete t;
    }
}

int TransferTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : mTransfers.size();
}

int TransferTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : (int) Column::Count;
}

QVariant TransferTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= mTransfers.size() ||
        index.column() < 0 || index.column() >= static_cast<int>(Column::Count))
        return QVariant();

    Transfer* transfer = mTransfers.at(index.row());
    TransferInfo* info = transfer ? transfer->getTransferInfo() : nullptr;
    if (!info)
        return QVariant();

    Column col = (Column) index.column();
    if (role == Qt::DisplayRole) {
        switch (col) {
        case Column::Peer : return info->getPeer().getName();
        case Column::FileName : return info->getFilePath();
        case Column::FileSize : return Util::sizeToString(info->getDataSize());
        case Column::State : return getStateString(info->getState());
        case Column::Progress : return info->getProgress();
        default : break;
        }
    }
    else if (role == Qt::ForegroundRole && col == Column::State) {
        return getStateColor(info->getState());
    }

    return QVariant();
}

QVariant TransferTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (section < 0 || section >= static_cast<int>(Column::Count))
        return QVariant();

    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        Column col = (Column) section;
        switch (col) {
        case Column::Peer : return tr("Peer");
        case Column::FileName : return tr("File path");
        case Column::FileSize : return tr("Size");
        case Column::State : return tr("Status");
        case Column::Progress : return tr("Progress");
        default : break; 
        }
    }

    return QVariant();
}

void TransferTableModel::insertTransfer(Transfer *t)
{
    TransferInfo* info = t ? t->getTransferInfo() : nullptr;
    if (!info)
        return;

    beginInsertRows(QModelIndex(), 0, 0);
    mTransfers.prepend(t);
    endInsertRows();
    if (mTransfers.size() > 1)
        emit dataChanged(index(1, 0), index(mTransfers.size()-1, (int) Column::Count - 1));

    connect(info, &TransferInfo::fileOpened, [=]() {
        int idx = mTransfers.indexOf(info->getOwner());
        if (idx < 0)
            return;
        QModelIndex fNameIdx = index(idx, (int) Column::FileName);
        QModelIndex fSizeIdx = index(idx, (int) Column::FileSize);
        emit dataChanged(fNameIdx, fSizeIdx);
    });

    connect(info, &TransferInfo::stateChanged, [=](TransferState state) {
        Q_UNUSED(state);

        int idx = mTransfers.indexOf(info->getOwner());
        if (idx < 0)
            return;
        QModelIndex stateIdx = index(idx, (int) Column::State);
        emit dataChanged(stateIdx, stateIdx);
    });

    connect(info, &TransferInfo::progressChanged, this, [this, info](int) {
        const int idx = mTransfers.indexOf(info->getOwner());
        if (idx < 0)
            return;
        const QModelIndex progressIdx = index(idx, (int) Column::Progress);
        emit dataChanged(progressIdx, progressIdx);
    });
}

void TransferTableModel::clearCompleted()
{
    for (int i = 0; i < mTransfers.size(); i++) {
        Transfer* t = mTransfers.at(i);
        TransferInfo* info = t ? t->getTransferInfo() : nullptr;
        if (!info)
            continue;
        TransferState state = info->getState();
        if (state == TransferState::Idle ||
                state == TransferState::Finish ||
                state == TransferState::Disconnected ||
                state == TransferState::Cancelled) {

            beginRemoveRows(QModelIndex(), i, i);
            mTransfers.remove(i);
            endRemoveRows();
            t->deleteLater();
            i--;
        }
    }
}

Transfer* TransferTableModel::getTransfer(int index) const
{
    if (index < 0 || index >= mTransfers.size()) {
        return nullptr;
    }

    return mTransfers.at(index);
}

TransferInfo* TransferTableModel::getTransferInfo(int index) const
{
    Transfer* t = getTransfer(index);
    return t ? t->getTransferInfo() : nullptr;
}

void TransferTableModel::removeTransfer(int index)
{
    if (index < 0 || index >= mTransfers.size()) {
        return;
    }

    beginRemoveRows(QModelIndex(), index, index);
    mTransfers.at(index)->deleteLater();
    mTransfers.remove(index);
    endRemoveRows();
}

QString TransferTableModel::getStateString(TransferState state) const
{
    switch (state) {
    case TransferState::Idle : return tr("Ready");
    case TransferState::Waiting : return tr("Waiting");
    case TransferState::Disconnected : return tr("Disconnected");
    case TransferState::Paused : return tr("Paused");
    case TransferState::Cancelled : return tr("Cancelled");
    case TransferState::Transfering : return tr("Transferring");
    case TransferState::Finish : return tr("Completed");
    }

    return QString();
}

QColor TransferTableModel::getStateColor(TransferState state) const
{
    switch (state) {
    case TransferState::Idle : return QColor("#64748B");
    case TransferState::Waiting : return QColor("#D97706");
    case TransferState::Disconnected : return QColor("#DC2626");
    case TransferState::Paused : return QColor("#D97706");
    case TransferState::Cancelled : return QColor("#DC2626");
    case TransferState::Transfering : return QColor("#2563EB");
    case TransferState::Finish : return QColor("#15803D");
    }

    return QColor();
}
