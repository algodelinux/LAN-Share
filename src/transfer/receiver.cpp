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
#include <QtEndian>
#include <algorithm>
#include <cmath>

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

bool isSafeDuktoElementName(const QString& elementName)
{
    if (elementName.isEmpty() || elementName.size() > 64 * 1024 ||
        elementName.contains(QChar(0)))
        return false;
    QString normalized = elementName;
    normalized.replace('\\', '/');
    if (normalized.startsWith('/') || QDir::isAbsolutePath(normalized))
        return false;
    const QStringList components = normalized.split('/', Qt::KeepEmptyParts);
    for (const QString& component : components) {
        if (component.isEmpty() || component == "." || component == ".." || component.contains(':'))
            return false;
    }
    return true;
}
}

Receiver::Receiver(const Device& sender, QTcpSocket* socket, QObject* parent)
    : Receiver(sender, socket, Device::Protocol::LanShare, parent)
{
}

Receiver::Receiver(const Device& sender, QTcpSocket* socket, Device::Protocol protocol, QObject* parent)
    : Transfer(socket, parent), mSenderDev(sender), mProtocol(protocol), mFileSize(0), mBytesRead(0)
{
    mInfo->setState(TransferState::Waiting);
    connect(mSocket, &QTcpSocket::disconnected, this, &Receiver::onDisconnected);

    mInfo->setTransferType(TransferType::Download);
    mInfo->setPeer(sender);
}

void Receiver::start()
{
    if (!mSocket)
        return;
    if (mProtocol == Device::Protocol::Dukto)
        processDuktoData();
    else if (mSocket->bytesAvailable() > 0)
        onReadyRead();
}

void Receiver::onReadyRead()
{
    if (mProtocol == Device::Protocol::Dukto) {
        if (mInfo->getState() != TransferState::Paused)
            processDuktoData();
        return;
    }
    Transfer::onReadyRead();
}

void Receiver::resume()
{
    if (mInfo->canResume()) {
        mInfo->setState(mInfo->getLastState());
        if (mProtocol == Device::Protocol::Dukto)
            start();
        else
            writePacket(0, PacketType::Resume, QByteArray());
    }
}

void Receiver::pause()
{
    if (mInfo->canPause()) {
        mInfo->setState(TransferState::Paused);
        if (mProtocol != Device::Protocol::Dukto)
            writePacket(0, PacketType::Pause, QByteArray());
    }
}

void Receiver::cancel()
{
    if (mInfo->canCancel()) {
        mInfo->setState(TransferState::Cancelled);
        mInfo->setProgress(0);
        clearReadBuffer();
        mDuktoBuff.clear();
        if (mProtocol != Device::Protocol::Dukto)
            writePacket(0, PacketType::Cancel, QByteArray());
        if (mFile) {
            mFile->close();
            mFile->remove();
        }
        if (mSocket) {
            if (mProtocol == Device::Protocol::Dukto)
                mSocket->abort();
            else
                mSocket->disconnectFromHost();
        }
    }
}

void Receiver::onDisconnected()
{
    const TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;
    failTransfer(tr("Sender disconnected"));
}

void Receiver::failTransfer(const QString& error, bool removeFile)
{
    if (mFile) {
        mFile->close();
        if (removeFile)
            mFile->remove();
    }
    mInfo->setState(TransferState::Disconnected);
    clearReadBuffer();
    mDuktoBuff.clear();
    if (mSocket)
        mSocket->disconnectFromHost();
    emit mInfo->errorOcurred(error);
}

