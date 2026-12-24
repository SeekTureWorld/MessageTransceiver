#ifndef CLION_64_UART_CFG_H
#define CLION_64_UART_CFG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui {
    class uart_cfg;
}
QT_END_NAMESPACE

class uart_cfg : public QDialog {
    Q_OBJECT

public:
    explicit uart_cfg(QWidget* parent = nullptr);
    ~uart_cfg() override;
    
    // 获取实例的方法
    static uart_cfg* getInstance();

private slots:
    /*初始化函数*/
    void init();

    /*按钮函数*/
    void on_pushButton_dialogClose_clicked();   //关闭按钮的槽函数
    void on_pushButton_portRefresh_clicked();   //刷新按钮的槽函数
    void on_pushButton_portConnect_clicked();   //连接按钮的槽函数
    void on_pushButton_portDisconnect_clicked();//断开按钮的槽函数
    void on_pushButton_refreshCfg_clicked();    //刷新配置按钮的槽函数

private:
    Ui::uart_cfg* ui;
    
    // 刷新串口列表的函数
    void refreshSerialPorts();
    
    // 写入串口配置的函数
    void write_serial_cfg();

signals:
    void serialConnectionEstablished();  // 串口连接建立信号
};

#endif //CLION_64_UART_CFG_H