//
// Created by CN_ZM on 2025/11/1.
//
// uart.cpp

#include "uart.h"
#include <QDebug>

// 静态成员初始化
uart* uart::uart_instance = nullptr;

uart* uart::getInstance() {
    if (uart_instance == nullptr) {
        uart_instance = new uart();  // 使用默认构造函数创建实例
    }
    return uart_instance;
} // 单例获取方法

uart::uart()
    : port_(""),
      baudRate_(QSerialPort::Baud9600),
      dataBits_(QSerialPort::Data8),
      parity_(QSerialPort::NoParity),
      stopBits_(QSerialPort::OneStop),
      isAutoFrame_(true),
      autoFrameTime_(20)
{
      serialPort_ = new QSerialPort();
} // 默认构造方法

uart::uart(const QString& port,
           QSerialPort::BaudRate baudRate,
           QSerialPort::DataBits dataBits,
           QSerialPort::Parity parity,
           QSerialPort::StopBits stopBits,
           bool isAutoFrame,
           uint autoFrameTime)
    : port_(port),
      baudRate_(baudRate),
      dataBits_(dataBits),
      parity_(parity),
      stopBits_(stopBits),
      isAutoFrame_(isAutoFrame),
      autoFrameTime_(autoFrameTime)
{
      serialPort_ = new QSerialPort();
} // 构造方法

uart::~uart() {
    if (serialPort_) {
        if (serialPort_->isOpen()) {
            serialPort_->close();
        }
        delete serialPort_;
    }
} // 析构方法

bool uart::isOpen() const {
    return serialPort_ && serialPort_->isOpen();
} // 实现连接状态检查方法

bool uart::open() {
    // 如果串口已打开则返回false
    if (isOpen()) {
        return false;
    }
    
    // 设置串口参数
    serialPort_->setPortName(port_);
    serialPort_->setBaudRate(baudRate_);
    serialPort_->setDataBits(dataBits_);
    serialPort_->setParity(parity_);
    serialPort_->setStopBits(stopBits_);
    
    // 如果串口未打开则尝试打开串口
    if (!isOpen()) {
        serialPort_->open(QIODevice::ReadWrite);
    }
    
    // 打开动作后返回检测值
    return isOpen();
} // 实现打开串口方法

bool uart::close() {
    if (isOpen()) {
        serialPort_->close();
        if (!isOpen()) {
            return true;
        }
    }
    return false;
} // 实现关闭串口方法

std::string uart::sendData(const QByteArray& data) {
    if (!isOpen()) {
        return "串口未打开";
    }

    qint64 bytesWritten = serialPort_->write(data);
    if (bytesWritten == -1) {
        return "发送数据失败";
    }

    // 等待数据发送完成
    if (!serialPort_->waitForBytesWritten(1000)) {
        return "数据发送超时";
    }
    
    return "成功发送" + std::to_string(bytesWritten) + "字节数据";
} // 串口发送数据方法

void uart::setPort(const QString& port) {
    port_ = port;
    if (serialPort_ && serialPort_->isOpen()) {
        // 如果串口已打开，需要重新设置
        serialPort_->setPortName(port);
    }
}

void uart::setBaudRate(QSerialPort::BaudRate baudRate) {
    baudRate_ = baudRate;
    if (serialPort_ && serialPort_->isOpen()) {
        // 如果串口已打开，需要重新设置
        serialPort_->setBaudRate(baudRate);
    }
}

void uart::setDataBits(QSerialPort::DataBits dataBits) {
    dataBits_ = dataBits;
    if (serialPort_ && serialPort_->isOpen()) {
        // 如果串口已打开，需要重新设置
        serialPort_->setDataBits(dataBits);
    }
}

void uart::setParity(QSerialPort::Parity parity) {
    parity_ = parity;
    if (serialPort_ && serialPort_->isOpen()) {
        // 如果串口已打开，需要重新设置
        serialPort_->setParity(parity);
    }
}

void uart::setStopBits(QSerialPort::StopBits stopBits) {
    stopBits_ = stopBits;
    if (serialPort_ && serialPort_->isOpen()) {
        // 如果串口已打开，需要重新设置
        serialPort_->setStopBits(stopBits);
    }
}

void uart::setIsAutoFrame(bool isAutoFrame) {
    isAutoFrame_ = isAutoFrame;
}

void uart::setAutoFrameTime(uint autoFrameTime) {
    autoFrameTime_ = autoFrameTime;
}

QString uart::getPort() const {
    return port_;
}

QSerialPort::BaudRate uart::getBaudRate() const {
    return baudRate_;
}

QSerialPort::DataBits uart::getDataBits() const {
    return dataBits_;
}

QSerialPort::Parity uart::getParity() const {
    return parity_;
}

QSerialPort::StopBits uart::getStopBits() const {
    return stopBits_;
}

bool uart::getIsAutoFrame() const {
    return isAutoFrame_;
}

uint uart::getAutoFrameTime() const {
    return autoFrameTime_;
}