void Receiver::processDuktoData()
{
    if (!mSocket || mInfo->getState() == TransferState::Finish ||
        mInfo->getState() == TransferState::Cancelled ||
        mInfo->getState() == TransferState::Disconnected)
        return;
    mDuktoBuff.append(mSocket->readAll());

    while (mInfo->getState() != TransferState::Finish &&
           mInfo->getState() != TransferState::Cancelled &&
           mInfo->getState() != TransferState::Disconnected &&
           mInfo->getState() != TransferState::Paused) {
        switch (mDuktoState) {
        case DuktoState::TotalElements: {
            if (mDuktoBuff.size() < static_cast<int>(sizeof(qint64)))
                return;
            const qint64 value = qFromLittleEndian<qint64>(
                        reinterpret_cast<const uchar*>(mDuktoBuff.constData()));
            mDuktoBuff.remove(0, sizeof(qint64));
            if (value <= 0 || value > 1000000) {
                failTransfer(tr("Invalid Dukto element count"));
                return;
            }
            mDuktoSessionElements = value;
            mDuktoState = DuktoState::TotalSize;
            break;
        }
        case DuktoState::TotalSize: {
            if (mDuktoBuff.size() < static_cast<int>(sizeof(qint64)))
                return;
            const qint64 value = qFromLittleEndian<qint64>(
                        reinterpret_cast<const uchar*>(mDuktoBuff.constData()));
            mDuktoBuff.remove(0, sizeof(qint64));
            if (value < 0) {
                failTransfer(tr("Invalid Dukto session size"));
                return;
            }
            mDuktoSessionBytes = value;
            mInfo->setDataSize(value);
            mInfo->setState(TransferState::Transfering);
            mDuktoState = DuktoState::ElementName;
            break;
        }
        case DuktoState::ElementName: {
            const int terminator = mDuktoBuff.indexOf('\0');
            if (terminator < 0) {
                if (mDuktoBuff.size() > 64 * 1024)
                    failTransfer(tr("Dukto element name is too long"));
                return;
            }
            const QString name = QString::fromUtf8(mDuktoBuff.left(terminator));
            mDuktoBuff.remove(0, terminator + 1);
            if (!isSafeDuktoElementName(name)) {
                failTransfer(tr("Invalid file path"));
                return;
            }
            if (name == QStringLiteral("___DUKTO___TEXT___")) {
                failTransfer(tr("Dukto text messages are not supported"));
                return;
            }
            mDuktoElementName = name;
            mDuktoState = DuktoState::ElementSize;
            break;
        }
        case DuktoState::ElementSize: {
            if (mDuktoBuff.size() < static_cast<int>(sizeof(qint64)))
                return;
            const qint64 value = qFromLittleEndian<qint64>(
                        reinterpret_cast<const uchar*>(mDuktoBuff.constData()));
            mDuktoBuff.remove(0, sizeof(qint64));
            if (value < -1 || mDuktoSessionBytesReceived > mDuktoSessionBytes ||
                (value > 0 && value > mDuktoSessionBytes - mDuktoSessionBytesReceived)) {
                failTransfer(tr("Invalid Dukto element size"));
                return;
            }
            mDuktoElementSize = value;
            mDuktoElementBytesRead = 0;
            mDuktoElementIsDirectory = value == -1;
            mFileSize = mDuktoElementIsDirectory ? 0 : value;
            mBytesRead = 0;
            if (!prepareDuktoElement())
                return;
            mDuktoState = DuktoState::ElementData;
            if (mDuktoElementIsDirectory || mDuktoElementSize == 0) {
                completeDuktoElement();
                if (mInfo->getState() == TransferState::Finish ||
                    mInfo->getState() == TransferState::Disconnected)
                    return;
            }
            break;
        }
        case DuktoState::ElementData: {
            if (mDuktoElementIsDirectory) {
                completeDuktoElement();
                break;
            }
            const qint64 remaining = mDuktoElementSize - mDuktoElementBytesRead;
            if (remaining < 0 || !mFile || !mFile->isOpen()) {
                failTransfer(tr("Invalid Dukto file state"));
                return;
            }
            if (remaining == 0) {
                completeDuktoElement();
                break;
            }
            if (mDuktoBuff.isEmpty())
                return;

            const int chunkSize = static_cast<int>(std::min<qint64>(remaining, mDuktoBuff.size()));
            qint64 totalWritten = 0;
            while (totalWritten < chunkSize) {
                const qint64 written = mFile->write(mDuktoBuff.constData() + totalWritten,
                                                    chunkSize - totalWritten);
                if (written <= 0) {
                    failTransfer(tr("Failed to write file"));
                    return;
                }
                totalWritten += written;
            }
            mDuktoBuff.remove(0, chunkSize);
            mDuktoElementBytesRead += totalWritten;
            mDuktoSessionBytesReceived += totalWritten;
            mBytesRead += totalWritten;
            if (mDuktoSessionBytes > 0) {
                const long double progress = static_cast<long double>(mDuktoSessionBytesReceived) * 100.0L /
                                             static_cast<long double>(mDuktoSessionBytes);
                mInfo->setProgress(static_cast<int>(progress));
            }
            if (mDuktoElementBytesRead == mDuktoElementSize)
                completeDuktoElement();
            break;
        }
        }
    }
}

