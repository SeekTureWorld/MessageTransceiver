//
// Created by CN_ZM on 2025/11/6.
//

// You may need to build the project (run Qt uic code generator) to get "ui_udp_cfg.h" resolved

#include "udp_cfg.h"

#include <QMessageBox>

#include "ui_udp_cfg.h"

#include <qnetworkinterface.h>
#include <QStandardItemModel>

#include "../../src/udp.h"

class QNetworkInterface;

namespace {
constexpr int RoleKind = Qt::UserRole + 1;
constexpr int RoleInterface = Qt::UserRole + 2;
constexpr int RoleSourceIp = Qt::UserRole + 3;

const QString KindAll = QStringLiteral("all");
const QString KindAuto = QStringLiteral("auto");
const QString KindIp = QStringLiteral("ip");

QStringList ipv4ListOfIface(const QNetworkInterface& iface)
{
    QStringList result;
    const QList<QNetworkAddressEntry> entries = iface.addressEntries();
    for (const QNetworkAddressEntry& entry : entries) {
        const QHostAddress& addr = entry.ip();
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isNull()) {
            result.append(addr.toString());
        }
    }
    return result;
}

QString preferredIpv4(const QStringList& addresses)
{
    for (const QString& ip : addresses) {
        const QHostAddress addr(ip);
        if (addr.protocol() == QAbstractSocket::IPv4Protocol &&
            (addr.toIPv4Address() & 0xFFFF0000u) != 0xA9FE0000u) {
            return ip;
        }
    }
    return addresses.isEmpty() ? QString() : addresses.first();
}
}

udp_cfg::udp_cfg(QWidget* parent) :
    QDialog(parent), ui(new Ui::udp_cfg)
{
    ui->setupUi(this);
    init();
}   // 构造函数

udp_cfg::~udp_cfg()
{
    delete ui;
}   // 析构函数

void udp_cfg::init()
{
    refreshLocalIP();
}   // 初始化函数

void udp_cfg::refreshLocalIP()
{
    QString oldKind;
    QString oldInterface;
    QString oldIp;
    if (auto* oldModel = qobject_cast<QStandardItemModel*>(ui->comboBox_localIP->model())) {
        QStandardItem* oldItem = oldModel->item(ui->comboBox_localIP->currentIndex());
        if (oldItem && oldItem->data(RoleKind).isValid()) {
            oldKind = oldItem->data(RoleKind).toString();
            oldInterface = oldItem->data(RoleInterface).toString();
            oldIp = oldItem->data(RoleSourceIp).toString();
        }
    }

    ui->comboBox_localIP->clear();

    auto* model = new QStandardItemModel(ui->comboBox_localIP);
    ui->comboBox_localIP->setModel(model);

    int firstRunningAutoRow = -1;
    int firstAutoRow = -1;

    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& iface : ifaces) {
        const QNetworkInterface::InterfaceFlags flags = iface.flags();
        const bool isLoopback = flags & QNetworkInterface::IsLoopBack;
        const QString interfaceId = isLoopback
            ? udp::LoopbackInterfaceId
            : iface.name();

        const QStringList ipList = ipv4ListOfIface(iface);
        const bool isUp = flags & QNetworkInterface::IsUp;
        const bool isRunning = flags & QNetworkInterface::IsRunning;
        const bool canMulticast = flags & QNetworkInterface::CanMulticast;
        const QString stateTag = isLoopback
            ? QStringLiteral("  [本机回环]")
            : (isRunning
                ? (canMulticast ? QString() : QString("  [不支持组播]"))
                : (isUp ? QString("  [网线未连接]") : QString("  [已禁用]")));
        const QString displayName = isLoopback
            ? QStringLiteral("本机回环 Loopback")
            : iface.humanReadableName();

        auto* header = new QStandardItem(displayName + stateTag);
        header->setFlags(header->flags() & ~Qt::ItemIsEnabled);
        model->appendRow(header);

        const QString preferred = preferredIpv4(ipList);
        const QString autoText = preferred.isEmpty()
            ? QStringLiteral("    自动选择 IPv4（等待地址）")
            : QStringLiteral("    自动选择 IPv4（%1）").arg(preferred);

        auto* autoItem = new QStandardItem(autoText);
        autoItem->setData(KindAuto, RoleKind);
        autoItem->setData(interfaceId, RoleInterface);
        model->appendRow(autoItem);

        const int autoRow = model->rowCount() - 1;
        if (firstAutoRow < 0) {
            firstAutoRow = autoRow;
        }
        if (!isLoopback && isRunning &&
            (canMulticast || isLoopback) &&
            !preferred.isEmpty() && firstRunningAutoRow < 0) {
            firstRunningAutoRow = autoRow;
        }

        for (const QString& ip : ipList) {
            auto* ipItem = new QStandardItem(QStringLiteral("    指定 %1").arg(ip));
            ipItem->setData(KindIp, RoleKind);
            ipItem->setData(interfaceId, RoleInterface);
            ipItem->setData(ip, RoleSourceIp);
            model->appendRow(ipItem);
        }
    }

    ui->comboBox_localIP->insertSeparator(model->rowCount());
    auto* allItem = new QStandardItem(QStringLiteral("所有外部网卡（不含 127.0.0.1）  [ 0.0.0.0 ]"));
    allItem->setData(KindAll, RoleKind);
    allItem->setData(udp::AllInterfacesId, RoleInterface);
    model->appendRow(allItem);
    const int allRow = model->rowCount() - 1;

    auto findRow = [model](const QString& kind, const QString& ifaceId, const QString& ip) {
        for (int r = 0; r < model->rowCount(); ++r) {
            const QStandardItem* item = model->item(r);
            if (!item || !(item->flags() & Qt::ItemIsEnabled)) {
                continue;
            }
            if (item->data(RoleKind).toString() != kind) {
                continue;
            }
            if (item->data(RoleInterface).toString().compare(ifaceId, Qt::CaseInsensitive) != 0) {
                continue;
            }
            if (kind == KindIp && item->data(RoleSourceIp).toString() != ip) {
                continue;
            }
            return r;
        }
        return -1;
    };

    int selectedRow = -1;

    // 优先保留刷新前界面上的选择（即使用户尚未点连接）。
    if (!oldKind.isEmpty()) {
        selectedRow = findRow(oldKind, oldInterface, oldIp);
    }

    // 其次恢复 udp 单例中已经生效的配置，兼容旧版本仅保存 IP 的方式。
    if (selectedRow < 0) {
        const udp* cfg = udp::getInstance();
        const QString configuredIface = cfg->getInterfaceId();
        const QString sourceIp = cfg->getSourceIpOverride();

        if (configuredIface == udp::AllInterfacesId) {
            selectedRow = allRow;
        } else if (!configuredIface.isEmpty()) {
            selectedRow = findRow(sourceIp.isEmpty() ? KindAuto : KindIp,
                                  configuredIface, sourceIp);
        } else {
            const QString legacyIp = sourceIp.isEmpty() ? cfg->getLocalIp() : sourceIp;
            if (!legacyIp.isEmpty()) {
                for (int r = 0; r < model->rowCount(); ++r) {
                    const QStandardItem* item = model->item(r);
                    if (item && item->data(RoleKind).toString() == KindIp &&
                        item->data(RoleSourceIp).toString() == legacyIp) {
                        selectedRow = r;
                        break;
                    }
                }
            }
        }
    }

    if (selectedRow < 0) {
        selectedRow = firstRunningAutoRow >= 0 ? firstRunningAutoRow
                     : firstAutoRow >= 0 ? firstAutoRow
                                         : allRow;
    }

    ui->comboBox_localIP->setCurrentIndex(selectedRow);
}   // 刷新网卡选择函数

