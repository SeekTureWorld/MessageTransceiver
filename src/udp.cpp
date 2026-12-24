//
// Created by CN_ZM on 2025/11/6.
//

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#endif

#include "udp.h"
#include <QDebug>
#include <QNetworkInterface>
#include <QStringList>
#include <QTimer>
#include <chrono>
#include <thread>
// 静态成员初始化
udp* udp::udp_instance = nullptr;

udp* udp::getInstance()
{
    if (udp_instance == nullptr) {
        udp_instance = new udp();   // 使用默认构造函数创建实例
    }
    return udp_instance;
}

udp::udp()
    : localIp_("127.0.0.1")
    , recvGroupIp_("230.3.100.1")
    , recvPort_(8501)
    , sendGroupIp_("230.3.100.2")
    , sendPort_(8502)
{
    udpSocket_Send = new QUdpSocket;
    udpSocket_Recv = new QUdpSocket;
}   // 默认构造方法

udp::udp(const QString& localIp,
         const QString& recvGroupIp,
         quint16 recvPort,
         const QString& sendGroupIp,
         quint16 sendPort)
    : localIp_(localIp)
    , recvGroupIp_(recvGroupIp)
    , recvPort_(recvPort)
    , sendGroupIp_(sendGroupIp)
    , sendPort_(sendPort)
{
    udpSocket_Send = new QUdpSocket;
    udpSocket_Recv = new QUdpSocket;
}   // 构造方法

udp::~udp()
{
    stopRecvWatchdog();

    if (udpSocket_Send) {
        if (udpSocket_Send->isOpen()) {
            udpSocket_Send->close();
        }
    }
    delete udpSocket_Send;
    if (udpSocket_Recv) {
        if (udpSocket_Recv->isOpen()) {
            udpSocket_Recv->close();
        }
    }
    delete udpSocket_Recv;
}   // 析构方法

bool udp::udpIsOpen(QUdpSocket* udpSocket) const
{
    return udpSocket->isOpen();
}   // 实现连接状态检查方法

namespace {
// 取网卡上的全部 IPv4 地址（仅用于日志/提示，方便排查多地址网卡）
QStringList ipv4OfIface(const QNetworkInterface& ni)
{
    QStringList ips;
    const QList<QNetworkAddressEntry> entries = ni.addressEntries();
    for (const QNetworkAddressEntry& entry : entries) {
        if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isNull()) {
            ips << entry.ip().toString();
        }
    }
    return ips;
}

// 按 IPv4 地址精确查找所属网卡。
// 注意：这里不再用 IsUp 过滤，否则"网卡找到了但没插网线"会被误判成"找不到网卡"
// 从而静默回退到默认网卡（默认网卡往往是 WiFi / 虚拟网卡，导致永远收不到组播）。
QNetworkInterface ifaceOfIpv4(const QHostAddress& addr)
{
    const QList<QNetworkInterface> allIfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& ni : allIfaces) {
        const QList<QNetworkAddressEntry> entries = ni.addressEntries();
        for (const QNetworkAddressEntry& entry : entries) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && entry.ip() == addr) {
                return ni;
            }
        }
    }
    return QNetworkInterface();
}

// QNetworkInterface::name() 在 Windows 上是网卡接口 GUID，比人类可读名称稳定。
QNetworkInterface ifaceOfStableName(const QString& name)
{
    if (name.trimmed().isEmpty()) {
        return QNetworkInterface();
    }

    const QList<QNetworkInterface> allIfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& ni : allIfaces) {
        if (ni.name().compare(name, Qt::CaseInsensitive) == 0) {
            return ni;
        }
    }
    return QNetworkInterface();
}

// 169.254.0.0/16 是 Windows 在没有 DHCP/静态地址时生成的 APIPA 地址。
// 同一网卡存在正式静态地址时，优先使用正式地址作为组播接口地址。
bool isIpv4LinkLocal(const QHostAddress& addr)
{
    return (addr.toIPv4Address() & 0xFFFF0000u) == 0xA9FE0000u;
}

QHostAddress preferredIpv4OfIface(const QNetworkInterface& iface)
{
    QHostAddress fallback;
    const QList<QNetworkAddressEntry> entries = iface.addressEntries();
    for (const QNetworkAddressEntry& entry : entries) {
        const QHostAddress& ip = entry.ip();
        if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isNull()) {
            continue;
        }
        if (fallback.isNull()) {
            fallback = ip;
        }
        if (!isIpv4LinkLocal(ip)) {
            return ip;
        }
    }
    return fallback;
}

