//
// Created by CN_ZM on 2025/11/6.
//

#ifndef CLION_64_TCP_H
#define CLION_64_TCP_H

#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>

class tcp
{
public:
    // TCP工作模式
    enum class Mode {
        Client,     // 客户端模式
        Server      // 服务端模式
    };

    // 获取单例实例
    static tcp* getInstance();

    // 构造函数
    tcp();
    tcp(Mode mode,
        const QString& localIp,
        quint16 localPort,
        const QString& serverIp,
        quint16 serverPort);

    ~tcp(); // 析构函数

    // 配置方法
    void setMode(Mode mode);
    void setLocalIp(const QString& localIp);
    void setLocalPort(quint16 localPort);
    void setServerIp(const QString& serverIp);
    void setServerPort(quint16 serverPort);

    // 获取方法
    Mode getMode() const;
    QString getLocalIp() const;
    quint16 getLocalPort() const;
    QString getServerIp() const;
    quint16 getServerPort() const;

    // 连接操作
    bool connect();         // 连接（客户端连接服务器/服务端开始监听）
    bool disconnect();      // 断开连接
    bool isConnected() const;  // 检查是否已连接

    // 数据发送
    QString sendData(const QByteArray& data);

    // 供外部调用
    QTcpServer* tcpServer_;              // TCP服务器对象（服务端模式）
    QTcpSocket* tcpSocket_;              // 活跃客户端套接字（用于发送）
    QList<QTcpSocket*> clientSockets_;   // 所有已连接客户端列表

private:
    static tcp* tcp_instance;   // 静态实例指针

    // TCP参数
    Mode mode_;                 // 工作模式
    QString localIp_;           // 本机IP（服务端监听用）
    quint16 localPort_;         // 本机端口（服务端监听用）
    QString serverIp_;          // 服务器IP（客户端连接用）
    quint16 serverPort_;        // 服务器端口（客户端连接用）
};

#endif //CLION_64_TCP_H
