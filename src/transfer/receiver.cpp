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

#include <QJsonObject>
#include <QJsonDocument>
#include <QDir>
#include <QFileInfo>

#include "util.h"
#include "receiver.h"
#include "settings.h"

namespace {
bool isSafeFileName(const QString& fileName)
{
    return !fileName.isEmpty() && fileName != "." && fileName != ".." &&
           !fileName.contains('/') && !fileName.contains('\\') &&
           !fileName.contains(':') && !fileName.contains(QChar(0));
}

bool isSafeFolderName(const QString& folderName)
{
    if (folderName.isEmpty())
        return true;
    if (folderName.startsWith('/') || folderName.startsWith('\\') ||
        folderName.contains(QChar(0)) || QDir::isAbsolutePath(folderName))
        return false;

    QString normalized = folderName;
    normalized.replace('\\', '/');
    const QStringList components = normalized.split('/', Qt::SkipEmptyParts);
    if (components.isEmpty())
        return false;
    for (const QString& component : components) {
        if (component == "." || component == ".." || component.contains(':'))
            return false;
    }
    return true;
}

bool isWithinDirectory(const QString& directory, const QString& path)
{
    const QString cleanDirectory = QDir::cleanPath(directory);
    const QString cleanPath = QDir::cleanPath(path);
    const QString prefix = cleanDirectory.endsWith(QDir::separator()) ?
                cleanDirectory : cleanDirectory + QDir::separator();
    return cleanPath == cleanDirectory || cleanPath.startsWith(prefix);
}

bool hasSafePathComponents(const QString& rootPath, const QString& relativePath)
{
    QString normalized = relativePath;
    normalized.replace('\\', '/');
    if (normalized.isEmpty() || normalized.startsWith('/') || QDir::isAbsolutePath(normalized))
        return false;
    const QStringList components = normalized.split('/', Qt::SkipEmptyParts);
    QString currentPath = rootPath;
    for (int i = 0; i < components.size(); ++i) {
        const QString& component = components.at(i);
        if (component == "." || component == ".." || component.contains(':'))
            return false;
        currentPath = QDir(currentPath).filePath(component);
        const QFileInfo info(currentPath);
        if (info.isSymLink())
            return false;
        if (info.exists() && i + 1 < components.size() && !info.isDir())
            return false;
    }
    return true;
}
}

Receiver::Receiver(const Device& sender, QTcpSocket* socket, QObject* parent)
    : Transfer(socket, parent), mSenderDev(sender), mFileSize(0), mBytesRead(0)
{
    mInfo->setState(TransferState::Waiting);
    connect(mSocket, &QTcpSocket::disconnected, this, &Receiver::onDisconnected);

    mInfo->setTransferType(TransferType::Download);
    mInfo->setPeer(sender);
}

void Receiver::resume()
{
    if (mInfo->canResume()) {
        mInfo->setState(mInfo->getLastState());
        writePacket(0, PacketType::Resume, QByteArray());
    }
}

void Receiver::pause()
{
    if (mInfo->canPause()) {
        mInfo->setState(TransferState::Paused);
        writePacket(0, PacketType::Pause, QByteArray());
    }
}

void Receiver::cancel()
{
    if (mInfo->canCancel()) {
        mInfo->setState(TransferState::Cancelled);
        mInfo->setProgress(0);
        clearReadBuffer();
        writePacket(0, PacketType::Cancel, QByteArray());
        if (mFile) {
            mFile->close();
            mFile->remove();
        }
    }
}

void Receiver::onDisconnected()
{
    TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;
    mInfo->setState(TransferState::Disconnected);
    emit mInfo->errorOcurred(tr("Sender disconnected"));
}

void Receiver::failTransfer(const QString& error, bool removeFile)
{
    if (mFile) {
        mFile->close();
        if (removeFile)
            mFile->remove();
    }
    mInfo->setState(TransferState::Disconnected);
    emit mInfo->errorOcurred(error);
    clearReadBuffer();
    if (mSocket)
        mSocket->disconnectFromHost();
}

