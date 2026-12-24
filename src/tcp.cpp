//
// Created by CN_ZM on 2025/11/6.
//

#include "tcp.h"
#include <QDebug>

// 静态成员初始化
tcp* tcp::tcp_instance = nullptr;

tcp* tcp::getInstance()
{
    if (tcp_instance == nullptr) {
        tcp_instance = new tcp();   // 使用默认构造函数创建实例
    }
    return tcp_instance;
}

tcp::tcp()
    : mode_(Mode::Client)
    , localIp_("127.0.0.1")
    , localPort_(8080)
    , serverIp_("127.0.0.1")
    , serverPort_(8080)
{
    tcpServer_ = new QTcpServer();
    tcpSocket_ = nullptr;
}

tcp::tcp(Mode mode,
         const QString& localIp,
         quint16 localPort,
         const QString& serverIp,
         quint16 serverPort)
    : mode_(mode)
    , localIp_(localIp)
    , localPort_(localPort)
    , serverIp_(serverIp)
    , serverPort_(serverPort)
{
    tcpServer_ = new QTcpServer();
    tcpSocket_ = nullptr;
}

tcp::~tcp()
{
    disconnect();
    
    if (tcpServer_) {
        delete tcpServer_;
        tcpServer_ = nullptr;
    }
}

void tcp::setMode(Mode mode)
{
    mode_ = mode;
}

void tcp::setLocalIp(const QString& localIp)
{
    localIp_ = localIp;
}

void tcp::setLocalPort(quint16 localPort)
{
    localPort_ = localPort;
}

void tcp::setServerIp(const QString& serverIp)
{
    serverIp_ = serverIp;
}

void tcp::setServerPort(quint16 serverPort)
{
    serverPort_ = serverPort;
}

tcp::Mode tcp::getMode() const
{
    return mode_;
}

QString tcp::getLocalIp() const
{
    return localIp_;
}

quint16 tcp::getLocalPort() const
{
    return localPort_;
}

QString tcp::getServerIp() const
{
    return serverIp_;
}

quint16 tcp::getServerPort() const
{
    return serverPort_;
}

bool tcp::connect()
{
    if (mode_ == Mode::Client) {
        // 客户端模式：连接到服务器
        if (tcpSocket_ && tcpSocket_->isOpen()) {
            return true;  // 已连接
        }
        
        if (tcpSocket_) {
            if (tcpSocket_->state() != QAbstractSocket::UnconnectedState) {
                tcpSocket_->disconnectFromHost();
            }
            tcpSocket_->deleteLater();
            tcpSocket_ = nullptr;
        }
        
        tcpSocket_ = new QTcpSocket();
        tcpSocket_->connectToHost(serverIp_, serverPort_);
        
        // 等待连接成功（超时5秒）
        if (tcpSocket_->waitForConnected(5000)) {
            qDebug() << "TCP客户端连接成功：" << serverIp_ << ":" << serverPort_;
            return true;
        } else {
            qDebug() << "TCP客户端连接失败：" << tcpSocket_->errorString();
            tcpSocket_->deleteLater();
            tcpSocket_ = nullptr;
            return false;
        }
    } else {
        // 服务端模式：开始监听
        if (tcpServer_->isListening()) {
            return true;  // 已在监听
        }
        
        QHostAddress address(localIp_);
        if (tcpServer_->listen(address, localPort_)) {
            qDebug() << "TCP服务端开始监听：" << localIp_ << ":" << localPort_;
            return true;
        } else {
            qDebug() << "TCP服务端监听失败：" << tcpServer_->errorString();
            return false;
        }
    }
}

bool tcp::disconnect()
{
    if (mode_ == Mode::Server) {
        // 服务端模式：关闭所有客户端连接
        for (QTcpSocket* client : clientSockets_) {
            if (client->isOpen()) {
                client->disconnectFromHost();
            }
            client->deleteLater();
        }
        clientSockets_.clear();
        tcpSocket_ = nullptr;
    } else {
        // 客户端模式：关闭自己的socket
        if (tcpSocket_) {
            if (tcpSocket_->state() != QAbstractSocket::UnconnectedState) {
                tcpSocket_->disconnectFromHost();
            }
            tcpSocket_->deleteLater();
            tcpSocket_ = nullptr;
        }
    }
    
    // 关闭服务端监听
    if (tcpServer_) {
        if (tcpServer_->isListening()) {
            tcpServer_->close();
        }
    }
    
    return !isConnected();
}

bool tcp::isConnected() const
{
    if (mode_ == Mode::Client) {
        // 客户端模式：检查socket连接状态
        return tcpSocket_ && 
               tcpSocket_->state() == QAbstractSocket::ConnectedState;
    } else {
        // 服务端模式：检查是否有客户端连接 或 是否在监听
        return !clientSockets_.isEmpty() || 
               (tcpServer_ && tcpServer_->isListening());
    }
}

QString tcp::sendData(const QByteArray& data)
{
    if (!isConnected()) {
        return "TCP未连接";
    }
    
    if (mode_ == Mode::Client) {
        // 客户端模式：使用客户端socket发送
        if (!tcpSocket_ || !tcpSocket_->isOpen()) {
            return "发送套接字未打开";
        }
        qint64 bytesWritten = tcpSocket_->write(data);
        if (bytesWritten == -1) {
            return "发送数据失败";
        }
        if (!tcpSocket_->waitForBytesWritten(1000)) {
            return "数据发送超时";
        }
        return "成功发送" + QString::number(bytesWritten) + "字节数据";
    } else {
        // 服务端模式：广播发送给所有已连接客户端
        if (clientSockets_.isEmpty()) {
            return "没有已连接的客户端";
        }
        qint64 totalWritten = 0;
        for (QTcpSocket* client : clientSockets_) {
            if (client && client->isOpen()) {
                qint64 written = client->write(data);
                if (written > 0) {
                    totalWritten += written;
                }
            }
        }
        // 等待所有客户端发送完成
        for (QTcpSocket* client : clientSockets_) {
            if (client && client->isOpen()) {
                client->waitForBytesWritten(1000);
            }
        }
        return "广播发送" + QString::number(totalWritten) + "字节到" +
               QString::number(clientSockets_.size()) + "个客户端";
    }
}
