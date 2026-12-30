#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUdpSocket>
#include <QtEndian>

#include "settings.h"
#include "model/devicelistmodel.h"
#include "transfer/devicebroadcaster.h"
#include "transfer/receiver.h"
#include "transfer/sender.h"
#include "transfer/transferserver.h"

namespace {

struct TestElement {
    QString name;
    qint64 size;
    QByteArray data;
};

template<typename T>
void appendLittleEndian(QByteArray& bytes, T value)
{
    const T littleEndian = qToLittleEndian<T>(value);
    bytes.append(reinterpret_cast<const char*>(&littleEndian), sizeof(littleEndian));
}

QByteArray makeSession(const QList<TestElement>& elements)
{
    qint64 totalSize = 0;
    for (const TestElement& element : elements) {
        if (element.size > 0)
            totalSize += element.size;
    }

    QByteArray bytes;
    appendLittleEndian<qint64>(bytes, elements.size());
    appendLittleEndian<qint64>(bytes, totalSize);
    for (const TestElement& element : elements) {
        bytes.append(element.name.toUtf8());
        bytes.append('\0');
        appendLittleEndian<qint64>(bytes, element.size);
        bytes.append(element.data);
    }
    return bytes;
}

QByteArray makeLanShareFrame(PacketType type, const QByteArray& data = QByteArray())
{
    QByteArray bytes;
    const qint32 size = data.size();
    bytes.append(reinterpret_cast<const char*>(&size), sizeof(size));
    bytes.append(static_cast<char>(type));
    bytes.append(data);
    return bytes;
}

bool writeFile(const QString& path, const QByteArray& data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(data) == data.size();
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

Receiver* connectReceiver(QTcpServer& server, QTcpSocket& client, Device::Protocol protocol)
{
    if (!server.listen(QHostAddress::LocalHost, 0))
        return nullptr;
    client.connectToHost(QHostAddress::LocalHost, server.serverPort());
    if (!client.waitForConnected(1000) || !server.waitForNewConnection(1000))
        return nullptr;
    QTcpSocket* socket = server.nextPendingConnection();
    if (!socket)
        return nullptr;
    const Device device(QStringLiteral("sender"), QStringLiteral("Sender"), QStringLiteral("Linux"),
                        QHostAddress::LocalHost, protocol, server.serverPort());
    if (protocol == Device::Protocol::LanShare)
        return new Receiver(device, socket);
    return new Receiver(device, socket, protocol);
}

}

class DuktoInteropTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void senderEmitsDuktoSession();
    void senderEmitsEmptyDuktoSession();
    void receiverAcceptsFragmentedSession();
    void senderAndReceiverInteroperate();
    void transferServerAcceptsDuktoConnection();
    void receiverRejectsTraversal();
    void receiverRemovesPartialFile();
    void discoveryExchange();
    void lanShareSenderKeepsFramedProtocol();
    void lanShareReceiverKeepsFramedProtocol();
};

void DuktoInteropTest::initTestCase()
{
    qRegisterMetaType<Device>();
    Settings::instance()->setDeviceName(QStringLiteral("LANShareTest"));
    Settings::instance()->setReplaceExistingFile(false);
}

void DuktoInteropTest::senderEmitsDuktoSession()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("hello.txt"));
    QVERIFY(writeFile(path, QByteArray("abc")));

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const Device receiver(QStringLiteral("receiver"), QStringLiteral("Receiver"), QStringLiteral("Linux"),
                          QHostAddress::LocalHost, Device::Protocol::Dukto, server.serverPort());
    Sender sender(receiver, QStringLiteral("folder"), path);
    QSignalSpy doneSpy(sender.getTransferInfo(), &TransferInfo::done);
    QSignalSpy errorSpy(sender.getTransferInfo(), &TransferInfo::errorOcurred);
    QByteArray received;
    QTcpSocket* serverSocket = nullptr;
    connect(&server, &QTcpServer::newConnection, &sender, [&]() {
        serverSocket = server.nextPendingConnection();
        connect(serverSocket, &QTcpSocket::readyRead, &sender, [&]() {
            received.append(serverSocket->readAll());
        });
    });

    QVERIFY(sender.start());
    QTRY_VERIFY(doneSpy.count() == 1);
    const QByteArray expected = makeSession(QList<TestElement>{
        {QStringLiteral("folder/hello.txt"), 3, QByteArray("abc")}
    });
    QTRY_VERIFY(received.size() == expected.size());
    QCOMPARE(received, expected);
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(sender.getTransferInfo()->getState(), TransferState::Finish);
}

