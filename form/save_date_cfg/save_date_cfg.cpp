#include "save_date_cfg.h"
#include "ui_save_date_cfg.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QDir>
#include <QDebug>

// 单例实例
save_date_cfg* save_date_cfg::instance = nullptr;

save_date_cfg::save_date_cfg(QWidget* parent) :
    QDialog(parent),
    ui(new Ui::save_date_cfg) {
    ui->setupUi(this);
    init();
}

save_date_cfg::~save_date_cfg() {
    stopRecording();
    delete ui;
}

save_date_cfg* save_date_cfg::getInstance() {
    if (!instance) {
        instance = new save_date_cfg();
    }
    return instance;
}

void save_date_cfg::init() {
    isRecording = false;
    recordTimer = new QTimer(this);
    recordFile = nullptr;
    recordStream = nullptr;
    currentRecordCount = 0;

    // 连接定时器信号
    connect(recordTimer, &QTimer::timeout, this, &save_date_cfg::onRecordTimeout);

    // 更新状态显示
    updateRecordStatus();
}

void save_date_cfg::on_pushButton_startRecord_clicked() {
    if (startRecording()) {
        ui->pushButton_startRecord->setEnabled(false);
        ui->pushButton_stopRecord->setEnabled(true);
        ui->radioButton_byTime->setEnabled(false);
        ui->radioButton_byCount->setEnabled(false);
        ui->spinBox_hours->setEnabled(false);
        ui->spinBox_minutes->setEnabled(false);
        ui->spinBox_seconds->setEnabled(false);
        ui->spinBox_count->setEnabled(false);
    }
}

void save_date_cfg::on_pushButton_stopRecord_clicked() {
    stopRecording();
    ui->pushButton_startRecord->setEnabled(true);
    ui->pushButton_stopRecord->setEnabled(false);
    ui->radioButton_byTime->setEnabled(true);
    ui->radioButton_byCount->setEnabled(true);
    ui->spinBox_hours->setEnabled(true);
    ui->spinBox_minutes->setEnabled(true);
    ui->spinBox_seconds->setEnabled(true);
    ui->spinBox_count->setEnabled(true);
}

void save_date_cfg::on_pushButton_dialogClose_clicked() {
    this->reject();
}

bool save_date_cfg::startRecording() {
    // 读取配置
    isRecordByTime = ui->radioButton_byTime->isChecked();

    if (isRecordByTime) {
        int hours = ui->spinBox_hours->value();
        int minutes = ui->spinBox_minutes->value();
        int seconds = ui->spinBox_seconds->value();
        recordDuration = hours * 3600 + minutes * 60 + seconds;

        if (recordDuration <= 0) {
            QMessageBox::warning(this, "配置错误", "请设置有效的记录时间");
            return false;
        }
    } else {
        recordCount = ui->spinBox_count->value();
        if (recordCount <= 0) {
            QMessageBox::warning(this, "配置错误", "请设置有效的记录条数");
            return false;
        }
    }

    // 创建文件（取消或打开失败则中止记录，避免"记录中"假状态丢数据）
    if (!createRecordFile()) {
        return false;
    }

    // 初始化记录状态
    currentRecordCount = 0;
    recordStartTime = QDateTime::currentDateTime();
    isRecording = true;

    // 启动定时器（每秒更新一次状态）
    recordTimer->start(1000);

    updateRecordStatus();
    return true;
}

void save_date_cfg::stopRecording() {
    isRecording = false;
    recordTimer->stop();

    if (recordStream) {
        delete recordStream;
        recordStream = nullptr;
    }

    if (recordFile && recordFile->isOpen()) {
        recordFile->close();
    }

    if (recordFile) {
        delete recordFile;
        recordFile = nullptr;
    }
    
    // 重置协议类型，确保下次记录时能正确写入表头
    currentProtocol = "";
    currentRecordCount = 0;

    updateRecordStatus();
}

bool save_date_cfg::createRecordFile() {
    // 选择保存路径
    QString fileName = QFileDialog::getSaveFileName(
        this,
        tr("保存数据记录"),
        QDir::homePath() + "/record_" + QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".csv",
        tr("CSV文件 (*.csv);;所有文件 (*)")
    );

    if (fileName.isEmpty()) {
        return false;
    }

    // 确保文件扩展名为.csv
    if (!fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        fileName += ".csv";
    }

    // 创建文件
    recordFile = new QFile(fileName);
    if (!recordFile->open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "错误", "无法创建文件: " + fileName);
        delete recordFile;
        recordFile = nullptr;
        return false;
    }

    // 创建文本流
    recordStream = new QTextStream(recordFile);
    recordStream->setEncoding(QStringConverter::Utf8);

    // 写入BOM
    QByteArray bom = QByteArray::fromHex("EFBBBF");
    recordFile->write(bom);
    
    // 立即写入表头（使用默认TCP表头）
    writeCsvHeader();
    currentProtocol = "tcp";  // 设置协议类型，避免重复写入表头

    // 使用UI状态提示代替阻塞弹窗
    ui->label_statusValue->setText("记录已开始");
    ui->label_statusValue->setStyleSheet("color: green; font-weight: bold;");

    return true;
}