bool ifaceReadyForMulticast(const QNetworkInterface& iface)
{
    const QNetworkInterface::InterfaceFlags flags = iface.flags();
    return iface.isValid()
        && (flags & QNetworkInterface::IsUp)
        && (flags & QNetworkInterface::IsRunning)
        && ((flags & QNetworkInterface::CanMulticast)
            || (flags & QNetworkInterface::IsLoopBack))
        && !preferredIpv4OfIface(iface).isNull();
}

QStringList multicastEgressSources(bool includeLoopback)
{
    QStringList sources;
    const QList<QNetworkInterface> allIfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& iface : allIfaces) {
        if (!includeLoopback && (iface.flags() & QNetworkInterface::IsLoopBack)) {
            continue;
        }
        if (!ifaceReadyForMulticast(iface)) {
            continue;
        }

        const QHostAddress source = preferredIpv4OfIface(iface);
        if (!source.isNull() && !sources.contains(source.toString())) {
            sources.append(source.toString());
        }
    }
    return sources;
}

bool setMulticastEgress(QUdpSocket* sock,
                       const QHostAddress& source,
                       QString* detail = nullptr)
{
    if (!sock || source.isNull()) {
        if (detail) {
            *detail = "组播出口地址无效";
        }
        return false;
    }

#if defined(_WIN32)
    const qintptr socketDescriptor = sock->socketDescriptor();
    if (socketDescriptor == -1) {
        if (detail) {
            *detail = "套接字描述符无效";
        }
        return false;
    }

    const SOCKET winSocket = static_cast<SOCKET>(socketDescriptor);
    in_addr interfaceAddress{};
    interfaceAddress.s_addr = htonl(source.toIPv4Address());

    if (::setsockopt(winSocket, IPPROTO_IP, IP_MULTICAST_IF,
                     reinterpret_cast<const char*>(&interfaceAddress),
                     sizeof(interfaceAddress)) == SOCKET_ERROR) {
        if (detail) {
            *detail = QString("设置组播出口为 %1 失败，WSA错误=%2")
                          .arg(source.toString())
                          .arg(WSAGetLastError());
        }
        return false;
    }
    return true;
#else
    const QNetworkInterface iface = ifaceOfIpv4(source);
    if (!sock->setMulticastInterface(iface)) {
        if (detail) {
            *detail = "设置组播网卡失败：" + sock->errorString();
        }
        return false;
    }
    return true;
#endif
}

// 显式使用选中的本机 IPv4 设置组播出口并加入组。
// QNetworkInterface 重载只能传网卡对象；一张网卡有多个 IPv4 时，
// 无法明确告诉 Windows 使用哪个地址（可能取到 APIPA/Tentative 地址）。
bool joinGroupOnSource(QUdpSocket* sock,
                       const QHostAddress& group,
                       const QHostAddress& source,
                       const QNetworkInterface& iface,
                       QString* detail)
{
    if (!sock || !group.isMulticast()) {
        return false;
    }

#if defined(_WIN32)
    const qintptr socketDescriptor = sock->socketDescriptor();
    if (socketDescriptor == -1) {
        if (detail) {
            *detail = "套接字描述符无效";
        }
        return false;
    }

    if (!setMulticastEgress(sock, source, detail)) {
        return false;
    }

    const SOCKET winSocket = static_cast<SOCKET>(socketDescriptor);
    struct ip_mreq membership{};
    membership.imr_multiaddr.s_addr = htonl(group.toIPv4Address());
    membership.imr_interface.s_addr = htonl(source.toIPv4Address());

    if (::setsockopt(winSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                     reinterpret_cast<const char*>(&membership),
                     sizeof(membership)) == SOCKET_ERROR) {
        if (detail) {
            *detail = QString("IP_ADD_MEMBERSHIP失败，WSA错误=%1")
                          .arg(WSAGetLastError());
        }
        return false;
    }

    if (detail) {
        *detail = QString("使用本机地址 %1 加入组播组").arg(source.toString());
    }
    return true;
#else
    Q_UNUSED(source)
    if (!sock->setMulticastInterface(iface)) {
        if (detail) {
            *detail = "设置组播网卡失败：" + sock->errorString();
        }
        return false;
    }
    if (!sock->joinMulticastGroup(group, iface)) {
        if (detail) {
            *detail = sock->errorString();
        }
        return false;
    }
    if (detail) {
        *detail = QString("网卡[%1]已加入组播组").arg(iface.humanReadableName());
    }
    return true;
#endif
}