void DuktoInteropTest::senderEmitsEmptyDuktoSession()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("empty.dat"));
    QVERIFY(writeFile(path, QByteArray()));

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const Device receiver(QStringLiteral("receiver"), QStringLiteral("Receiver"), QStringLiteral("Linux"),
                          QHostAddress::LocalHost, Device::Protocol::Dukto, server.serverPort());
    Sender sender(receiver, QString(), path);
    QSignalSpy doneSpy(sender.getTransferInfo(), &TransferInfo::done);
    QSignalSpy errorSpy(sender.getTransferInfo(), &TransferInfo::errorOcurred);
    QByteArray received;
    QTcpSocket* serverSocket = nullptr;
    connect(&server, &QTcpServer::newConnection, &sender, [&]() {
        serverSocket = server.nextPendingConnection();
        connect(serverSocket, &QTcpSocket::readyRead, &sender, [&]() {
            received.append(serverSocket->readAll());
        });
    });

    QVERIFY(sender.start());
    QTRY_VERIFY(doneSpy.count() == 1);
    const QByteArray expected = makeSession(QList<TestElement>{
        {QStringLiteral("empty.dat"), 0, QByteArray()}
    });
    QTRY_VERIFY(received.size() == expected.size());
    QCOMPARE(received, expected);
    QCOMPARE(errorSpy.count(), 0);
}

void DuktoInteropTest::receiverAcceptsFragmentedSession()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    Settings::instance()->setDownloadDir(temp.path());
    QTcpServer server;
    QTcpSocket client;
    Receiver* receiver = connectReceiver(server, client, Device::Protocol::Dukto);
    QVERIFY(receiver != nullptr);
    QSignalSpy doneSpy(receiver->getTransferInfo(), &TransferInfo::done);
    QSignalSpy errorSpy(receiver->getTransferInfo(), &TransferInfo::errorOcurred);

    const QByteArray session = makeSession(QList<TestElement>{
        {QStringLiteral("root"), -1, QByteArray()},
        {QStringLiteral("root/sub/a.txt"), 3, QByteArray("abc")},
        {QStringLiteral("root/empty.dat"), 0, QByteArray()},
        {QStringLiteral("top.txt"), 2, QByteArray("xy")}
    });
    for (int offset = 0; offset < session.size();) {
        const int chunkSize = qMin(7, session.size() - offset);
        client.write(session.mid(offset, chunkSize));
        client.flush();
        client.waitForBytesWritten(50);
        QTest::qWait(1);
        offset += chunkSize;
    }

    QTRY_VERIFY(doneSpy.count() == 1);
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(receiver->getTransferInfo()->getState(), TransferState::Finish);
    QCOMPARE(receiver->getTransferInfo()->getProgress(), 100);
    QCOMPARE(receiver->getTransferInfo()->getDataSize(), qint64(5));
    QCOMPARE(readFile(temp.filePath(QStringLiteral("root/sub/a.txt"))), QByteArray("abc"));
    QVERIFY(QFile::exists(temp.filePath(QStringLiteral("root/empty.dat"))));
    QCOMPARE(QFileInfo(temp.filePath(QStringLiteral("root/empty.dat"))).size(), qint64(0));
    QCOMPARE(readFile(temp.filePath(QStringLiteral("top.txt"))), QByteArray("xy"));
    delete receiver;
}