bool Receiver::prepareDuktoElement()
{
    auto fail = [this](const QString& error) {
        failTransfer(error);
        return false;
    };

    QString normalized = mDuktoElementName;
    normalized.replace('\\', '/');
    QStringList components = normalized.split('/', Qt::SkipEmptyParts);
    if (components.isEmpty())
        return fail(tr("Invalid file path"));

    QDir downloadDir(Settings::instance()->getDownloadDir());
    if (!QDir().mkpath(downloadDir.absolutePath()))
        return fail(tr("Failed to create download folder"));
    const QString rootPath = downloadDir.canonicalPath();
    if (rootPath.isEmpty())
        return fail(tr("Invalid file path"));

    if (mDuktoElementIsDirectory || components.size() > 1) {
        const QString originalRoot = components.first();
        QString mappedRoot = mDuktoDirectoryNames.value(originalRoot);
        if (!mDuktoDirectoryNames.contains(originalRoot)) {
            mappedRoot = originalRoot;
            if (!Settings::instance()->getReplaceExistingFile())
                mappedRoot = QFileInfo(Util::getUniqueFileName(originalRoot, rootPath)).fileName();
            mDuktoDirectoryNames.insert(originalRoot, mappedRoot);
        }
        components[0] = mappedRoot;
    }

    QString relativePath = components.join('/');
    if (!hasSafePathComponents(rootPath, relativePath))
        return fail(tr("Invalid file path"));

    if (mDuktoElementIsDirectory) {
        const QString destinationPath = QDir(rootPath).filePath(relativePath);
        if (!QDir().mkpath(destinationPath))
            return fail(tr("Failed to create download folder"));
        const QString canonicalPath = QDir(destinationPath).canonicalPath();
        if (canonicalPath.isEmpty() || !isWithinDirectory(rootPath, canonicalPath) ||
            !hasSafePathComponents(rootPath, relativePath))
            return fail(tr("Invalid file path"));
        mInfo->setFilePath(destinationPath);
        emit mInfo->fileOpened();
        return true;
    }

    QString parentRelativePath = components.mid(0, components.size() - 1).join('/');
    const QString destinationFolder = parentRelativePath.isEmpty() ? rootPath :
                                      QDir(rootPath).filePath(parentRelativePath);
    if (!QDir().mkpath(destinationFolder))
        return fail(tr("Failed to create download folder"));

    QString fileName = components.last();
    if (!Settings::instance()->getReplaceExistingFile())
        fileName = QFileInfo(Util::getUniqueFileName(fileName, destinationFolder)).fileName();
    components[components.size() - 1] = fileName;
    relativePath = components.join('/');

    const QString canonicalFolderPath = QDir(destinationFolder).canonicalPath();
    const QString destinationPath = QDir(destinationFolder).filePath(fileName);
    if (canonicalFolderPath.isEmpty() || !isWithinDirectory(rootPath, canonicalFolderPath) ||
        QFileInfo(destinationPath).isSymLink() || !hasSafePathComponents(rootPath, relativePath))
        return fail(tr("Invalid file path"));

    mFile = new QFile(destinationPath, this);
    if (!mFile->open(QIODevice::WriteOnly))
        return fail(tr("Failed to write ") + destinationPath);

    mInfo->setFilePath(destinationPath);
    emit mInfo->fileOpened();
    return true;
}