// 在单张网卡上加入组播组：先锁定组播出口网卡，再带重试地加入。
// 重试是为了兼容"网线刚插上/DHCP/静态地址 DAD 刚完成"时加组失败的场景。
bool joinOnIface(QUdpSocket* sock, const QHostAddress& group,
                 const QNetworkInterface& iface,
                 const QHostAddress& requestedSource,
                 int maxTry, QString* detail)
{
    if (!sock || !iface.isValid()) {
        return false;
    }

    const QHostAddress source = requestedSource.isNull()
        ? preferredIpv4OfIface(iface)
        : requestedSource;

    if (source.isNull()) {
        if (detail) {
            *detail = QString("网卡[%1]没有可用 IPv4 地址")
                          .arg(iface.humanReadableName());
        }
        return false;
    }

    const QString ifaceDesc = QString("%1(%2)")
        .arg(iface.humanReadableName(), ipv4OfIface(iface).join('/'));
    QString lastError;

    for (int i = 0; i < maxTry; ++i) {
        QString attemptDetail;
        if (joinGroupOnSource(sock, group, source, iface, &attemptDetail)) {
            if (detail) {
                *detail = QString("网卡[%1]%2").arg(ifaceDesc, attemptDetail);
            }
            return true;
        }

        lastError = attemptDetail;
        if (i + 1 < maxTry) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }

    if (detail) {
        *detail = QString("网卡[%1]加入组播组失败：%2")
            .arg(ifaceDesc, lastError);
    }
    return false;
}
}   // namespace