void DuktoInteropTest::senderAndReceiverInteroperate()
{
    QTemporaryDir source;
    QTemporaryDir destination;
    QVERIFY(source.isValid());
    QVERIFY(destination.isValid());
    Settings::instance()->setDownloadDir(destination.path());
    const QString path = source.filePath(QStringLiteral("hello.txt"));
    QVERIFY(writeFile(path, QByteArray("payload")));

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    Receiver* receiver = nullptr;
    int receiveDone = 0;
    QString receiveError;
    connect(&server, &QTcpServer::newConnection, &server, [&]() {
        QTcpSocket* socket = server.nextPendingConnection();
        const Device device(QStringLiteral("sender"), QStringLiteral("Sender"), QStringLiteral("Linux"),
                            QHostAddress::LocalHost, Device::Protocol::Dukto, server.serverPort());
        receiver = new Receiver(device, socket, Device::Protocol::Dukto);
        connect(receiver->getTransferInfo(), &TransferInfo::done, &server, [&]() {
            receiveDone++;
        });
        connect(receiver->getTransferInfo(), &TransferInfo::errorOcurred, &server,
                [&](const QString& error) {
            receiveError = error;
        });
        receiver->start();
    });

    const Device peer(QStringLiteral("receiver"), QStringLiteral("Receiver"), QStringLiteral("Linux"),
                      QHostAddress::LocalHost, Device::Protocol::Dukto, server.serverPort());
    Sender sender(peer, QStringLiteral("root"), path);
    QSignalSpy sendDoneSpy(sender.getTransferInfo(), &TransferInfo::done);
    QSignalSpy sendErrorSpy(sender.getTransferInfo(), &TransferInfo::errorOcurred);
    QVERIFY(sender.start());
    QTRY_VERIFY(sendDoneSpy.count() == 1);
    QTRY_VERIFY(receiveDone == 1);
    QCOMPARE(sendErrorSpy.count(), 0);
    QVERIFY2(receiveError.isEmpty(), qPrintable(receiveError));
    QCOMPARE(readFile(destination.filePath(QStringLiteral("root/hello.txt"))), QByteArray("payload"));
    delete receiver;
}

void DuktoInteropTest::transferServerAcceptsDuktoConnection()
{
    QTemporaryDir source;
    QTemporaryDir destination;
    QVERIFY(source.isValid());
    QVERIFY(destination.isValid());
    Settings::instance()->setDownloadDir(destination.path());
    const QString path = source.filePath(QStringLiteral("server.txt"));
    QVERIFY(writeFile(path, QByteArray("server")));

    DeviceBroadcaster broadcaster(0, 0);
    DeviceListModel model(&broadcaster);
    TransferServer server(&model);
    QVERIFY(server.listen(QHostAddress(QHostAddress::LocalHost), quint16(0), quint16(0)));
    QVERIFY(server.transferPort() != 0);
    QVERIFY(server.duktoTransferPort() != 0);
    QVERIFY(server.transferPort() != server.duktoTransferPort());

    Receiver* receiver = nullptr;
    int receiveDone = 0;
    QString receiveError;
    connect(&server, &TransferServer::newReceiverAdded, &server, [&](Receiver* incoming) {
        receiver = incoming;
        connect(receiver->getTransferInfo(), &TransferInfo::done, &server, [&]() {
            receiveDone++;
        });
        connect(receiver->getTransferInfo(), &TransferInfo::errorOcurred, &server,
                [&](const QString& error) {
            receiveError = error;
        });
    });

    const Device peer(QStringLiteral("receiver"), QStringLiteral("Receiver"), QStringLiteral("Linux"),
                      QHostAddress(QHostAddress::LocalHost), Device::Protocol::Dukto,
                      server.duktoTransferPort());
    Sender sender(peer, QStringLiteral("root"), path);
    QSignalSpy sendDoneSpy(sender.getTransferInfo(), &TransferInfo::done);
    QSignalSpy sendErrorSpy(sender.getTransferInfo(), &TransferInfo::errorOcurred);
    QVERIFY(sender.start());
    QTRY_VERIFY(sendDoneSpy.count() == 1);
    QTRY_VERIFY(receiveDone == 1);
    QCOMPARE(sendErrorSpy.count(), 0);
    QVERIFY2(receiveError.isEmpty(), qPrintable(receiveError));
    QCOMPARE(readFile(destination.filePath(QStringLiteral("root/server.txt"))), QByteArray("server"));
    delete receiver;
}