void Receiver::completeDuktoElement()
{
    if (!mDuktoElementIsDirectory) {
        if (!mFile || !mFile->isOpen() || mDuktoElementBytesRead != mDuktoElementSize) {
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
        delete mFile;
        mFile = nullptr;
    }

    mDuktoElementsReceived++;
    mDuktoElementName.clear();
    mDuktoElementSize = 0;
    mDuktoElementBytesRead = 0;
    if (mDuktoElementsReceived == mDuktoSessionElements) {
        finishDuktoSession();
        return;
    }
    if (mDuktoElementsReceived > mDuktoSessionElements) {
        failTransfer(tr("Invalid Dukto element count"));
        return;
    }
    mDuktoState = DuktoState::ElementName;
}

void Receiver::finishDuktoSession()
{
    if (mDuktoElementsReceived != mDuktoSessionElements ||
        mDuktoSessionBytesReceived != mDuktoSessionBytes || !mDuktoBuff.isEmpty()) {
        failTransfer(tr("Incomplete transfer"));
        return;
    }
    mInfo->setProgress(100);
    mInfo->setState(TransferState::Finish);
    if (mSocket)
        mSocket->disconnectFromHost();
    emit mInfo->done();
}

void Receiver::processHeaderPacket(QByteArray& data)
{
    const TransferState initialState = mInfo->getState();
    if (initialState != TransferState::Waiting &&
        !(initialState == TransferState::Paused && !mFile)) {
        failTransfer(tr("Unexpected file header"));
        return;
    }

    const QJsonDocument document = QJsonDocument::fromJson(data);
    if (!document.isObject()) {
        failTransfer(tr("Invalid file header"));
        return;
    }

    const QJsonObject obj = document.object();
    const QJsonValue sizeValue = obj.value("size");
    const QJsonValue nameValue = obj.value("name");
    const QJsonValue folderValue = obj.value("folder");
    const double size = sizeValue.toDouble();
    if (!sizeValue.isDouble() || !nameValue.isString() || !folderValue.isString() ||
        !std::isfinite(size) || size < 0 || size > 9007199254740991.0 ||
        std::floor(size) != size) {
        failTransfer(tr("Invalid file header"));
        return;
    }

    const qint64 fileSize = static_cast<qint64>(size);
    QString fileName = nameValue.toString();
    QString folderName = folderValue.toString();
    if (!isSafeFileName(fileName) || !isSafeFolderName(folderName)) {
        failTransfer(tr("Invalid file path"));
        return;
    }

    mFileSize = fileSize;
    mBytesRead = 0;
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
    if (initialState == TransferState::Paused)
        mInfo->setState(TransferState::Paused);
    emit mInfo->fileOpened();
}

void Receiver::processDataPacket(QByteArray& data)
{
    const TransferState state = mInfo->getState();
    if (state != TransferState::Transfering && state != TransferState::Paused) {
        failTransfer(tr("Unexpected data packet"));
        return;
    }
    if (!mFile || !mFile->isOpen()) {
        failTransfer(tr("File is not open"));
        return;
    }
    if (mBytesRead < 0 || mBytesRead > mFileSize || data.size() > mFileSize - mBytesRead) {
        failTransfer(tr("Invalid data packet"));
        return;
    }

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

    const TransferState state = mInfo->getState();
    if (state == TransferState::Finish || state == TransferState::Cancelled ||
        state == TransferState::Disconnected)
        return;

    mInfo->setState(TransferState::Cancelled);
    mInfo->setProgress(0);
    clearReadBuffer();
    if (mFile) {
        mFile->close();
        mFile->remove();
    }
    mSocket->disconnectFromHost();
}
