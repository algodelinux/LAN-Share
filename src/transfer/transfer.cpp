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

#include "transfer.h"

namespace {
constexpr int PacketHeaderSize = sizeof(qint32) + sizeof(PacketType);
constexpr qint32 MaxPacketDataSize = 1024 * 1024;

bool isFinalState(TransferState state)
{
    return state == TransferState::Finish || state == TransferState::Cancelled ||
           state == TransferState::Disconnected;
}

bool isValidPacketType(PacketType type)
{
    switch (type) {
    case PacketType::Header:
    case PacketType::Data:
    case PacketType::Finish:
    case PacketType::Cancel:
    case PacketType::Pause:
    case PacketType::Resume:
        return true;
    }
    return false;
}
}

Transfer::Transfer(QTcpSocket* socket, QObject* parent)
    : QObject(parent), mFile(nullptr), mSocket(nullptr)
{
    mInfo = new TransferInfo(this, this);
    setSocket(socket);
}

void Transfer::resume()
{
    
}

void Transfer::pause()
{
    
}

void Transfer::cancel()
{
    
}

void Transfer::onReadyRead()
{
    if (!mSocket)
        return;
    if (isFinalState(mInfo->getState())) {
        clearReadBuffer();
        return;
    }

    mBuff.append(mSocket->readAll());
    while (mBuff.size() >= PacketHeaderSize) {
        qint32 packetSize = 0;
        memcpy(&packetSize, mBuff.constData(), sizeof(packetSize));
        if (packetSize < 0 || packetSize > MaxPacketDataSize) {
            clearReadBuffer();
            mSocket->disconnectFromHost();
            return;
        }

        const qint32 totalPacketSize = PacketHeaderSize + packetSize;
        if (mBuff.size() < totalPacketSize)
            break;

        const PacketType type = static_cast<PacketType>(mBuff.at(sizeof(packetSize)));
        if (!isValidPacketType(type)) {
            clearReadBuffer();
            mSocket->disconnectFromHost();
            return;
        }

        QByteArray data = mBuff.mid(PacketHeaderSize, packetSize);
        mBuff.remove(0, totalPacketSize);
        processPacket(data, type);
        if (isFinalState(mInfo->getState())) {
            clearReadBuffer();
            return;
        }
    }
}

void Transfer::writePacket(qint32 packetDataSize, PacketType type, const QByteArray &data)
{
    if (mSocket) {
        mSocket->write(reinterpret_cast<const char*>(&packetDataSize), sizeof(packetDataSize));
        mSocket->write(reinterpret_cast<const char*>(&type), sizeof(type));
        mSocket->write(data);
    }
}

void Transfer::processPacket(QByteArray &data, PacketType type)
{
    switch (type) {
    case PacketType::Header : processHeaderPacket(data); break;
    case PacketType::Data : processDataPacket(data); break;
    case PacketType::Finish : processFinishPacket(data); break;
    case PacketType::Cancel : processCancelPacket(data); break;
    case PacketType::Pause : processPausePacket(data); break;
    case PacketType::Resume : processResumePacket(data); break;
    }
}

void Transfer::processHeaderPacket(QByteArray& data)
{
    Q_UNUSED(data);
}

void Transfer::processDataPacket(QByteArray& data)
{
    Q_UNUSED(data);
}

void Transfer::processFinishPacket(QByteArray& data)
{
    Q_UNUSED(data);
}

void Transfer::processCancelPacket(QByteArray& data)
{
    Q_UNUSED(data);
}

void Transfer::processPausePacket(QByteArray& data)
{
    Q_UNUSED(data);
}

void Transfer::processResumePacket(QByteArray& data)
{
    Q_UNUSED(data);
}


void Transfer::clearReadBuffer()
{
    mBuff.clear();
}

void Transfer::setSocket(QTcpSocket *socket)
{
    if (socket) {
        mSocket = socket;
        connect(mSocket, &QTcpSocket::readyRead, this, &Transfer::onReadyRead);
    }
}