QString udp::udpOpen(QUdpSocket* udpSocket,
    QString localIP,
    QString groupIP,
    quint16 port,
    bool bindToAny)
{
    if (!udpSocket) {
        return "套接字创建失败";
    }   //  无套接字则报错
    
    const bool isReceiveSocket = (udpSocket == udpSocket_Recv);
    if (isReceiveSocket) {
        recvJoined_ = false;
        recvRetryable_ = false;
    }

    // 如果套接字已打开则先关闭
    if (udpSocket->isOpen()) {
        udpSocket->close();
    }

    // 设置套接字参数,进行参数检查
    QHostAddress localAddress(localIP);
    QHostAddress groupAddress(groupIP);
    bool isMulticastAddress = groupAddress.isMulticast();
    bool isAnyAddress = localAddress.isNull();
    // 检查地址和端口
    if (groupAddress.isNull()) {
        return "非有效地址";
    }
    if (port <= 0 || port > 65535)
    {
        return "非有效端口";
    }

    //进行绑定
    // bindToAny为true时（接收套接字），绑定到AnyIPv4以接收组播数据包
    // Windows上绑定具体单播IP会导致内核过滤掉目的地址为组播组的UDP包
    if (isAnyAddress || bindToAny)
    {
        if (!udpSocket->bind(QHostAddress::AnyIPv4, port,
        QUdpSocket::ReuseAddressHint |  // 允许多个进程绑定同一个端口
        QUdpSocket::ShareAddress))  // 允许多个进程绑定同一个地址
        {
            if (isReceiveSocket) {
                recvRetryable_ = true;
            }
            return "绑定任意地址失败";
        }
    }else{
        if (!udpSocket->bind(localAddress, port,
            QUdpSocket::ReuseAddressHint |  // 允许多个进程绑定同一个端口
            QUdpSocket::ShareAddress))  // 允许多个进程绑定同一个地址
        {
            if (isReceiveSocket) {
                recvRetryable_ = true;
            }
            return "绑定本地地址失败";
        }
    }

    // 加入组播组
    // 关键：接收套接字（bindToAny=true）只有真正加入了组播组才收得到包，
    // 而 bind 成功不代表加入成功。以前加组失败只 qDebug 一下，界面依然提示"连接成功"，
    // 这就是"连上了却收不到数据"的根源。现在把加组结果一起返回，失败直接报错。
    const bool strictJoin = bindToAny;
    QString joinDetail = "非组播地址，无需加入组播组";
    bool joinOk = true;

    if (isMulticastAddress)
    {
        if (!isAnyAddress) {
            const QNetworkInterface iface = ifaceOfIpv4(localAddress);

            if (!iface.isValid()) {
                udpSocket->close();
                return QString("打开失败：本机找不到 IP 为 %1 的网卡，"
                               "该地址可能已失效，请点“刷新”重新选择").arg(localIP);
            }

            // IsUp 只表示网卡被管理员启用；网线未插/物理未连接时它仍可能为 true。
            // 接收侧必须同时检查 IsRunning，否则会在链路未就绪时提前加组，
            // Windows/交换机没有真正建立 IGMP 表项，之后只能靠断开重连恢复。
            if (!ifaceReadyForMulticast(iface)) {
                const QString msg =
                    QString("网卡[%1]尚未就绪（%2），请确认网线已连接且 IP 已完成配置")
                        .arg(iface.humanReadableName(), ipv4OfIface(iface).join('/'));
                if (strictJoin) {
                    udpSocket->close();
                    recvRetryable_ = true;
                    return "等待网卡就绪，将自动重试：" + msg;
                }
                joinOk = false;
                joinDetail = msg;
            } else {
                joinOk = joinOnIface(udpSocket, groupAddress, iface,
                                     localAddress, strictJoin ? 10 : 1, &joinDetail);
                if (!joinOk && strictJoin) {
                    recvRetryable_ = true;
                }
            }
        } else {
            // "所有网卡"模式：在每张已连接且支持组播的 IPv4 网卡上加入组播组
            int okCount = 0;
            int failCount = 0;
            QStringList failNames;
            const QList<QNetworkInterface> allIfaces = QNetworkInterface::allInterfaces();
            for (const QNetworkInterface& ni : allIfaces) {
                if (!ifaceReadyForMulticast(ni)) continue;
                if (ni.flags() & QNetworkInterface::IsLoopBack) continue;

                QString detail;
                if (joinOnIface(udpSocket, groupAddress, ni, QHostAddress(), 1, &detail)) {
                    ++okCount;
                } else {
                    ++failCount;
                    failNames << ni.humanReadableName();
                }
            }
            joinOk = (okCount > 0);
            joinDetail = QString("已在 %1 张网卡加入组播组").arg(okCount);
            if (failCount > 0) {
                joinDetail += QString("，%1 张失败(%2)")
                                  .arg(failCount).arg(failNames.join(','));
            }
            if (!joinOk && strictJoin) {
                recvRetryable_ = true;
            }
        }

        // 接收侧加组失败 -> 不报告最终成功；定时器会在网卡/DAD/交换机状态恢复后重试。
        if (!joinOk && strictJoin) {
            udpSocket->close();
            return "接收组播加入未成功，将自动重试：" + joinDetail;
        }
    }

    if (isReceiveSocket && strictJoin) {
        recvJoined_ = true;
        recvRetryable_ = false;
    }

    const QString status = QString("成功打开接口-本机IP-%1 组播组-%2 端口-%3（%4）")
                               .arg(localIP, groupIP, QString::number(port), joinDetail);
    qDebug().noquote() << status;
    return status;
}   // 打开UDP套接字

QNetworkInterface udp::selectedInterface() const
{
    if (interfaceId_ == AllInterfacesId) {
        return QNetworkInterface();
    }

    if (interfaceId_ == LoopbackInterfaceId) {
        const QList<QNetworkInterface> allIfaces = QNetworkInterface::allInterfaces();
        for (const QNetworkInterface& ni : allIfaces) {
            if (ni.flags() & QNetworkInterface::IsLoopBack) {
                return ni;
            }
        }
        return ifaceOfIpv4(QHostAddress::LocalHost);
    }

    if (!interfaceId_.trimmed().isEmpty()) {
        const QNetworkInterface byName = ifaceOfStableName(interfaceId_);
        if (byName.isValid()) {
            return byName;
        }
    }

    const QString source = sourceIpOverride_.trimmed().isEmpty()
        ? localIp_
        : sourceIpOverride_;
    if (!source.isEmpty()) {
        return ifaceOfIpv4(QHostAddress(source));
    }

    return QNetworkInterface();
}