void save_date_cfg::writeCsvHeader() {
    if (!recordStream) return;

    // 使用统一表头，串口记录时发送方/接收方/端口字段为空
    *recordStream << "时间戳,类型,发送方,接收方,发送端口,接收端口,长度(字节),数据\n";
}

void save_date_cfg::recordSerialData(const QString& type, int length, const QByteArray& data) {
    if (!isRecording || !recordStream) return;

    // 第一次记录时写入表头
    if (currentProtocol.isEmpty()) {
        currentProtocol = "serial";
        writeCsvHeader();
    }
    
    currentRecordCount++;

    // 时间戳格式：2026-05-21 15:54:23.123，添加单引号前缀强制Excel识别为文本
    QString timestamp = "'" + QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString dataHex = data.toHex(' ').toUpper();

    // 串口数据：发送方/接收方/端口字段为空
    *recordStream << timestamp << ","
                  << type << ","
                  << ","  // 发送方（空）
                  << ","  // 接收方（空）
                  << ","  // 发送端口（空）
                  << ","  // 接收端口（空）
                  << length << ","
                  << dataHex << "\n";

    // 刷新缓冲区
    recordStream->flush();

    // 使用 QTimer::singleShot 异步检查限制，避免阻塞主线程
    QTimer::singleShot(0, this, &save_date_cfg::checkRecordLimit);
    updateRecordStatus();
}

void save_date_cfg::recordTcpUdpData(const QString& type, const QString& sender, const QString& receiver,
                                   int senderPort, int receiverPort, int length, const QByteArray& data) {
    if (!isRecording || !recordStream) return;

    // 第一次记录时写入表头
    if (currentProtocol.isEmpty()) {
        currentProtocol = (type == "TCP" || type.contains("TCP")) ? "tcp" : "udp";
        writeCsvHeader();
    }
    
    currentRecordCount++;

    // 时间戳格式：2026-05-21 15:54:23.123，添加单引号前缀强制Excel识别为文本
    QString timestamp = "'" + QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString dataHex = data.toHex(' ').toUpper();

    *recordStream << timestamp << ","
                  << type << ","
                  << sender << ","
                  << receiver << ","
                  << senderPort << ","
                  << receiverPort << ","
                  << length << ","
                  << dataHex << "\n";

    // 刷新缓冲区
    recordStream->flush();

    // 使用 QTimer::singleShot 异步检查限制，避免阻塞主线程
    QTimer::singleShot(0, this, &save_date_cfg::checkRecordLimit);
    updateRecordStatus();
}

void save_date_cfg::onRecordTimeout() {
    if (!isRecording) return;

    // 更新状态显示
    updateRecordStatus();

    // 检查时间限制
    if (isRecordByTime) {
        int elapsed = recordStartTime.secsTo(QDateTime::currentDateTime());
        if (elapsed >= recordDuration) {
            stopRecording();
            // 使用UI状态提示代替阻塞弹窗
            ui->label_statusValue->setText("记录完成");
            ui->label_statusValue->setStyleSheet("color: blue; font-weight: bold;");

            // 恢复控件状态
            ui->pushButton_startRecord->setEnabled(true);
            ui->pushButton_stopRecord->setEnabled(false);
            ui->radioButton_byTime->setEnabled(true);
            ui->radioButton_byCount->setEnabled(true);
            ui->spinBox_hours->setEnabled(true);
            ui->spinBox_minutes->setEnabled(true);
            ui->spinBox_seconds->setEnabled(true);
            ui->spinBox_count->setEnabled(true);
        }
    }
}

void save_date_cfg::checkRecordLimit() {
    if (!isRecording) return;

    // 检查条数限制
    if (!isRecordByTime && currentRecordCount >= recordCount) {
        stopRecording();
        // 使用UI状态提示代替阻塞弹窗
        ui->label_statusValue->setText("记录完成");
        ui->label_statusValue->setStyleSheet("color: blue; font-weight: bold;");

        // 恢复控件状态
        ui->pushButton_startRecord->setEnabled(true);
        ui->pushButton_stopRecord->setEnabled(false);
        ui->radioButton_byTime->setEnabled(true);
        ui->radioButton_byCount->setEnabled(true);
        ui->spinBox_hours->setEnabled(true);
        ui->spinBox_minutes->setEnabled(true);
        ui->spinBox_seconds->setEnabled(true);
        ui->spinBox_count->setEnabled(true);
    }
}

void save_date_cfg::updateRecordStatus() {
    if (isRecording) {
        ui->label_statusValue->setText("记录中...");
        ui->label_statusValue->setStyleSheet("color: green; font-weight: bold;");

        // 计算已用时间
        int elapsed = recordStartTime.secsTo(QDateTime::currentDateTime());
        int hours = elapsed / 3600;
        int minutes = (elapsed % 3600) / 60;
        int seconds = elapsed % 60;
        ui->label_elapsedValue->setText(
            QString("%1:%2:%3")
                .arg(hours, 2, 10, QChar('0'))
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
        );

        ui->label_countValue->setText(QString("%1 条").arg(currentRecordCount));
    } else {
        ui->label_statusValue->setText("未记录");
        ui->label_statusValue->setStyleSheet("color: black;");
        ui->label_elapsedValue->setText("00:00:00");
        ui->label_countValue->setText("0 条");
    }
}
