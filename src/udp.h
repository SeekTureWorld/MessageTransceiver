//
// Created by CN_ZM on 2025/11/6.
//

#ifndef CLION_64_UDP_H
#define CLION_64_UDP_H

#include <QString>
#include <QUdpSocket>
#include <QNetworkInterface>

class QTimer;

class udp
{
public:
    // 特殊网卡标识
    inline static const QString AllInterfacesId = QStringLiteral("__all_interfaces__");
    inline static const QString LoopbackInterfaceId = QStringLiteral("__loopback__");

    //获取实例单例
    static udp* getInstance();

    //构造函数
    udp(const QString& localIp,
        const QString& recvGroupIp,
        quint16 recvPort,
        const QString& sendGroupIp,
        quint16 sendPort);
    udp();  // 默认构造函数

    ~udp(); // 析构函数

    //配置方法
    void setLocalIp(const QString& localIp);

    // 以网卡为主进行配置：interfaceId 为系统网卡稳定名称；
    // sourceIp 为空表示由程序自动选择该网卡当前首选 IPv4。
    void setNetworkSelection(const QString& interfaceId,
                            const QString& sourceIp = QString());
    QString getInterfaceId() const;
    QString getSourceIpOverride() const;

    void setRecvGroupIp(const QString& recvGroupIp);
    void setRecvPort(quint16 recvPort);
    void setSendGroupIp(const QString& sendGroupIp);
    void setSendPort(quint16 sendPort);

    //获取方法
    QString getLocalIp() const;
    QString getRecvGroupIp() const;
    quint16 getRecvPort() const;
    QString getSendGroupIp() const;
    quint16 getSendPort() const;

    // 打开UDP套接字
    QString udpSendOpen();
    QString udpRecvOpen();

    // 关闭UDP套接字
    bool udpClose(QUdpSocket* udpSocket);

    // 检查UDP套接字状态
    bool udpIsOpen(QUdpSocket* udpSocket) const;
    
    // 检查UDP套接字是否已绑定
    bool isUdpBound(QUdpSocket* udpSocket) const;

    //UDP数据发送
    QString sendData(const QByteArray& data);

    //供外部调用
    QUdpSocket* udpSocket_Send;
    QUdpSocket* udpSocket_Recv;


private:
    //UDP连接操作
    QString udpOpen(QUdpSocket* udpSocket,
        QString localIP,
        QString groupIP,
        quint16 port,
        bool bindToAny = false);

    // 按网卡标识/指定源 IP 解析当前实际 IPv4
    QNetworkInterface selectedInterface() const;
    QString resolveLocalIpForOpen();

    // 接收网卡就绪检测与断线/重新插线后的自动加组
    bool receiveIfaceReady() const;
    void ensureRecvWatchdog();
    void stopRecvWatchdog();
    void handleRecvWatchdog();

    static udp* udp_instance;   // 静态实例指针
    QString interfaceId_;       // 选中的网卡稳定标识；AllInterfacesId 表示所有网卡
    QString sourceIpOverride_;  // 指定源 IPv4；为空表示自动选择
    QString localIp_;        // 本次连接实际使用的本机IP地址
    QString recvGroupIp_;    // 接收多播组IP
    quint16 recvPort_;       // 接收端口
    QString sendGroupIp_;    // 发送多播组IP
    quint16 sendPort_;       // 发送端口

    QTimer* recvTimer_ = nullptr;
    bool recvWanted_ = false;
    bool recvJoined_ = false;
    bool recvRetryable_ = false;
};

#endif //CLION_64_UDP_H