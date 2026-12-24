//
// Created by CN_ZM on 2025/11/6.
//

#include "tcp_cfg.h"
#include "ui_tcp_cfg.h"

#include <QMessageBox>
#include <QNetworkInterface>
#include <QStandardItemModel>

#include "../../src/tcp.h"

tcp_cfg::tcp_cfg(QWidget* parent) :
    QDialog(parent), ui(new Ui::tcp_cfg)
{
    ui->setupUi(this);
    init();
}

tcp_cfg::~tcp_cfg()
{
    delete ui;
}

void tcp_cfg::init()
{
    // 初始化模式选择下拉框
    ui->comboBox_mode->addItem("客户端模式", static_cast<int>(tcp::Mode::Client));
    ui->comboBox_mode->addItem("服务端模式", static_cast<int>(tcp::Mode::Server));
    ui->comboBox_mode->setCurrentIndex(0);  // 默认客户端模式

    // 刷新本机IP列表
    refreshLocalIp();

    // 根据模式更新UI
    on_comboBox_mode_currentIndexChanged(0);

    // 更新状态显示
    updateStatusDisplay();
}

void tcp_cfg::refreshLocalIp()
{
    ui->comboBox_localIp->clear();

    // 用 QStandardItemModel 以便禁用不可选的分组标题行
    auto* model = new QStandardItemModel(ui->comboBox_localIp);
    ui->comboBox_localIp->setModel(model);

    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();

    for (const QNetworkInterface& iface : ifaces) {
        // 收集该网卡所有 IPv4 地址（排除回环）
        QStringList ipList;
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry& entry : entries) {
            const QHostAddress& addr = entry.ip();
            if (addr.protocol() == QAbstractSocket::IPv4Protocol &&
                addr != QHostAddress::LocalHost && !addr.isNull()) {
                ipList.append(addr.toString());
            }
        }

        const bool isUp = (iface.flags() & QNetworkInterface::IsUp);
        const QString stateTag = isUp ? QString() : QString("  [未连接]");
        const QString nicName = iface.humanReadableName();

        if (ipList.isEmpty()) {
            // 无 IPv4 地址：仍显示网卡，但整行不可选
            const QString tag = isUp ? "  [无 IPv4]" : "  [未连接/无 IPv4]";
            auto* item = new QStandardItem(nicName + tag);
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
            model->appendRow(item);
        } else {
            // 先加一个不可选的分组标题行
            auto* header = new QStandardItem(nicName + stateTag);
            header->setFlags(header->flags() & ~Qt::ItemIsEnabled);
            model->appendRow(header);

            // 该网卡下每个 IPv4 占一行
            for (const QString& ip : ipList) {
                auto* ipItem = new QStandardItem("    " + ip);
                ipItem->setData(ip);   // data 存纯 IP 字符串
                model->appendRow(ipItem);
            }
        }
    }

    // 分隔线 + "所有网卡" 选项
    ui->comboBox_localIp->insertSeparator(model->rowCount());
    auto* allItem = new QStandardItem("所有网卡  [ 0.0.0.0 ]");
    allItem->setData("0.0.0.0");
    model->appendRow(allItem);
}

void tcp_cfg::on_comboBox_mode_currentIndexChanged(int index)
{
    tcp::Mode mode = static_cast<tcp::Mode>(ui->comboBox_mode->itemData(index).toInt());

    if (mode == tcp::Mode::Client) {
        // 客户端模式：需要服务器IP和端口
        ui->label_localIp->setEnabled(false);
        ui->comboBox_localIp->setEnabled(false);
        ui->label_localPort->setEnabled(false);
        ui->lineEdit_localPort->setEnabled(false);
        ui->pushButton_refreshIp->setEnabled(false);

        ui->label_serverIp->setEnabled(true);
        ui->lineEdit_serverIp->setEnabled(true);
        ui->label_serverPort->setEnabled(true);
        ui->lineEdit_serverPort->setEnabled(true);
    } else {
        // 服务端模式：需要本机IP和监听端口
        ui->label_localIp->setEnabled(true);
        ui->comboBox_localIp->setEnabled(true);
        ui->label_localPort->setEnabled(true);
        ui->lineEdit_localPort->setEnabled(true);
        ui->pushButton_refreshIp->setEnabled(true);

        ui->label_serverIp->setEnabled(false);
        ui->lineEdit_serverIp->setEnabled(false);
        ui->label_serverPort->setEnabled(false);
        ui->lineEdit_serverPort->setEnabled(false);
    }
}

void tcp_cfg::on_pushButton_refreshIp_clicked()
{
    refreshLocalIp();
}

void tcp_cfg::on_pushButton_connect_clicked()
{
    writeTcpConfig();

    tcp* tcpInstance = tcp::getInstance();
    bool success = tcpInstance->connect();

    if (success) {
        if (tcpInstance->getMode() == tcp::Mode::Client) {
            QMessageBox::information(this, "连接成功", 
                QString("已连接到服务器 %1:%2")
                .arg(tcpInstance->getServerIp())
                .arg(tcpInstance->getServerPort()));
        } else {
            QMessageBox::information(this, "监听成功", 
                QString("正在监听 %1:%2")
                .arg(tcpInstance->getLocalIp())
                .arg(tcpInstance->getLocalPort()));
        }
        emit tcpConnectionEstablished();
    } else {
        if (tcpInstance->getMode() == tcp::Mode::Client) {
            QMessageBox::warning(this, "连接失败", "无法连接到服务器");
        } else {
            QMessageBox::warning(this, "监听失败", "无法开始监听");
        }
    }

    updateStatusDisplay();
}

void tcp_cfg::on_pushButton_disconnect_clicked()
{
    tcp* tcpInstance = tcp::getInstance();
    tcpInstance->disconnect();

    QMessageBox::information(this, "断开成功", "TCP连接已断开");
    updateStatusDisplay();
}

void tcp_cfg::on_pushButton_close_clicked()
{
    this->reject();
}

void tcp_cfg::writeTcpConfig()
{
    tcp* tcpInstance = tcp::getInstance();

    // 设置模式
    int modeIndex = ui->comboBox_mode->currentIndex();
    tcp::Mode mode = static_cast<tcp::Mode>(ui->comboBox_mode->itemData(modeIndex).toInt());
    tcpInstance->setMode(mode);

    // 设置本机参数（服务端模式使用）
    tcpInstance->setLocalIp(ui->comboBox_localIp->currentData().toString());
    tcpInstance->setLocalPort(ui->lineEdit_localPort->text().toUShort());

    // 设置服务器参数（客户端模式使用）
    tcpInstance->setServerIp(ui->lineEdit_serverIp->text());
    tcpInstance->setServerPort(ui->lineEdit_serverPort->text().toUShort());
}

void tcp_cfg::updateStatusDisplay()
{
    tcp* tcpInstance = tcp::getInstance();

    if (tcpInstance->isConnected()) {
        if (tcpInstance->getMode() == tcp::Mode::Client) {
            ui->label_status->setText(QString("状态：已连接到 %1:%2")
                .arg(tcpInstance->getServerIp())
                .arg(tcpInstance->getServerPort()));
        } else {
            ui->label_status->setText(QString("状态：正在监听 %1:%2")
                .arg(tcpInstance->getLocalIp())
                .arg(tcpInstance->getLocalPort()));
        }
    } else {
        ui->label_status->setText("状态：未连接");
    }
}
