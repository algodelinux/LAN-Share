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

#include "devicebroadcaster.h"
#include "settings.h"

#include <cassert>
#include <QHostInfo>
#include <QtEndian>

DeviceBroadcaster::DeviceBroadcaster(QObject *parent)
    : DeviceBroadcaster(Settings::instance()->getBroadcastPort(), Device::DefaultDuktoPort, parent)
{
}

DeviceBroadcaster::DeviceBroadcaster(quint16 broadcastPort, quint16 duktoPort, QObject *parent)
    : QObject(parent)
{
    connect(&mTimer, &QTimer::timeout, this, &DeviceBroadcaster::sendBroadcast);
    connect(&mUdpSock, &QUdpSocket::readyRead, this, &DeviceBroadcaster::processBroadcast);
    connect(&mDuktoUdpSock, &QUdpSocket::readyRead, this, &DeviceBroadcaster::processDuktoBroadcast);

    mUdpSock.bind(QHostAddress::AnyIPv4, broadcastPort,
                  QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    mDuktoUdpSock.bind(QHostAddress::AnyIPv4, duktoPort,
                       QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
}

quint16 DeviceBroadcaster::broadcastPort() const
{
    return mUdpSock.localPort();
}

quint16 DeviceBroadcaster::duktoPort() const
{
    return mDuktoUdpSock.localPort();
}

void DeviceBroadcaster::start()
{
    sendBroadcast();
    if (!mTimer.isActive())
        mTimer.start(Settings::instance()->getBroadcastInterval());
}

void DeviceBroadcaster::sendBroadcast()
{
    const quint16 port = broadcastPort();
    Device dev = Settings::instance()->getMyDevice();
    QJsonObject obj(QJsonObject::fromVariantMap({
                                                    {"id", dev.getId()},
                                                    {"name", dev.getName()},
                                                    {"os", dev.getOSName()},
                                                    {"port", port}
                                                }));

    QVector<QHostAddress> addresses = getBroadcastAddressFromInterfaces();
    QByteArray data(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    foreach (QHostAddress address, addresses) {
        mUdpSock.writeDatagram(data, address, port);
    }
    sendDuktoBroadcast();
}

void DeviceBroadcaster::processBroadcast()
{
    while (mUdpSock.hasPendingDatagrams()) {
        QByteArray data;

        qint64 datagramSize = mUdpSock.pendingDatagramSize();
        assert(datagramSize <= std::numeric_limits<int>::max());

        data.resize(static_cast<int>(datagramSize));
        QHostAddress sender;

        mUdpSock.readDatagram(data.data(), data.size(), &sender);

        QJsonObject obj = QJsonDocument::fromJson(data).object();
        if (obj.keys().length() == 4) {
            Device device{obj.value("id").toString(), obj.value("name").toString(),
                          obj.value("os").toString(), sender, Device::Protocol::LanShare,
                          Settings::instance()->getTransferPort()};
            if (device.isValid() && obj.value("port").toVariant().value<quint16>() == broadcastPort())
                emit broadcastReceived(device);
        }
    }
}

QString DeviceBroadcaster::duktoSignature() const
{
    const Device device = Settings::instance()->getMyDevice();
    return QStringLiteral("%1 at %2 (%3)").arg(device.getName(), QHostInfo::localHostName(),
                                                device.getOSName());
}

void DeviceBroadcaster::sendDuktoBroadcast()
{
    QVector<quint16> ports;
    if (duktoPort() != 0)
        ports.append(duktoPort());
    for (const Device& device : mDuktoDevices) {
        if (device.getTransferPort() != 0 && !ports.contains(device.getTransferPort()))
            ports.append(device.getTransferPort());
    }

    const QVector<QHostAddress> addresses = getBroadcastAddressFromInterfaces();
    for (const QHostAddress& address : addresses) {
        for (quint16 port : ports)
            sendDuktoHello(address, port, true);
    }
}

bool DeviceBroadcaster::sendDuktoHello(const QHostAddress& target, quint16 port, bool broadcast)
{
    const quint16 localPort = duktoPort();
    if (localPort == 0 || port == 0)
        return false;

    const bool withPort = localPort != Device::DefaultDuktoPort;
    quint8 type = 0;
    if (broadcast)
        type = withPort ? 0x04 : 0x01;
    else
        type = withPort ? 0x05 : 0x02;

    QByteArray data;
    data.append(static_cast<char>(type));
    if (withPort) {
        const quint16 littleEndianPort = qToLittleEndian(localPort);
        data.append(reinterpret_cast<const char*>(&littleEndianPort), sizeof(littleEndianPort));
    }
    data.append(duktoSignature().toUtf8());
    return mDuktoUdpSock.writeDatagram(data, target, port) == data.size();
}

Device DeviceBroadcaster::deviceFromDuktoSignature(const QHostAddress& address,
                                                    const QString& signature,
                                                    quint16 transferPort) const
{
    QString name = signature;
    QString osName = QStringLiteral("Dukto");
    QString base = signature;
    if (signature.endsWith(')')) {
        const int osStart = signature.lastIndexOf(QStringLiteral(" ("));
        if (osStart > 0) {
            osName = signature.mid(osStart + 2, signature.size() - osStart - 3);
            base = signature.left(osStart);
        }
    }
    const int at = base.lastIndexOf(QStringLiteral(" at "));
    if (at > 0)
        name = base.left(at);
    else
        name = base;
    if (name.isEmpty())
        name = signature;
    if (osName.isEmpty())
        osName = QStringLiteral("Dukto");

    const QString id = QStringLiteral("dukto:%1:%2").arg(address.toString(), signature);
    return Device(id, name, osName, address, Device::Protocol::Dukto, transferPort);
}

void DeviceBroadcaster::processDuktoBroadcast()
{
    while (mDuktoUdpSock.hasPendingDatagrams()) {
        const qint64 datagramSize = mDuktoUdpSock.pendingDatagramSize();
        if (datagramSize <= 0 || datagramSize > 64 * 1024) {
            mDuktoUdpSock.readDatagram(nullptr, 0);
            continue;
        }

        QByteArray data;
        data.resize(static_cast<int>(datagramSize));
        QHostAddress sender;
        quint16 senderPort = 0;
        mDuktoUdpSock.readDatagram(data.data(), data.size(), &sender, &senderPort);
        Q_UNUSED(senderPort);

        const quint8 type = static_cast<quint8>(data.at(0));
        if (type == 0x03) {
            const auto it = mDuktoDevices.find(sender);
            if (it != mDuktoDevices.end()) {
                const Device device = it.value();
                mDuktoDevices.erase(it);
                emit broadcastRemoved(device);
            }
            continue;
        }

        const bool broadcast = type == 0x01 || type == 0x04;
        const bool unicast = type == 0x02 || type == 0x05;
        if (!broadcast && !unicast)
            continue;

        int offset = 1;
        quint16 transferPort = Device::DefaultDuktoPort;
        if (type == 0x04 || type == 0x05) {
            if (data.size() < 3)
                continue;
            transferPort = qFromLittleEndian<quint16>(
                        reinterpret_cast<const uchar*>(data.constData() + 1));
            offset = 3;
            if (transferPort == 0)
                continue;
        }

        const QString signature = QString::fromUtf8(data.mid(offset));
        if (signature.isEmpty() || signature.size() > 4096 || signature.contains(QChar(0)) ||
            signature == duktoSignature())
            continue;

        const Device device = deviceFromDuktoSignature(sender, signature, transferPort);
        if (broadcast)
            sendDuktoHello(sender, transferPort, false);

        const bool changed = !mDuktoDevices.contains(sender) || mDuktoDevices.value(sender) != device;
        mDuktoDevices.insert(sender, device);
        if (changed)
            emit broadcastReceived(device);
    }
}

QVector<QHostAddress> DeviceBroadcaster::getBroadcastAddressFromInterfaces()
{
    QVector<QHostAddress> addresses;
    foreach (QNetworkInterface iface, QNetworkInterface::allInterfaces()) {
        if (!iface.flags().testFlag(QNetworkInterface::IsUp) ||
            !iface.flags().testFlag(QNetworkInterface::CanBroadcast))
            continue;
        foreach (QNetworkAddressEntry addressEntry, iface.addressEntries()) {
            if (addressEntry.ip().protocol() == QAbstractSocket::IPv4Protocol &&
                !addressEntry.broadcast().isNull())
                addresses.push_back(addressEntry.broadcast());
        }
    }
    return addresses;
}
