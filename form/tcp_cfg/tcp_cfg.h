//
// Created by CN_ZM on 2025/11/6.
//

#ifndef CLION_64_TCP_CFG_H
#define CLION_64_TCP_CFG_H

#include <QDialog>

QT_BEGIN_NAMESPACE

namespace Ui
{
    class tcp_cfg;
}

QT_END_NAMESPACE

class tcp_cfg : public QDialog
{
    Q_OBJECT

public:
    explicit tcp_cfg(QWidget* parent = nullptr);
    ~tcp_cfg() override;

private slots:
    // 初始化函数
    void init();

    // 模式切换槽函数
    void on_comboBox_mode_currentIndexChanged(int index);

    // 刷新本机IP按钮的槽函数
    void on_pushButton_refreshIp_clicked();

    // 连接按钮的槽函数
    void on_pushButton_connect_clicked();

    // 断开按钮的槽函数
    void on_pushButton_disconnect_clicked();

    // 关闭按钮的槽函数
    void on_pushButton_close_clicked();

private:
    Ui::tcp_cfg* ui;

    // 刷新本机IP列表
    void refreshLocalIp();

    // 写入TCP配置
    void writeTcpConfig();

    // 更新UI显示状态
    void updateStatusDisplay();

signals:
    void tcpConnectionEstablished();  // TCP连接建立信号
};

#endif //CLION_64_TCP_CFG_H
