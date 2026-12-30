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

#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFileInfo>
#include <QtDebug>
#include <QtEndian>

#include "settings.h"
#include "sender.h"

Sender::Sender(const Device& receiver, const QString& folderName, const QString& filePath, QObject* parent)
    : Transfer(nullptr, parent), mReceiverDev(receiver), mFilePath(filePath), mFolderName(folderName)
{
    mFileSize = -1;
    mBytesRemaining = -1;

    mFileBuffSize = Settings::instance()->getFileBufferSize();
    mFileBuff.resize(mFileBuffSize);

    mCancelled = false;
    mPaused = false;
    mPausedByReceiver = false;
    mIsHeaderSent = false;

    mInfo->setTransferType(TransferType::Upload);
    mInfo->setPeer(receiver);
}

bool Sender::start()
{
    if (mFile || mSocket)
        return false;

    mInfo->setFilePath(mFilePath);
    mFile = new QFile(mFilePath, this);
    bool ok = mFile->open(QIODevice::ReadOnly);
    if (ok) {
        mFileSize = mFile->size();
        mInfo->setDataSize(mFileSize);
        mBytesRemaining = mFileSize;
        emit mInfo->fileOpened();
    }

    if (ok) {
        QHostAddress receiverAddress = mReceiverDev.getAddress();
        quint16 receiverPort = mReceiverDev.getTransferPort();
        if (receiverPort == 0) {
            receiverPort = isDukto() ? Device::DefaultDuktoPort : Settings::instance()->getTransferPort();
        }
        setSocket(new QTcpSocket(this));
        mSocket->connectToHost(receiverAddress, receiverPort, QAbstractSocket::ReadWrite);
        mInfo->setState(TransferState::Waiting);

        connect(mSocket, &QTcpSocket::bytesWritten, this, &Sender::onBytesWritten);
        connect(mSocket, &QTcpSocket::connected, this, &Sender::onConnected);
        connect(mSocket, &QTcpSocket::disconnected, this, &Sender::onDisconnected);
        connect(mSocket, &QTcpSocket::errorOccurred, this, &Sender::onSocketError);
    }

    return ok && mSocket;
}

void Sender::resume()
{
    if (mInfo->canResume()) {
        mInfo->setState(mInfo->getLastState());
        mPaused = false;
        if (mSocket && mSocket->state() == QAbstractSocket::ConnectedState) {
            if (mIsHeaderSent)
                sendData();
            else
                onConnected();
        }
    }
}

void Sender::pause()
{
    if (mInfo->canPause()) {
        mInfo->setState(TransferState::Paused);
        mPaused = true;
    }
}

void Sender::cancel()
{
    if (mInfo->canCancel()) {
        mCancelled = true;
        if (mFile)
            mFile->close();
        if (!isDukto() && mSocket && mSocket->state() == QAbstractSocket::ConnectedState)
            writePacket(0, PacketType::Cancel, QByteArray());
        mInfo->setState(TransferState::Cancelled);
        mInfo->setProgress(0);
        if (mSocket) {
            if (isDukto() || mSocket->state() == QAbstractSocket::ConnectingState)
                mSocket->abort();
            else
                mSocket->disconnectFromHost();
        }
    }
}

bool Sender::isDukto() const
{
    return mReceiverDev.getProtocol() == Device::Protocol::Dukto;
}

void Sender::onReadyRead()
{
    if (isDukto()) {
        if (mSocket)
            mSocket->readAll();
        return;
    }
    Transfer::onReadyRead();
}

void Sender::onConnected()
{
    if (mCancelled) {
        mSocket->abort();
        return;
    }
    if (mPaused)
        return;

    mInfo->setState(TransferState::Transfering);
    if (isDukto())
        sendDuktoHeader();
    else
        sendHeader();
    if (mInfo->getState() == TransferState::Disconnected)
        return;
    if (mBytesRemaining <= 0)
        finish();
}

void Sender::onDisconnected()
{
    const TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;
    if (mFile)
        mFile->close();
    mInfo->setState(TransferState::Disconnected);
    emit mInfo->errorOcurred(tr("Receiver disconnected"));
}

void Sender::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error);

    const TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;
    if (mFile)
        mFile->close();
    mInfo->setState(TransferState::Disconnected);
    emit mInfo->errorOcurred(mSocket->errorString());
}

void Sender::onBytesWritten(qint64 bytes)
{
    Q_UNUSED(bytes);

    const TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;
    if (isDukto() && mDuktoFinishPending) {
        finish();
        return;
    }
    if (mSocket && !mSocket->bytesToWrite())
        sendData();
}