void DuktoInteropTest::receiverRejectsTraversal()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    Settings::instance()->setDownloadDir(temp.path());
    QTcpServer server;
    QTcpSocket client;
    Receiver* receiver = connectReceiver(server, client, Device::Protocol::Dukto);
    QVERIFY(receiver != nullptr);
    QSignalSpy doneSpy(receiver->getTransferInfo(), &TransferInfo::done);
    QSignalSpy errorSpy(receiver->getTransferInfo(), &TransferInfo::errorOcurred);

    const QByteArray session = makeSession(QList<TestElement>{
        {QStringLiteral("../escape.txt"), 1, QByteArray("x")}
    });
    client.write(session);
    client.flush();
    QTRY_VERIFY(errorSpy.count() == 1);
    QCOMPARE(doneSpy.count(), 0);
    QVERIFY(!QFile::exists(QDir::cleanPath(temp.filePath(QStringLiteral("../escape.txt")))));
    delete receiver;
}

void DuktoInteropTest::receiverRemovesPartialFile()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    Settings::instance()->setDownloadDir(temp.path());
    QTcpServer server;
    QTcpSocket client;
    Receiver* receiver = connectReceiver(server, client, Device::Protocol::Dukto);
    QVERIFY(receiver != nullptr);
    QSignalSpy doneSpy(receiver->getTransferInfo(), &TransferInfo::done);
    QSignalSpy errorSpy(receiver->getTransferInfo(), &TransferInfo::errorOcurred);

    const QByteArray session = makeSession(QList<TestElement>{
        {QStringLiteral("partial.txt"), 3, QByteArray("x")}
    });
    client.write(session);
    client.flush();
    QTRY_VERIFY(QFile::exists(temp.filePath(QStringLiteral("partial.txt"))));
    client.disconnectFromHost();
    QTRY_VERIFY(errorSpy.count() == 1);
    QCOMPARE(doneSpy.count(), 0);
    QVERIFY(!QFile::exists(temp.filePath(QStringLiteral("partial.txt"))));
    delete receiver;
}

