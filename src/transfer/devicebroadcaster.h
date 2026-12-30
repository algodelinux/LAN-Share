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

#ifndef DEVICEBROADCASTER_H
#define DEVICEBROADCASTER_H

#include <QObject>
#include <QTimer>
#include <QtNetwork>

#include "model/device.h"

/*
 * DeviceBroadcaster digunakan untuk membroadcast Device,
 * dengan mengirim packet data berisi informasi Device menggunakan
 * protokol UDP
 */
class DeviceBroadcaster : public QObject
{
    Q_OBJECT

public:
    explicit DeviceBroadcaster(QObject *parent = nullptr);
    DeviceBroadcaster(quint16 broadcastPort, quint16 duktoPort, QObject *parent = nullptr);

    quint16 broadcastPort() const;
    quint16 duktoPort() const;

Q_SIGNALS:
    void broadcastReceived(const Device& fromDevice);
    void broadcastRemoved(const Device& fromDevice);

public Q_SLOTS:
    void start();
    void sendBroadcast();

private Q_SLOTS:
    void processBroadcast();
    void processDuktoBroadcast();

private:
    QVector<QHostAddress> getBroadcastAddressFromInterfaces();
    QString duktoSignature() const;
    void sendDuktoBroadcast();
    bool sendDuktoHello(const QHostAddress& target, quint16 port, bool broadcast);
    Device deviceFromDuktoSignature(const QHostAddress& address, const QString& signature,
                                    quint16 transferPort) const;

    QTimer mTimer;
    QUdpSocket mUdpSock;
    QUdpSocket mDuktoUdpSock;
    QHash<QHostAddress, Device> mDuktoDevices;
};

#endif // DEVICEBROADCASTER_H
