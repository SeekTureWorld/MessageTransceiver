//
// Created by CN_ZM on 2025/10/31.
//

#ifndef CLION_64_MAINWINDOW_H
#define CLION_64_MAINWINDOW_H

#include <QMainWindow>
#include <QResizeEvent>
#include <QTimer>
#include <QDateTime>
#include <QLabel>
#include <QByteArray>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QDir>
#include <QTableWidget>
#include <QHeaderView>
#include <QVector>
#include <QShowEvent>
#include <QEvent>
#include <QCheckBox>
#include "../theme_settings/theme_config.h"

class ThemeSettings;   // 前向声明，避免公开依赖对话框头

class uart;
class save_date_cfg;

QT_BEGIN_NAMESPACE
namespace Ui {
    class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* obj, QEvent* event) override;

    // 主题设置
    void applyTheme(const ThemeConfig& t, bool save);
    void on_action_themeSettings_triggered();
    void onTableResizeTimeout();

private:
    Ui::MainWindow* ui;

    // 定时器
    QTimer* statusTimer;
    QTimer* autoSendTimer;
    QTimer* frameTimer_;        // 串口自动断帧定时器
    QTimer* highlightTimer_;    // 接收表格高亮复位定时器
    
    // 状态栏标签
    QLabel* timeLabel;
    QLabel* serialLabel;
    QLabel* TCPLabel;
    QLabel* UDPLabel;
    QLabel* recordLabel;
    
    // 串口接收数据缓冲区
    QByteArray receivedDataBuffer_;
    
    // 接收表格高亮相关
    QMap<int, QString> prevRecvValues_;  // 上一次接收值（行号→显示值）
    QByteArray lastRecvData_;            // 上一次接收的原始数据

    // 接收表格标志位筛选
    bool recvFilterEnabled_ = false;          // 标志位筛选开关（勾选即冻结配置）
    bool recvFilterArmed_ = false;            // 已应用（开始按标志位过滤）
    QMap<int, uchar> flagExpectedBytes_;      // 标志位：字节号 -> 预期原始字节
    bool matchFlagBits(const QByteArray& data); // 判断数据是否满足全部标志位

    // 接收表格列宽自适应（随框大小调整 + 最低列宽 + 滚动条）
    void resizeTableColumns(QTableWidget* table);
    QTimer* tableResizeTimer_ = nullptr;  // 防重入：resize 事件延迟到布局稳定后计算

    // 发送表格字节号重复检测（200ms 周期）
    QTimer* dupIndexTimer_ = nullptr;
    void fillByteIndexForRow(QTableWidget* table, int row);  // 新行自动生成字节号

    // 主题配置与可运行时变更的颜色
    ThemeConfig theme_;
    QColor flagRowColor_;          // 标志行底色（来自主题，可运行时变更）
    QColor changeHighlightColor_;  // 字节变化高亮色（来自主题）
    QColor recordIdleColor_;       // 数据记录标签：空闲色（来自主题）
    QColor recordActiveColor_;     // 数据记录标签：记录中色（来自主题）
    QColor zebraColor_;            // 表格斑马纹交替行底色（来自主题）
    QColor connOkColor_;           // 状态栏连接标签：已连接（来自主题）
    QColor connBadColor_;          // 状态栏连接标签：未连接（来自主题）

    // 接收表格"标志"行整行高亮
    void onFlagCheckBoxToggled();        // 标志复选框状态变化
    void applyFlagRowColor(int row, bool on);  // 整行（非控件列）着色/去色
    void refreshAllFlagRowColors();      // 遍历所有行按复选框状态刷新

    // 发送处理数据函数
    QByteArray sendDataProcess(const std::string& data, bool isHex);
    
    // 接收数据直接表格显示函数
    QString showReceiveData(const QByteArray& data, bool isHex);

    // 接收数据公共处理（表格刷新 + 显示区追加 + 数据记录 + 自动清除）
    void processReceivedData(const QByteArray& data,
                             const QString& protocol,
                             const QString& peerAddress,
                             const QString& localAddress,
                             int peerPort,
                             int localPort,
                             bool isTcpUdp);

    /*表格相关函数*/
    void formSaveTemplate (const QTableWidget* table);  //保存模板
    void formLoadTemplate (QTableWidget* table);    //载入模板
    QStringList parseCsvLine(const QString& line);  //解析CSV行

    
private slots:
    /*初始化函数*/
    void init();
    /*表格相关处理*/
    void on_pushButton_formSendAddRow_clicked();    //增加行
    void on_pushButton_formSendDeleteRow_clicked(); //删除行
    void on_pushButton_formSendClearData_clicked(); //清除选中单元格内容
    void on_pushButton_formSendSaveTemplate_clicked();  //保存模板
    void on_pushButton_formSendLoadTemplate_clicked();  //载入模板
    void on_pushButton_formMakeSendData_clicked();  //生成发送数据

    void on_pushButton_formRecvAddRow_clicked();    //增加行
    void on_pushButton_formRecvDeleteRow_clicked(); //删除行
    void on_pushButton_formRecvClearData_clicked(); //清除选中单元格内容
    void on_pushButton_formRecvSaveTemplate_clicked();  //保存模板
    void on_pushButton_formRecvLoadTemplate_clicked();  //载入模板
    void on_checkBox_recvFilter_stateChanged(int state);     //标志位筛选开关
    void on_pushButton_recvFilterApply_clicked();            //应用标志位筛选
    void showRecvDataOnForm(const QByteArray& receivedData);  //表格显示接收数据
    void resetRecvHighlight();  //复位接收表格高亮
    void onRecvBaseChanged();   //接收表格进制切换时立即刷新
    void checkDuplicateSendIndexes();  //发送表格重复字节号标红


    /*菜单选项*/
    void on_action_serialSet_triggered();   //串口设置界面
    void on_action_UDPSet_triggered();  //UDP设置界面
    void on_action_TCPSet_triggered();  //TCP设置界面
    void on_action_SaveDate_triggered();  //数据记录界面
    void updateStatusBar(); //更新状态栏处理

    /*发送接收处理*/
    void on_pushButton_sendData_clicked();  //手动发送数据处理
    void on_pushButton_sendDataClear_clicked();  //清空发送数据输入框
    void on_pushButton_sendDataViewerClear_clicked();   //清除发送记录
    void on_pushButton_receiveDataViewerClear_clicked();    //清除接收数据处理
    void checkLimitDataViewerLines();   //保留最新500条记录
    bool onSendData();  //发送数据处理
    void onAutoSend();// 自动发送处理
    void on_checkBox_autoSend_stateChanged();   //自动发送按钮处理
    void handleSerialData();    //处理串口数据接收
    void handleUdpData();   //处理UDP数据接收
    void handleTcpData();   //处理TCP数据接收
    void setupTcpSignals(); //一次性建立TCP信号连接
    void setupUdpSignals(); //一次性建立UDP信号连接
    void setupSerialSignals(); //一次性建立串口信号连接
};

#endif //CLION_64_MAINWINDOW_H