//
// Created by CN_ZM on 2025/10/31.
//

#include "uart_cfg.h"
#include "ui_uart_cfg.h"
#include <QSerialPortInfo>  // 包含串口信息头文件
#include "../../src/uart.h" // 包含uart头文件
#include <QDebug>
#include <QMessageBox>

uart_cfg::uart_cfg(QWidget* parent) :
    QDialog(parent), 
    ui(new Ui::uart_cfg) {
    ui->setupUi(this);
    init();
} // 构造函数

uart_cfg::~uart_cfg() {
    delete ui;
} // 析构函数

void uart_cfg::on_pushButton_refreshCfg_clicked() {
    write_serial_cfg();
}

void uart_cfg::init()
{
    // 初始化时刷新串口列表
    refreshSerialPorts();

    // 自动创建uart实例并进行初始化
    uart* uartInstance = uart::getInstance();

    // 将uart实例的当前配置加载到UI中
    ui->comboBox_port->setCurrentText(
            uartInstance->getPort());
    ui->comboBox_baudRate->setCurrentText(
            QString::number(uartInstance->getBaudRate()));
    ui->comboBox_dataBits->setCurrentText(
            QString::number(uartInstance->getDataBits()));
    ui->comboBox_parity->setCurrentText(
            QString::number(uartInstance->getParity()));
    ui->comboBox_stopBits->setCurrentText(
            QString::number(uartInstance->getStopBits()));
}

void uart_cfg::write_serial_cfg() {
    // 创建变量记录数据
    QString portName;
    QSerialPort::BaudRate baudRate;
    QSerialPort::DataBits dataBits;
    QSerialPort::Parity parity;
    QSerialPort::StopBits stopBits;
    bool isAutoFrame;
    uint autoFrameTime;
    
    // 数据对应
    portName = ui->comboBox_port->currentText();
    baudRate = static_cast<QSerialPort::BaudRate>(
            ui->comboBox_baudRate->currentText().toInt());
    
    int dataBitsInt = ui->comboBox_dataBits->currentText().toInt();
    switch (dataBitsInt) {
        case 5:
            dataBits = QSerialPort::Data5;
            break;
        case 6:
            dataBits = QSerialPort::Data6;
            break;
        case 7:
            dataBits = QSerialPort::Data7;
            break;
        case 8:
            dataBits = QSerialPort::Data8;
            break;
        default:
            dataBits = QSerialPort::Data8;
            break;
    }
    
    QString parityStr = ui->comboBox_parity->currentText();
    if (parityStr == "None") {
        parity = QSerialPort::NoParity;
    } else if (parityStr == "Even") {
        parity = QSerialPort::EvenParity;
    } else if (parityStr == "Odd") {
        parity = QSerialPort::OddParity;
    } else if (parityStr == "Mark") {
        parity = QSerialPort::MarkParity;
    } else {
        parity = QSerialPort::NoParity;
    }

    // 获取停止位
    QString stopBitsStr = ui->comboBox_stopBits->currentText();
    if (stopBitsStr == "1") {
        stopBits = QSerialPort::OneStop;
    } else if (stopBitsStr == "1.5") {
        stopBits = QSerialPort::OneAndHalfStop;
    } else if (stopBitsStr == "2") {
        stopBits = QSerialPort::TwoStop;
    } else {
        stopBits = QSerialPort::OneStop;
    }

    isAutoFrame = ui->checkBox_autoFrame->isChecked();
    autoFrameTime = ui->lineEdit_autoFrameTime->text().toUInt();

    uart* uartInstance = uart::getInstance();
    uartInstance->setPort(portName);
    uartInstance->setBaudRate(baudRate);
    uartInstance->setDataBits(dataBits);
    uartInstance->setParity(parity);
    uartInstance->setStopBits(stopBits);
    uartInstance->setIsAutoFrame(isAutoFrame);
    uartInstance->setAutoFrameTime(autoFrameTime);

    qDebug().nospace() << "串口名称：" 
                       << uartInstance->getPort()
                       << ", 波特率："
                       << static_cast<int>(uartInstance->getBaudRate())
                       << ", 数据位："
                       << static_cast<int>(uartInstance->getDataBits())
                       << ", 校验位："
                       << static_cast<int>(uartInstance->getParity())
                       << ", 停止位："
                       << static_cast<int>(uartInstance->getStopBits())
                       << ", 自动断帧："
                       << static_cast<int>(uartInstance->getIsAutoFrame())
                       << ", 自动断帧时间："
                       << static_cast<int>(uartInstance->getAutoFrameTime());
} // 写入串口配置