void Receiver::processHeaderPacket(QByteArray& data)
{
    QJsonObject obj = QJsonDocument::fromJson(data).object();
    const qint64 fileSize = obj.value("size").toVariant().value<qint64>();
    QString fileName = obj.value("name").toString();
    QString folderName = obj.value("folder").toString();
    if (fileSize < 0 || !isSafeFileName(fileName) || !isSafeFolderName(folderName)) {
        failTransfer(tr("Invalid file path"));
        return;
    }

    mFileSize = fileSize;
    mInfo->setDataSize(mFileSize);
    folderName.replace('\\', '/');

    const QString rootPath = QDir(Settings::instance()->getDownloadDir()).canonicalPath();
    const QString relativePath = folderName.isEmpty() ? fileName : folderName + "/" + fileName;
    if (rootPath.isEmpty() || !hasSafePathComponents(rootPath, relativePath)) {
        failTransfer(tr("Invalid file path"));
        return;
    }

    const QString dstFolderPath = folderName.isEmpty() ? rootPath : QDir(rootPath).filePath(folderName);
    if (!QDir().mkpath(dstFolderPath)) {
        failTransfer(tr("Failed to create download folder"));
        return;
    }

    const QString canonicalFolderPath = QDir(dstFolderPath).canonicalPath();
    if (canonicalFolderPath.isEmpty() || !isWithinDirectory(rootPath, canonicalFolderPath) ||
        !hasSafePathComponents(rootPath, relativePath)) {
        failTransfer(tr("Invalid file path"));
        return;
    }

    QString dstFilePath = QDir(dstFolderPath).filePath(fileName);
    if (!Settings::instance()->getReplaceExistingFile())
        dstFilePath = Util::getUniqueFileName(fileName, dstFolderPath);

    const QString relativeDstPath = QDir(rootPath).relativeFilePath(dstFilePath);
    const QString canonicalParentPath = QDir(QFileInfo(dstFilePath).absolutePath()).canonicalPath();
    if (QFileInfo(dstFilePath).isSymLink() || canonicalParentPath.isEmpty() ||
        !isWithinDirectory(rootPath, canonicalParentPath) ||
        !hasSafePathComponents(rootPath, relativeDstPath)) {
        failTransfer(tr("Invalid file path"));
        return;
    }

    mInfo->setFilePath(dstFilePath);
    mFile = new QFile(dstFilePath, this);
    if (!mFile->open(QIODevice::WriteOnly)) {
        failTransfer(tr("Failed to write ") + dstFilePath, false);
        return;
    }

    mInfo->setState(TransferState::Transfering);
    emit mInfo->fileOpened();
}

void Receiver::processDataPacket(QByteArray& data)
{
    const TransferState state = mInfo->getState();
    if ((state != TransferState::Transfering && state != TransferState::Paused) ||
        !mFile || !mFile->isOpen() || mBytesRead + data.size() > mFileSize)
        return;

    qint64 totalWritten = 0;
    while (totalWritten < data.size()) {
        const qint64 written = mFile->write(data.constData() + totalWritten,
                                            data.size() - totalWritten);
        if (written <= 0) {
            mBytesRead += totalWritten;
            failTransfer(tr("Failed to write file"));
            return;
        }
        totalWritten += written;
    }

    mBytesRead += totalWritten;
    if (mFileSize > 0)
        mInfo->setProgress( (int)(mBytesRead * 100 / mFileSize) );
}

void Receiver::processFinishPacket(QByteArray& data)
{
    Q_UNUSED(data);

    TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;

    if (!mFile || !mFile->isOpen() || mBytesRead != mFileSize) {
        failTransfer(tr("Incomplete transfer"));
        return;
    }

    if (!mFile->flush()) {
        failTransfer(tr("Failed to write file"));
        return;
    }
    mFile->close();
    if (mFile->error() != QFile::NoError) {
        failTransfer(tr("Failed to write file"));
        return;
    }

    mInfo->setProgress(100);
    mInfo->setState(TransferState::Finish);
    mSocket->disconnectFromHost();
    emit mInfo->done();
}

void Receiver::processCancelPacket(QByteArray& data)
{
    Q_UNUSED(data);

    mInfo->setState(TransferState::Cancelled);
    mInfo->setProgress(0);
    clearReadBuffer();
    if (mFile) {
        mFile->close();
        mFile->remove();
    }
    mSocket->disconnectFromHost();
}