void Sender::finish()
{
    mFile->close();
    if (isDukto()) {
        if (mSocket && mSocket->bytesToWrite() > 0) {
            mDuktoFinishPending = true;
            return;
        }
        mDuktoFinishPending = false;
        mInfo->setProgress(100);
        mInfo->setState(TransferState::Finish);
        if (mSocket)
            mSocket->disconnectFromHost();
        emit mInfo->done();
        return;
    }
    writePacket(0, PacketType::Finish, QByteArray());
    mInfo->setProgress(100);
    mInfo->setState(TransferState::Finish);
    emit mInfo->done();
}

void Sender::sendData()
{
    if (!mBytesRemaining || mCancelled || mPausedByReceiver || mPaused || !mFile ||
        !mFile->isOpen() || !mSocket || mSocket->state() != QAbstractSocket::ConnectedState ||
        mSocket->bytesToWrite() > 0)
        return;

    if (mBytesRemaining < mFileBuffSize) {
        mFileBuff.resize(mBytesRemaining);
        mFileBuffSize = mFileBuff.size();
    }

    qint64 bytesRead = mFile->read(mFileBuff.data(), mFileBuffSize);
    if (bytesRead <= 0) {
        emit mInfo->errorOcurred(tr("Error while reading file."));
        mInfo->setState(TransferState::Disconnected);
        if (mSocket)
            mSocket->disconnectFromHost();
        return;
    }

    mBytesRemaining -= bytesRead;
    if (mBytesRemaining < 0)
        mBytesRemaining = 0;

    if (mFileSize > 0)
        mInfo->setProgress( (int) ((mFileSize-mBytesRemaining) * 100 / mFileSize) );

    const QByteArray data = mFileBuff.left(static_cast<int>(bytesRead));
    if (isDukto())
        mSocket->write(data);
    else
        writePacket(static_cast<qint32>(bytesRead), PacketType::Data, data);

    if (!mBytesRemaining) {
        finish();
    }
}

void Sender::sendHeader()
{
    QString fName = QDir(mFile->fileName()).dirName();

    QJsonObject obj( QJsonObject::fromVariantMap({
                                    {"name", fName},
                                    {"folder", mFolderName },
                                    {"size", mFileSize}
                                }));

    QByteArray headerData( QJsonDocument(obj).toJson() );

    writePacket(headerData.size(), PacketType::Header, headerData);
    mIsHeaderSent = true;
}

void Sender::sendDuktoHeader()
{
    QString folderName = mFolderName;
    folderName.replace('\\', '/');
    const QString fileName = QFileInfo(mFilePath).fileName();
    const QString elementName = folderName.isEmpty() ? fileName : folderName + "/" + fileName;
    const QStringList components = elementName.split('/', Qt::KeepEmptyParts);
    bool valid = !elementName.isEmpty() && elementName.size() <= 64 * 1024 &&
                 !elementName.startsWith('/') && !QDir::isAbsolutePath(elementName);
    for (const QString& component : components) {
        if (component.isEmpty() || component == "." || component == ".." || component.contains(':'))
            valid = false;
    }
    if (!valid) {
        if (mFile)
            mFile->close();
        mInfo->setState(TransferState::Disconnected);
        emit mInfo->errorOcurred(tr("Invalid file path"));
        if (mSocket)
            mSocket->disconnectFromHost();
        return;
    }

    const qint64 totalElements = qToLittleEndian<qint64>(1);
    const qint64 totalSize = qToLittleEndian<qint64>(mFileSize);
    const qint64 elementSize = qToLittleEndian<qint64>(mFileSize);
    QByteArray header;
    header.append(reinterpret_cast<const char*>(&totalElements), sizeof(totalElements));
    header.append(reinterpret_cast<const char*>(&totalSize), sizeof(totalSize));
    header.append(elementName.toUtf8());
    header.append('\0');
    header.append(reinterpret_cast<const char*>(&elementSize), sizeof(elementSize));
    mSocket->write(header);
    mIsHeaderSent = true;
}

void Sender::processCancelPacket(QByteArray& data)
{
    Q_UNUSED(data);

    mCancelled = true;
    if (mFile)
        mFile->close();
    clearReadBuffer();
    mInfo->setState(TransferState::Cancelled);
    mInfo->setProgress(0);
    mSocket->disconnectFromHost();
}

void Sender::processPausePacket(QByteArray& data)
{
    Q_UNUSED(data);

    mPausedByReceiver = true;
}

void Sender::processResumePacket(QByteArray& data)
{
    Q_UNUSED(data);
    
    mPausedByReceiver = false;
    if (mIsHeaderSent)
        sendData();
    else
        sendHeader();
}