QString udp::resolveLocalIpForOpen()
{
    if (interfaceId_ == AllInterfacesId) {
        localIp_.clear();
        return localIp_;
    }

    if (interfaceId_ == LoopbackInterfaceId) {
        localIp_ = QHostAddress(QHostAddress::LocalHost).toString();
        return localIp_;
    }

    if (!sourceIpOverride_.trimmed().isEmpty()) {
        localIp_ = sourceIpOverride_.trimmed();
        return localIp_;
    }

    QNetworkInterface iface;
    if (!interfaceId_.trimmed().isEmpty()) {
        iface = ifaceOfStableName(interfaceId_);
    } else if (!localIp_.trimmed().isEmpty()) {
        const QHostAddress oldAddress(localIp_);
        if (!oldAddress.isNull() && oldAddress != QHostAddress::LocalHost) {
            iface = ifaceOfIpv4(oldAddress);
        }
    }

    if (iface.isValid()) {
        const QHostAddress preferred = preferredIpv4OfIface(iface);
        if (!preferred.isNull()) {
            localIp_ = preferred.toString();
        }
    }

    return localIp_;
}

QString udp::udpSendOpen()
{
    resolveLocalIpForOpen();
    if (interfaceId_ != AllInterfacesId && QHostAddress(localIp_).isNull()) {
        return "打开失败：所选网卡当前没有可用 IPv4 地址，请连接网卡后重试";
    }
    return udpOpen(udpSocket_Send, localIp_, sendGroupIp_, sendPort_);
}   //发送端口打开

QString udp::udpRecvOpen()
{
    recvWanted_ = true;
    resolveLocalIpForOpen();

    QString result;
    if (interfaceId_ != AllInterfacesId && QHostAddress(localIp_).isNull()) {
        recvJoined_ = false;
        recvRetryable_ = true;
        result = "等待网卡就绪，将自动重试：所选网卡当前没有可用 IPv4 地址";
    } else {
        result = udpOpen(udpSocket_Recv, localIp_, recvGroupIp_, recvPort_, true);
    }

    // 成功后仍保留低速看门狗，处理运行中拔插网线、IP 重新协商后的重新加组；
    // 可重试失败时由定时器继续尝试。参数错误等不可恢复错误则停止空转。
    if (recvJoined_ || recvRetryable_) {
        ensureRecvWatchdog();
    } else {
        stopRecvWatchdog();
    }
    return result;
}   //接收端口打开（bindToAny=true，绑定AnyIPv4以接收组播包）

bool udp::receiveIfaceReady() const
{
    if (interfaceId_ == AllInterfacesId) {
        return true;   // “所有网卡”模式由 udpOpen 枚举可用网卡
    }

    return ifaceReadyForMulticast(selectedInterface());
}

void udp::ensureRecvWatchdog()
{
    if (!udpSocket_Recv) {
        return;
    }

    if (!recvTimer_) {
        recvTimer_ = new QTimer(udpSocket_Recv);
        recvTimer_->setInterval(1000);
        QObject::connect(recvTimer_, &QTimer::timeout, recvTimer_, [this]() {
            handleRecvWatchdog();
        });
    }

    if (!recvTimer_->isActive()) {
        recvTimer_->start();
    }
}

void udp::stopRecvWatchdog()
{
    if (recvTimer_) {
        recvTimer_->stop();
    }
}

void udp::handleRecvWatchdog()
{
    if (!recvWanted_ || !udpSocket_Recv) {
        stopRecvWatchdog();
        return;
    }

    if (recvJoined_) {
        // 运行中网线断开/IP 失效：先关闭旧套接字成员关系，等链路恢复后重新绑定加组。
        if (!receiveIfaceReady()) {
            recvJoined_ = false;
            recvRetryable_ = true;
            if (udpSocket_Recv->isOpen()) {
                udpSocket_Recv->close();
            }
            qDebug() << "UDP接收网卡暂时不可用，等待恢复后自动重新加入组播";
        }
        return;
    }

    if (!recvRetryable_ || !receiveIfaceReady()) {
        return;
    }

    qDebug() << "UDP接收网卡已就绪，自动重试加入组播";
    udpRecvOpen();
}

