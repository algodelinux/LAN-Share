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

#ifndef RECEIVER_H
#define RECEIVER_H

#include <QHash>

#include "transfer.h"
#include "model/device.h"

class Receiver : public Transfer
{
public:
    Receiver(const Device& sender, QTcpSocket* socket, QObject* parent = nullptr);
    Receiver(const Device& sender, QTcpSocket* socket, Device::Protocol protocol,
             QObject* parent = nullptr);

    void start();

    inline Device getSender() const { return mSenderDev; }
    inline qint64 getReceivedFileSize() const { return mFileSize; }
    inline qint64 getBytesWritten() const { return mBytesRead; }

    void resume() override;
    void pause() override;
    void cancel() override;

private Q_SLOTS:
    void onReadyRead() override;
    void onDisconnected();

private:
    enum class DuktoState {
        TotalElements,
        TotalSize,
        ElementName,
        ElementSize,
        ElementData
    };

    void processDuktoData();
    bool prepareDuktoElement();
    void completeDuktoElement();
    void finishDuktoSession();
    void processHeaderPacket(QByteArray& data) override;
    void processDataPacket(QByteArray& data) override;
    void processFinishPacket(QByteArray& data) override;
    void processCancelPacket(QByteArray& data) override;
    void failTransfer(const QString& error, bool removeFile = true);

    Device mSenderDev;
    Device::Protocol mProtocol;

    qint64 mFileSize;
    qint64 mBytesRead;

    DuktoState mDuktoState{DuktoState::TotalElements};
    QByteArray mDuktoBuff;
    qint64 mDuktoSessionElements{0};
    qint64 mDuktoSessionBytes{0};
    qint64 mDuktoElementsReceived{0};
    qint64 mDuktoSessionBytesReceived{0};
    QString mDuktoElementName;
    qint64 mDuktoElementSize{0};
    qint64 mDuktoElementBytesRead{0};
    bool mDuktoElementIsDirectory{false};
    QHash<QString, QString> mDuktoDirectoryNames;
};

#endif // RECEIVER_H
