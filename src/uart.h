// uart.h
//
// Created by CN_ZM on 225/11/1.
//

#ifndef CLION_64_UART_H
#define CLION_64_UART_H

#include <QString>
#include <QSerialPort>
#include <QTimer>
#include <QDateTime>
#include <QByteArray>

class uart {
public:
    // 获取单例实例
    static uart* getInstance();

    // 构造函数
    uart(const QString& port,
         QSerialPort::BaudRate baudRate,
         QSerialPort::DataBits dataBits,
         QSerialPort::Parity parity,
         QSerialPort::StopBits stopBits,
         bool isAutoFrame,
         uint autoFrameTime);
         
    uart();  // 默认构造函数

    ~uart();    // 析构函数

    // 配置方法
    void setPort(const QString& port);
    void setBaudRate(QSerialPort::BaudRate baudRate);
    void setDataBits(QSerialPort::DataBits dataBits);
    void setParity(QSerialPort::Parity parity);
    void setStopBits(QSerialPort::StopBits stopBits);
    void setIsAutoFrame(bool isAutoFrame);
    void setAutoFrameTime(uint autoFrameTime);

    // 获取方法
    QString getPort() const;
    QSerialPort::BaudRate getBaudRate() const;
    QSerialPort::DataBits getDataBits() const;
    QSerialPort::Parity getParity() const;
    QSerialPort::StopBits getStopBits() const;
    bool getIsAutoFrame() const;
    uint getAutoFrameTime() const;

    // 串口连接操作
    bool open();        // 打开串口连接
    bool close();       // 关闭串口连接
    bool isOpen() const; // 检查串口是否已连接
    
    // 串口数据发送
    std::string sendData(const QByteArray& data);

    // 供外部调用
    QSerialPort* serialPort_;   // 串口对象

private:
    static uart* uart_instance;  // 静态实例指针
    
    // 串口参数
    QString port_;
    QSerialPort::BaudRate baudRate_;
    QSerialPort::DataBits dataBits_;
    QSerialPort::Parity parity_;
    QSerialPort::StopBits stopBits_;
    
    // 串口数据接收处理
    bool isAutoFrame_;   // 自动帧处理标志
    uint autoFrameTime_;  // 自动帧处理时间
};

#endif