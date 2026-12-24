//
// Created by CN_ZM on 2025/11/6.
//

#ifndef CLION_64_UDP_CFG_H
#define CLION_64_UDP_CFG_H

#include <QDialog>


QT_BEGIN_NAMESPACE

namespace Ui
{
    class udp_cfg;
}

QT_END_NAMESPACE

class udp_cfg : public QDialog
{
    Q_OBJECT

public:
    explicit udp_cfg(QWidget* parent = nullptr);
    ~udp_cfg() override;

private slots:
    //初始化函数
    void init();

    // 关闭按钮的槽函数
    void on_pushButton_dialogClose_clicked();

    // 刷新按钮的槽函数
    void on_pushButton_localIPRefresh_clicked();

    // 连接按钮的槽函数
    void on_pushButton_connect_clicked();

    // 断开按钮的槽函数
    void on_pushButton_disconnect_clicked();

private:
    Ui::udp_cfg* ui;

    //刷新本机IP函数
    void refreshLocalIP();

    //写入网络配置的函数
    void write_UDPnetwork_cfg();

signals:
    void udpConnectionEstablished();  // UDP连接建立信号
};


#endif //CLION_64_UDP_CFG_H