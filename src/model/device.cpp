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

#include "device.h"

Device::Device(const QString &id, const QString &name, const QString &osName, const QHostAddress &addr,
               Protocol protocol, quint16 transferPort)
: mId{id}, mName{name}, mOSName{osName}, mAddress{addr}, mProtocol{protocol}, mTransferPort{transferPort}
{
}

bool Device::isValid() const
{
    return (mId != "" && mName != "" && mOSName != "" && mAddress != QHostAddress::Null);
}

void Device::setId(const QString& id)
{
    mId = id;
}

void Device::setName(const QString& name)
{
    mName = name;
}

void Device::setAddress(const QHostAddress& address)
{
    mAddress = address;
}

void Device::setOSName(const QString& osName)
{
    mOSName = osName;
}

void Device::setProtocol(Protocol protocol)
{
    mProtocol = protocol;
}

void Device::setTransferPort(quint16 port)
{
    mTransferPort = port;
}

bool Device::operator==(const Device& other) const
{
    return mId == other.getId() && mName == other.getName() && mAddress == other.getAddress() &&
           mProtocol == other.getProtocol() && mTransferPort == other.getTransferPort();
}

bool Device::operator!=(const Device& other) const
{
    return !((*this) == other);
}