void udp_cfg::on_pushButton_localIPRefresh_clicked()
{
    refreshLocalIP();
}   // 刷新本机IP按钮的槽函数

void udp_cfg::on_pushButton_dialogClose_clicked()
{
    this->reject();
}   // 关闭按钮的槽函数

void udp_cfg::on_pushButton_connect_clicked()
{
    write_UDPnetwork_cfg();
    udp* udpInstance = udp::getInstance();
    QString UDPSendStatus =  udpInstance->udpSendOpen();
    QString UDPRecvStatus =  udpInstance->udpRecvOpen();

    // 先把 readyRead 挂好再弹窗：弹窗是模态的，期间到达的报文
    // 还没有任何槽函数接收，首次连接最容易丢掉第一批数据
    emit udpConnectionEstablished();

    const QString text = "发送：" + UDPSendStatus + "\n" + "接收：" + UDPRecvStatus;
    if (UDPSendStatus.startsWith("打开失败") || UDPRecvStatus.startsWith("打开失败")) {
        QMessageBox::warning(this, "UDP连接状态", text);
    } else {
        QMessageBox::information(this, "UDP连接状态", text);
    }
}   // 连接按钮的槽函数

void udp_cfg::on_pushButton_disconnect_clicked()
{
    udp* udpInstance = udp::getInstance();
    bool udpSendStatus = udpInstance->udpClose(udpInstance->udpSocket_Send);
    bool udpRecvStatus = udpInstance->udpClose(udpInstance->udpSocket_Recv);
    if (udpSendStatus && udpRecvStatus)
    {
        QMessageBox::information(this, "UDP断开状态", "断开成功");
        return;
    }
    if (!udpSendStatus)
    {
        QMessageBox::information(this, "UDP断开状态", "发送断开失败");
        return;
    }
    if (!udpRecvStatus)
    {
        QMessageBox::information(this, "UDP断开状态", "接收断开失败");
        return;
    }
}   // 断开按钮的槽函数

void udp_cfg::write_UDPnetwork_cfg()
{
    udp* udpInstance = udp::getInstance();

    QString kind = KindAuto;
    QString interfaceId;
    QString sourceIp;

    if (auto* model = qobject_cast<QStandardItemModel*>(ui->comboBox_localIP->model())) {
        const QStandardItem* item = model->item(ui->comboBox_localIP->currentIndex());
        if (item) {
            kind = item->data(RoleKind).toString();
            interfaceId = item->data(RoleInterface).toString();
            sourceIp = item->data(RoleSourceIp).toString();
        }
    }

    if (kind == KindAll || interfaceId == udp::AllInterfacesId) {
        udpInstance->setNetworkSelection(udp::AllInterfacesId, QString());
    } else if (kind == KindIp) {
        udpInstance->setNetworkSelection(interfaceId, sourceIp);
    } else {
        udpInstance->setNetworkSelection(interfaceId, QString());
    }

    udpInstance->setRecvGroupIp(ui->lineEdit_receiveIP->text());
    udpInstance->setRecvPort(ui->lineEdit_receivePort->text().toUInt());
    udpInstance->setSendGroupIp(ui->lineEdit_sendIP->text());
    udpInstance->setSendPort(ui->lineEdit_sendPort->text().toUInt());
}   // 写入网络配置的函数