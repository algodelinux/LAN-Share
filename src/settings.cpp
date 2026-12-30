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

#include <QNetworkInterface>
#include <QHostInfo>
#include <QUuid>
#include <QSettings>
#include <QDir>
#include <QStandardPaths>

#include "settings.h"

#define DefaultBroadcastPort        56780
#define DefaultTransferPort         17116
#define DefaultBroadcastInterval    5000
#define MinBroadcastInterval        1000
#define MaxBroadcastInterval        20000
#define DefaultFileBufferSize       98304
#define MinFileBufferSize           (8 * 1024)
#define MaxFileBufferSize           (1024 * 1024)

Settings* Settings::obj = nullptr;
Settings::Settings()
{
    mThisDevice = Device();
    mThisDevice.setAddress(QHostAddress::LocalHost);
    mThisDevice.setOSName(OS_NAME);

    foreach (QHostAddress address, QNetworkInterface::allAddresses()) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol &&
                address != QHostAddress::LocalHost) {
            mThisDevice.setAddress(address);
            break;
        }
    }

    loadSettings();
}

void Settings::setDeviceName(const QString &name)
{
    mThisDevice.setName(name);
}

void Settings::setBroadcastPort(quint16 port)
{
    if (port > 0)
        mBCPort = port;
}

void Settings::setBroadcastInterval(quint16 interval)
{
    if (interval >= MinBroadcastInterval && interval <= MaxBroadcastInterval)
        mBCInterval = interval;
}

void Settings::setTransferPort(quint16 port)
{
    if (port > 0)
        mTransferPort = port;
}

void Settings::setFileBufferSize(qint32 size)
{
    if (size >= MinFileBufferSize && size <= MaxFileBufferSize)
        mFileBuffSize = size;
}

void Settings::setDownloadDir(const QString& dir)
{
    if (!dir.isEmpty() && QDir(dir).exists())
        mDownloadDir = dir;
}

void Settings::setReplaceExistingFile(bool replace)
{
    mReplaceExistingFile = replace;
}

void Settings::loadSettings()
{
    QSettings settings(SETTINGS_FILE);

    QString deviceId = settings.value("DeviceId").toString();
    if (deviceId.isEmpty()) {
        deviceId = QUuid::createUuid().toString();
        settings.setValue("DeviceId", deviceId);
    }
    mThisDevice.setId(deviceId);
    mThisDevice.setName(settings.value("DeviceName", QHostInfo::localHostName()).toString());

    const auto readPort = [&settings](const char* key, quint16 defaultValue) {
        bool ok = false;
        const qulonglong value = settings.value(key, defaultValue).toULongLong(&ok);
        return ok && value > 0 && value <= 65535 ?
                    static_cast<quint16>(value) : defaultValue;
    };
    mBCPort = readPort("BroadcastPort", DefaultBroadcastPort);
    mTransferPort = readPort("TransferPort", DefaultTransferPort);

    bool bufferOk = false;
    const qlonglong bufferSize = settings.value("FileBufferSize", DefaultFileBufferSize).toLongLong(&bufferOk);
    mFileBuffSize = bufferOk && bufferSize >= MinFileBufferSize && bufferSize <= MaxFileBufferSize ?
                static_cast<qint32>(bufferSize) : DefaultFileBufferSize;

    bool intervalOk = false;
    const uint interval = settings.value("BroadcastInterval", DefaultBroadcastInterval).toUInt(&intervalOk);
    mBCInterval = intervalOk && interval >= MinBroadcastInterval && interval <= MaxBroadcastInterval ?
                static_cast<quint16>(interval) : DefaultBroadcastInterval;

    QString downloadDir = settings.value("DownloadDir", getDefaultDownloadPath()).toString();
    if (downloadDir.isEmpty())
        downloadDir = getDefaultDownloadPath();
    if (!QDir().mkpath(downloadDir) && !QDir(downloadDir).exists()) {
        downloadDir = getDefaultDownloadPath();
        QDir().mkpath(downloadDir);
    }
    mDownloadDir = downloadDir;
    mReplaceExistingFile = settings.value("ReplaceExistingFile", false).toBool();
}

QString Settings::getDefaultDownloadPath()
{
#if defined (Q_OS_WIN)
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation))
            .filePath("LANShareDownloads");
#else
    return QDir::homePath() + QDir::separator() + "LANShareDownloads";
#endif
}

void Settings::reload()
{
    loadSettings();
}

void Settings::saveSettings()
{
    QSettings settings(SETTINGS_FILE);
    settings.setValue("DeviceId", mThisDevice.getId());
    settings.setValue("DeviceName", mThisDevice.getName());
    settings.setValue("BroadcastPort", mBCPort);
    settings.setValue("TransferPort", mTransferPort);
    settings.setValue("FileBufferSize", mFileBuffSize);
    settings.setValue("DownloadDir", mDownloadDir);
    settings.setValue("BroadcastInterval", mBCInterval);
    settings.setValue("ReplaceExistingFile", mReplaceExistingFile);
}

void Settings::reset()
{
    mThisDevice.setName(QHostInfo::localHostName());
    mBCPort = DefaultBroadcastPort;
    mTransferPort = DefaultTransferPort;
    mBCInterval = DefaultBroadcastInterval;
    mFileBuffSize = DefaultFileBufferSize;
    mDownloadDir = getDefaultDownloadPath();
    QDir().mkpath(mDownloadDir);
    mReplaceExistingFile = false;
}

quint16 Settings::getBroadcastPort() const
{
    return mBCPort; 
}

quint16 Settings::getTransferPort() const
{
    return mTransferPort;
}

quint16 Settings::getBroadcastInterval() const
{
    return mBCInterval;
}

qint32 Settings::getFileBufferSize() const 
{ 
    return mFileBuffSize; 
}

QString Settings::getDownloadDir() const
{
    return mDownloadDir;
}

Device Settings::getMyDevice() const
{
    return mThisDevice;
}

QString Settings::getDeviceId() const
{
    return mThisDevice.getId();
}

QString Settings::getDeviceName() const
{
    return mThisDevice.getName();
}

QHostAddress Settings::getDeviceAddress() const
{
    return mThisDevice.getAddress();
}

bool Settings::getReplaceExistingFile() const
{
    return mReplaceExistingFile;
}

