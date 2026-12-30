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

#include "transferserver.h"

#include "settings.h"

TransferServer::TransferServer(DeviceListModel* devList, QObject *parent) : QObject(parent)
{
    mDevList = devList;
    mServer = new QTcpServer(this);
    mDuktoServer = new QTcpServer(this);
    connect(mServer, &QTcpServer::newConnection, this, &TransferServer::onNewConnection);
    connect(mDuktoServer, &QTcpServer::newConnection, this, &TransferServer::onNewDuktoConnection);
}

bool TransferServer::listen(const QHostAddress &addr)
{
    return listen(addr, Settings::instance()->getTransferPort(), Device::DefaultDuktoPort);
}

bool TransferServer::listen(const QHostAddress &addr, quint16 lanSharePort, quint16 duktoPort)
{
    const bool lanShareListening = mServer->listen(addr, lanSharePort);
    bool duktoListening = false;
    if (lanSharePort != duktoPort || lanSharePort == 0)
        duktoListening = mDuktoServer->listen(addr, duktoPort);
    return lanShareListening && duktoListening;
}

quint16 TransferServer::transferPort() const
{
    return mServer->serverPort();
}

quint16 TransferServer::duktoTransferPort() const
{
    return mDuktoServer->serverPort();
}

void TransferServer::onNewConnection()
{
    while (mServer->hasPendingConnections()) {
        QTcpSocket* socket = mServer->nextPendingConnection();
        if (!socket)
            continue;
        Device dev = mDevList->device(socket->peerAddress(), Device::Protocol::LanShare);
        Receiver* rec = new Receiver(dev, socket);
        emit newReceiverAdded(rec);
        rec->start();
    }
}

void TransferServer::onNewDuktoConnection()
{
    while (mDuktoServer->hasPendingConnections()) {
        QTcpSocket* socket = mDuktoServer->nextPendingConnection();
        if (!socket)
            continue;
        Device dev = mDevList->device(socket->peerAddress(), Device::Protocol::Dukto);
        if (!dev.isValid()) {
            const QString address = socket->peerAddress().toString();
            dev = Device(QStringLiteral("dukto:%1").arg(address), address, QStringLiteral("Dukto"),
                         socket->peerAddress(), Device::Protocol::Dukto, mDuktoServer->serverPort());
        }
        Receiver* rec = new Receiver(dev, socket, Device::Protocol::Dukto);
        emit newReceiverAdded(rec);
        rec->start();
    }
}