void DuktoInteropTest::discoveryExchange()
{
    DeviceBroadcaster broadcaster(0, 0);
    QVERIFY(broadcaster.broadcastPort() != 0);
    QVERIFY(broadcaster.duktoPort() != 0);
    QUdpSocket peer;
    QVERIFY(peer.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QSignalSpy receivedSpy(&broadcaster, &DeviceBroadcaster::broadcastReceived);
    QSignalSpy removedSpy(&broadcaster, &DeviceBroadcaster::broadcastRemoved);

    QByteArray hello;
    hello.append(static_cast<char>(0x04));
    appendLittleEndian<quint16>(hello, peer.localPort());
    hello.append(QByteArray("Alice at alice-pc (Windows)"));
    QCOMPARE(peer.writeDatagram(hello, QHostAddress::LocalHost, broadcaster.duktoPort()),
             qint64(hello.size()));
    QTRY_VERIFY(receivedSpy.count() == 1);
    const Device device = qvariant_cast<Device>(receivedSpy.first().first());
    QCOMPARE(device.getProtocol(), Device::Protocol::Dukto);
    QCOMPARE(device.getName(), QStringLiteral("Alice"));
    QCOMPARE(device.getOSName(), QStringLiteral("Windows"));
    QCOMPARE(device.getTransferPort(), peer.localPort());
    QCOMPARE(device.getAddress(), QHostAddress(QHostAddress::LocalHost));

    QTRY_VERIFY(peer.hasPendingDatagrams());
    QByteArray response;
    response.resize(static_cast<int>(peer.pendingDatagramSize()));
    peer.readDatagram(response.data(), response.size());
    QCOMPARE(static_cast<quint8>(response.at(0)), quint8(0x05));
    const quint16 responsePort = qFromLittleEndian<quint16>(
                reinterpret_cast<const uchar*>(response.constData() + 1));
    QCOMPARE(responsePort, broadcaster.duktoPort());
    QVERIFY(QString::fromUtf8(response.mid(3)).contains(QStringLiteral("LANShareTest")));

    QByteArray goodbye;
    goodbye.append(static_cast<char>(0x03));
    QCOMPARE(peer.writeDatagram(goodbye, QHostAddress::LocalHost, broadcaster.duktoPort()),
             qint64(goodbye.size()));
    QTRY_VERIFY(removedSpy.count() == 1);
    const Device removed = qvariant_cast<Device>(removedSpy.first().first());
    QCOMPARE(removed.getId(), device.getId());
}

void DuktoInteropTest::lanShareSenderKeepsFramedProtocol()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("hello.txt"));
    QVERIFY(writeFile(path, QByteArray("abc")));

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const Device receiver(QStringLiteral("receiver"), QStringLiteral("Receiver"), QStringLiteral("Linux"),
                          QHostAddress::LocalHost, Device::Protocol::LanShare, server.serverPort());
    Sender sender(receiver, QString(), path);
    QSignalSpy doneSpy(sender.getTransferInfo(), &TransferInfo::done);
    QByteArray received;
    QTcpSocket* serverSocket = nullptr;
    connect(&server, &QTcpServer::newConnection, &sender, [&]() {
        serverSocket = server.nextPendingConnection();
        connect(serverSocket, &QTcpSocket::readyRead, &sender, [&]() {
            received.append(serverSocket->readAll());
        });
    });

    QVERIFY(sender.start());
    QTRY_VERIFY(doneSpy.count() == 1);
    QByteArray finishFrame;
    const qint32 zero = 0;
    finishFrame.append(reinterpret_cast<const char*>(&zero), sizeof(zero));
    finishFrame.append(static_cast<char>(PacketType::Finish));
    QTRY_VERIFY(received.endsWith(finishFrame));

    int offset = 0;
    QList<PacketType> types;
    QJsonObject header;
    QByteArray payload;
    while (offset + 5 <= received.size()) {
        qint32 size = 0;
        memcpy(&size, received.constData() + offset, sizeof(size));
        if (offset + 5 + size > received.size())
            break;
        const PacketType type = static_cast<PacketType>(received.at(offset + 4));
        const QByteArray data = received.mid(offset + 5, size);
        types.append(type);
        if (type == PacketType::Header)
            header = QJsonDocument::fromJson(data).object();
        if (type == PacketType::Data)
            payload.append(data);
        offset += 5 + size;
    }
    QCOMPARE(offset, received.size());
    QCOMPARE(types, QList<PacketType>({PacketType::Header, PacketType::Data, PacketType::Finish}));
    QCOMPARE(header.value(QStringLiteral("name")).toString(), QStringLiteral("hello.txt"));
    QCOMPARE(header.value(QStringLiteral("folder")).toString(), QString());
    QCOMPARE(header.value(QStringLiteral("size")).toDouble(), 3.0);
    QCOMPARE(payload, QByteArray("abc"));
}

void DuktoInteropTest::lanShareReceiverKeepsFramedProtocol()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    Settings::instance()->setDownloadDir(temp.path());
    QTcpServer server;
    QTcpSocket client;
    Receiver* receiver = connectReceiver(server, client, Device::Protocol::LanShare);
    QVERIFY(receiver != nullptr);
    QSignalSpy doneSpy(receiver->getTransferInfo(), &TransferInfo::done);
    QSignalSpy errorSpy(receiver->getTransferInfo(), &TransferInfo::errorOcurred);

    QJsonObject header;
    header.insert(QStringLiteral("name"), QStringLiteral("legacy.txt"));
    header.insert(QStringLiteral("folder"), QString());
    header.insert(QStringLiteral("size"), 3);
    QByteArray session = makeLanShareFrame(PacketType::Header,
                                           QJsonDocument(header).toJson(QJsonDocument::Compact));
    session.append(makeLanShareFrame(PacketType::Data, QByteArray("abc")));
    session.append(makeLanShareFrame(PacketType::Finish));
    client.write(session);
    client.flush();

    QTRY_VERIFY(doneSpy.count() == 1);
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(receiver->getTransferInfo()->getState(), TransferState::Finish);
    QCOMPARE(readFile(temp.filePath(QStringLiteral("legacy.txt"))), QByteArray("abc"));
    delete receiver;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir settingsDir;
    if (!settingsDir.isValid())
        return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    DuktoInteropTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_duktointerop.moc"
