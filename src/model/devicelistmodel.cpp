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

#include <QPixmap>

#include "devicelistmodel.h"
#include "settings.h"

DeviceListModel::DeviceListModel(DeviceBroadcaster* deviceBC, QObject* parent)
    : QAbstractListModel(parent)
{
    mDBC = deviceBC;
    if (!mDBC) {
        mDBC = new DeviceBroadcaster(this);
    }

    connect(mDBC, &DeviceBroadcaster::broadcastReceived, this, &DeviceListModel::onBCReceived);
}

void DeviceListModel::onBCReceived(const Device &fromDevice)
{
    const QString id = fromDevice.getId();
    if (!fromDevice.isValid() || id == Settings::instance()->getMyDevice().getId())
        return;

    for (int i = 0; i < mDevices.size(); ++i) {
        const Device& current = mDevices.at(i);
        if (current.getId() == id) {
            if (current.getName() != fromDevice.getName() ||
                current.getOSName() != fromDevice.getOSName() ||
                current.getAddress() != fromDevice.getAddress()) {
                mDevices[i] = fromDevice;
                const QModelIndex deviceIndex = index(i, 0);
                emit dataChanged(deviceIndex, deviceIndex,
                                 {Qt::DisplayRole, Qt::ToolTipRole, Qt::DecorationRole});
            }
            return;
        }
    }

    beginInsertRows(QModelIndex(), mDevices.size(), mDevices.size());
    mDevices.push_back(fromDevice);
    endInsertRows();
}

QVector<Device> DeviceListModel::getDevices() const
{
    return mDevices;
}

void DeviceListModel::setDevices(const QVector<Device> &devices)
{
    beginResetModel();
    mDevices = devices;
    endResetModel();
}


QVariant DeviceListModel::data(const QModelIndex &index, int role) const
{
    if (index.isValid() && index.row() >= 0 && index.row() < mDevices.size() && index.column() == 0) {
        Device dev = mDevices[index.row()];
        switch (role) {
        case Qt::DisplayRole : {
            return dev.getName() + "  (" + dev.getOSName() + ")";
        }
        case Qt::ToolTipRole : {
            QString str = dev.getId().toHtmlEscaped() + "<br>" +
                          dev.getName().toHtmlEscaped() + " (" + dev.getOSName().toHtmlEscaped() + ")<br>" +
                          dev.getAddress().toString().toHtmlEscaped();
            return str;
        }
        case Qt::DecorationRole : {
            QString os = dev.getOSName();
            if (os == "Linux") {
                return QPixmap(":/img/linux.png");
            } else if (os == "Windows") {
                return QPixmap(":/img/windows.png");
            } else if (os == "Mac OSX") {
                return QPixmap(":/img/osx.png");
            }
        }
        }

    }

    return QVariant();
}

int DeviceListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : mDevices.size();
}

void DeviceListModel::refresh()
{
    beginResetModel();
    mDevices.clear();
    endResetModel();
    if (mDBC)
        mDBC->sendBroadcast();
}

Device DeviceListModel::device(int index) const
{
    if (index < 0 || index >= mDevices.size()) {
        return Device();
    }

    return mDevices.at(index);
}

Device DeviceListModel::device(const QString &id) const
{
    for (Device dev : mDevices) {
        if (dev.getId() == id) {
            return dev;
        }
    }

    return Device();
}

Device DeviceListModel::device(const QHostAddress &address) const
{
    for (Device dev : mDevices) {
        if (dev.getAddress() == address) {
            return dev;
        }
    }

    return Device();
}
