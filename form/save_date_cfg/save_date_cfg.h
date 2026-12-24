#ifndef MESSAGE_TRANSCEIVER_SAVE_DATE_CFG_H
#define MESSAGE_TRANSCEIVER_SAVE_DATE_CFG_H

#include <QDialog>
#include <QFile>
#include <QTextStream>
#include <QTimer>
#include <QDateTime>

QT_BEGIN_NAMESPACE
namespace Ui {
    class save_date_cfg;
}
QT_END_NAMESPACE

class save_date_cfg : public QDialog {
    Q_OBJECT

public:
    explicit save_date_cfg(QWidget* parent = nullptr);
    ~save_date_cfg() override;
    
    // 获取实例的方法
    static save_date_cfg* getInstance();
    
    // 数据记录接口
    void recordSerialData(const QString& type, int length, const QByteArray& data);
    void recordTcpUdpData(const QString& type, const QString& sender, const QString& receiver,
                         int senderPort, int receiverPort, int length, const QByteArray& data);
    
    // 获取记录状态
    bool getRecordingStatus() const { return isRecording; }
    int getCurrentRecordCount() const { return currentRecordCount; }

private slots:
    /*初始化函数*/
    void init();
    
    /*按钮函数*/
    void on_pushButton_startRecord_clicked();     // 开始记录
    void on_pushButton_stopRecord_clicked();      // 停止记录
    void on_pushButton_dialogClose_clicked();     // 关闭按钮

private:
    Ui::save_date_cfg* ui;
    
    // 记录配置
    bool isRecording;              // 是否正在记录
    bool isRecordByTime;           // true=按时间记录，false=按条数记录
    int recordDuration;            // 记录时长（秒）
    int recordCount;               // 记录条数
    int currentRecordCount;        // 当前已记录条数
    QTimer* recordTimer;           // 记录定时器
    QDateTime recordStartTime;     // 记录开始时间
    
    // 文件操作
    QFile* recordFile;             // 记录文件
    QTextStream* recordStream;     // 文件流
    
    // 记录模式
    QString currentProtocol;       // 当前协议类型（串口/TCP/UDP）
    
    // 辅助函数
    void updateRecordStatus();     // 更新记录状态显示
    bool startRecording();         // 开始记录
    void stopRecording();          // 停止记录
    bool createRecordFile();       // 创建记录文件（成功返回true，取消或打开失败返回false）
    void writeCsvHeader();         // 写入CSV表头
    void onRecordTimeout();        // 记录超时处理
    void checkRecordLimit();       // 检查记录限制
    
    static save_date_cfg* instance;  // 单例静态实例指针
};

#endif //MESSAGE_TRANSCEIVER_SAVE_DATE_CFG_H