void uart_cfg::on_pushButton_portConnect_clicked() {
    uart* uartInstance = uart::getInstance();
    write_serial_cfg();
    
    if (uartInstance->isOpen()) {
        QMessageBox::information(this, "串口已打开", "串口已打开，请勿重复打开");
        return;
    }
    
    uartInstance->open();
    if (uartInstance->isOpen()) {
        QMessageBox::information(this, "串口已打开", "串口已打开");
        emit serialConnectionEstablished();
    } else {
        QMessageBox::warning(this, "串口打开失败", "串口打开失败");
    }
} // 打开串口

void uart_cfg::on_pushButton_portDisconnect_clicked() {
    uart* uartInstance = uart::getInstance();
    uartInstance->close();
    
    if (!uartInstance->isOpen()) {
        QMessageBox::information(this, "串口已关闭", "串口已关闭");
    } else {
        QMessageBox::warning(this, "串口关闭失败", "串口关闭失败");
    }
} // 关闭串口

void uart_cfg::on_pushButton_dialogClose_clicked() {
    this->reject();
} // 关闭对话框

void uart_cfg::on_pushButton_portRefresh_clicked() {
    refreshSerialPorts();
} // 刷新串口列表按钮

void uart_cfg::refreshSerialPorts() {
    // 清空 comboBox_port 下拉框中现有的所有串口项，为刷新做准备
    ui->comboBox_port->clear();

    // 调用 QSerialPortInfo 的静态方法 availablePorts() 获取系统中所有可用串口的信息列表
    // 返回值是一个 QList<QSerialPortInfo> 类型的对象，包含每个串口的详细信息
    QList<QSerialPortInfo> availablePorts = QSerialPortInfo::availablePorts();

    // 创建一个 QStringList 对象用于存储提取出的串口名称字符串
    QStringList portNames;

    // 遍历所有可用串口信息对象
    for (const QSerialPortInfo &info : availablePorts) {
        // 从每个 QSerialPortInfo 对象中提取串口名称（如 "COM1"、"COM2" 等）
        // 并将该名称添加到 portNames 字符串列表中
        portNames.append(info.portName());
    }

    // 使用 std::sort 函数对 portNames 列表进行排序
    // 第三个参数是 Lambda 表达式，定义排序规则：
    std::sort(portNames.begin(), portNames.end(),
        [](const QString &a, const QString &b) {
            // 创建正则表达式对象，用于匹配 "COM" 后跟数字的格式
            // "(\\d+)" 表示捕获一个或多个数字
            QRegularExpression comRegex("COM(\\d+)");

            // 使用正则表达式分别匹配两个串口名称字符串
            QRegularExpressionMatch matchA = comRegex.match(a);
            QRegularExpressionMatch matchB = comRegex.match(b);

            // 判断两个字符串是否都成功匹配了 COM+数字 的格式
            if (matchA.hasMatch() && matchB.hasMatch()) {
                // 提取第一个捕获组（括号内的数字部分）并转换为整数
                int numA = matchA.captured(1).toInt();
                int numB = matchB.captured(1).toInt();
                
                // 按照数字大小进行比较，实现自然排序
                return numA < numB;
            }
            
            // 如果不匹配 COM+数字 格式（可能是其他类型的串口设备），
            // 则使用默认字符串比较
            return QString::compare(a, b, Qt::CaseInsensitive) < 0;
        });

    // 遍历已经排序好的串口名称列表
    for (const QString &portName : portNames) {
        // 将每个串口名称作为一项添加到 comboBox_port 下拉框控件中
        // 这样用户界面上就会显示按数字大小排列的串口列表
        // （COM1, COM2, ..., COM9, COM10, ...）
        ui->comboBox_port->addItem(portName);
    }
} // 刷新串口列表