QString udp::sendData(const QByteArray& data)
{
    if (!udpSocket_Send) {
        return "套接字未创建";
    }
    if (!isUdpBound(udpSocket_Send)) {
        return "套接字未绑定";
    }

    const QHostAddress groupAddress(sendGroupIp_);
    QStringList egressSources;

    if (groupAddress.isMulticast()) {
        if (interfaceId_ == AllInterfacesId) {
            // 一个组播套接字同一时刻只有一个 IP_MULTICAST_IF 出口；
            // “所有网卡”发送时需要逐网卡切换出口并各发一份。
            egressSources = multicastEgressSources(false);
        } else {
            resolveLocalIpForOpen();
            const QHostAddress source(localIp_);
            if (!source.isNull()) {
                egressSources.append(source.toString());
            }
        }
    }

    // 单播目标、旧配置或无法解析明确组播出口时，沿用系统路由发送一次。
    if (egressSources.isEmpty()) {
        const qint64 bytesSent =
            udpSocket_Send->writeDatagram(data, groupAddress, sendPort_);
        if (bytesSent == -1) {
            return "发送数据失败: " + udpSocket_Send->errorString();
        }
        if (!udpSocket_Send->waitForBytesWritten(1000)) {
            return "数据发送超时: " + udpSocket_Send->errorString();
        }
        return "成功发送" + QString::number(bytesSent) + "字节数据";
    }

    int successCount = 0;
    qint64 lastBytesSent = 0;
    QStringList errors;

    for (const QString& source : egressSources) {
        QString egressError;
        if (!setMulticastEgress(udpSocket_Send, QHostAddress(source), &egressError)) {
            errors << QString("%1: %2").arg(source, egressError);
            continue;
        }

        const qint64 bytesSent =
            udpSocket_Send->writeDatagram(data, groupAddress, sendPort_);
        if (bytesSent == -1) {
            errors << QString("%1: %2").arg(source, udpSocket_Send->errorString());
            continue;
        }

        if (!udpSocket_Send->waitForBytesWritten(1000)) {
            errors << QString("%1: 发送超时").arg(source);
            continue;
        }

        lastBytesSent = bytesSent;
        ++successCount;
    }

    if (successCount == 0) {
        return "发送数据失败: " + errors.join("; ");
    }

    QString result = QString("成功通过 %1 张网卡发送，每网卡 %2 字节")
                         .arg(successCount)
                         .arg(lastBytesSent);
    if (!errors.isEmpty()) {
        result += "；部分网卡失败：" + errors.join("; ");
    }
    return result;
}

bool udp::udpClose(QUdpSocket* udpSocket)
{
    if (!udpSocket) {
        return false;
    }

    if (udpSocket == udpSocket_Recv) {
        recvWanted_ = false;
        recvJoined_ = false;
        recvRetryable_ = false;
        stopRecvWatchdog();
    }

    udpSocket->close();
    return !udpIsOpen(udpSocket);
}   // 断开udp套接字

bool udp::isUdpBound(QUdpSocket* udpSocket) const
{
    return udpSocket && udpSocket->state() == QAbstractSocket::BoundState;
}   // 检查UDP套接字是否已绑定

void udp::setLocalIp(const QString& localIp)
{
    localIp_ = localIp;
}   // 设置本机IP

void udp::setNetworkSelection(const QString& interfaceId, const QString& sourceIp)
{
    interfaceId_ = interfaceId;
    sourceIpOverride_ = sourceIp;

    if (interfaceId_ == AllInterfacesId) {
        localIp_.clear();
    } else if (!sourceIpOverride_.trimmed().isEmpty()) {
        localIp_ = sourceIpOverride_.trimmed();
    } else {
        resolveLocalIpForOpen();
    }
}

QString udp::getInterfaceId() const
{
    return interfaceId_;
}

QString udp::getSourceIpOverride() const
{
    return sourceIpOverride_;
}

void udp::setRecvGroupIp(const QString& recvGroupIp)
{
    recvGroupIp_ = recvGroupIp;
}   // 设置接收组IP

void udp::setRecvPort(quint16 recvPort)
{
    recvPort_ = recvPort;
}   // 设置接收端口

void udp::setSendGroupIp(const QString& sendGroupIp)
{
    sendGroupIp_ = sendGroupIp;
}   // 设置发送组IP

void udp::setSendPort(quint16 sendPort)
{
    sendPort_ = sendPort;
}   // 设置发送端口

QString udp::getLocalIp() const
{
    return localIp_;
}   // 获取本机IP

QString udp::getRecvGroupIp() const
{
    return recvGroupIp_;
}   // 获取接收组IP

quint16 udp::getRecvPort() const
{
    return recvPort_;
}   // 获取接收端口

QString udp::getSendGroupIp() const
{
    return sendGroupIp_;
}   // 获取发送组IP

quint16 udp::getSendPort() const
{
    return sendPort_;
}   // 获取发送端口

