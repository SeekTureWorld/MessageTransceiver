#include "mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QScrollArea>
#include <QMessageBox>
#include <QHash>
#include <QList>
#include <QTextBlock>
#include <QTextCursor>
#include "ui_mainwindow.h"
#include "../uart_cfg/uart_cfg.h"
#include "../tcp_cfg/tcp_cfg.h"
#include "../udp_cfg/udp_cfg.h"
#include "../save_date_cfg/save_date_cfg.h"
#include "../theme_settings/theme_settings.h"
#include "../../src/uart.h"
#include "../../src/udp.h"
#include "../../src/tcp.h"

// 接收表格"标志"行 / 字节变化高亮配色改为由主题(ThemeConfig)提供，可运行时变更

MainWindow::MainWindow(QWidget* parent) :
    QMainWindow(parent), 
    ui(new Ui::MainWindow) {
    ui->setupUi(this);
    init();
} // 构造函数

MainWindow::~MainWindow() {
    delete ui;
} // 析构函数

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
}

void MainWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    // 首帧布局完成后再计算列宽，避免拿到 0 宽
    resizeTableColumns(ui->tableWidget_sendData);
    resizeTableColumns(ui->tableWidget_receiveData);
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event)
{
    // 表格尺寸变化（含分隔条拖动 / 窗口缩放 / 最大化）时，延迟到布局稳定后再计算列宽，
    // 避免最大化瞬间读到旧 viewport 宽度而只给到最低列宽
    if (event->type() == QEvent::Resize
        && (obj == ui->tableWidget_sendData || obj == ui->tableWidget_receiveData)) {
        if (!tableResizeTimer_->isActive()) {
            tableResizeTimer_->start(0);
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::onTableResizeTimeout()
{
    resizeTableColumns(ui->tableWidget_sendData);
    resizeTableColumns(ui->tableWidget_receiveData);
}

// 应用主题：刷新 QSS 与可运行时变更的颜色，按需持久化
void MainWindow::applyTheme(const ThemeConfig& t, bool save)
{
    theme_ = t;
    flagRowColor_ = t.flagRow;
    changeHighlightColor_ = t.changeHighlight;
    recordIdleColor_ = t.recordIdle;
    recordActiveColor_ = t.recordActive;
    zebraColor_ = t.zebra;
    connOkColor_ = t.connOk;
    connBadColor_ = t.connBad;
    qApp->setStyleSheet(buildAppStyleSheet(theme_));
    refreshAllFlagRowColors();   // 标志行底色随主题即时刷新
    if (save) saveTheme(theme_);
}

// 打开"主题设置"对话框
void MainWindow::on_action_themeSettings_triggered()
{
    ThemeSettings dlg(theme_, this);
    connect(&dlg, &ThemeSettings::applyTheme, this, &MainWindow::applyTheme);
    dlg.exec();
}

// 列宽随表格可视宽度自适应：可用宽度足够则均分富余，不足则取最低列宽并出现横向滚动条
void MainWindow::resizeTableColumns(QTableWidget* table)
{
    if (!table) return;
    QHeaderView* h = table->horizontalHeader();
    const int avail = table->viewport()->width();
    const int n = table->columnCount();
    if (n <= 0 || avail <= 0) return;   // 尚未完成布局

    const int minCol = 60;              // 最低列宽
    int sumMin = minCol * n;

    if (avail >= sumMin) {
        int extra = avail - sumMin;
        int base = extra / n;
        int rem = extra % n;
        for (int c = 0; c < n; ++c) {
            h->resizeSection(c, minCol + base + (c < rem ? 1 : 0));
        }
    } else {
        for (int c = 0; c < n; ++c) {
            h->resizeSection(c, minCol);
        }
    }
}

void MainWindow::init()
{
    // 设置接收窗口只读
    ui->plainTextEdit_receiveDataViewer->setReadOnly(true);
    ui->plainTextEdit_sendDataViewer->setReadOnly(true);
    // 发送 / 接收表格启用斑马纹（交替行底色，由主题 zebra 字段驱动）
    ui->tableWidget_sendData->setAlternatingRowColors(true);
    ui->tableWidget_receiveData->setAlternatingRowColors(true);
    // 创建状态栏标签
    timeLabel = new QLabel("时间", this);
    serialLabel = new QLabel("串口信息", this);
    TCPLabel = new QLabel("TCP信息", this);
    UDPLabel = new QLabel("UDP信息", this);
    recordLabel = new QLabel("数据记录: 未记录", this);

    // 将时间标签放在状态栏最右侧，窗口状态标签放在状态栏左侧，
    // 函数只更新标签，不重绘状态栏
    ui->statusBar->addPermanentWidget(timeLabel);
    ui->statusBar->addWidget(serialLabel);
    ui->statusBar->addWidget(TCPLabel);
    ui->statusBar->addWidget(UDPLabel);
    ui->statusBar->addWidget(recordLabel);

    // 创建定时器用于更新状态栏
    statusTimer = new QTimer(this);
    connect(statusTimer, &QTimer::timeout, this,
            &MainWindow::updateStatusBar);
    statusTimer->start(1000); // 每秒更新一次

    // 创建自动发送定时器
    autoSendTimer = new QTimer(this);
    connect(autoSendTimer, &QTimer::timeout, this,
            &MainWindow::onAutoSend);

    // 创建串口断帧定时器（模拟空闲中断）
    frameTimer_ = new QTimer(this);
    connect(frameTimer_, &QTimer::timeout, this, [this]() {
        if (!receivedDataBuffer_.isEmpty()) {
            QByteArray frameData = receivedDataBuffer_;
            receivedDataBuffer_.clear();
            processReceivedData(frameData, "串口接收", "", "", 0, 0, false);
        }
    });

    // 创建接收表格高亮复位定时器
    highlightTimer_ = new QTimer(this);
    highlightTimer_->setSingleShot(true);
    connect(highlightTimer_, &QTimer::timeout, this,
            &MainWindow::resetRecvHighlight);

    // 初始化状态栏显示
    updateStatusBar();

    // 设置三栏内部控件拉伸比例：
    // 左栏：垂直 splitter，三个区域可拖动调节
    ui->vl_left->setStretch(0, 1);   // splitter_left_v 占满 vl_left
    ui->splitter_left_v->setStretchFactor(0, 0);   // 发送数据：固定紧凑
    ui->splitter_left_v->setStretchFactor(1, 1);   // 发送记录：可拉伸
    ui->splitter_left_v->setStretchFactor(2, 1);   // 接收数据：可拉伸
    ui->splitter_left_v->setSizes(QList<int>() << 200 << 200 << 300);  // 初始比例
    // 中/右栏：标题固定(0)、表格拉伸(1)、按钮行固定(0)
    ui->vl_mid->setStretch(0, 0);
    ui->vl_mid->setStretch(1, 1);
    ui->vl_mid->setStretch(2, 0);
    ui->vl_right->setStretch(0, 0);
    ui->vl_right->setStretch(1, 1);
    ui->vl_right->setStretch(2, 0);

    // 应用主题（载入已保存设置或默认），同时初始化可运行时变更的颜色
    applyTheme(loadTheme(), false);

    // 菜单栏：在"连接方式"后新增"主题设置"
    QAction* actTheme = new QAction("主题设置", this);
    connect(actTheme, &QAction::triggered, this, &MainWindow::on_action_themeSettings_triggered);
    ui->menubar->addAction(actTheme);

    // 接收/发送表格列宽随框大小自适应（最低列宽 + 滚动条）
    ui->tableWidget_sendData->installEventFilter(this);
    ui->tableWidget_receiveData->installEventFilter(this);
    tableResizeTimer_ = new QTimer(this);
    tableResizeTimer_->setSingleShot(true);
    connect(tableResizeTimer_, &QTimer::timeout, this, &MainWindow::onTableResizeTimeout);

    // 发送表格字节号重复检测：每 200ms 比对一次，重复的字节号标红
    dupIndexTimer_ = new QTimer(this);
    dupIndexTimer_->setInterval(200);
    connect(dupIndexTimer_, &QTimer::timeout,
            this, &MainWindow::checkDuplicateSendIndexes);
    dupIndexTimer_->start();
}   // 初始化函数

void MainWindow::showRecvDataOnForm(const QByteArray& receivedData) {
    // 保存本次原始数据，供进制切换时立即刷新
    lastRecvData_ = receivedData;
    
    // 获取接收数据表格
    QTableWidget* table = ui->tableWidget_receiveData;
    int rowCount = table->rowCount();
    
    // 直接使用原始字节数组
    const QByteArray& dataBytes = receivedData;
    
    // 遍历表格的每一行
    for (int row = 0; row < rowCount; ++row) {
        // 获取序号（第一列）
        QTableWidgetItem* indexItem = table->item(row, 0);
        if (!indexItem) continue;
        
        bool ok;
        int index = indexItem->text().toInt(&ok);
        if (!ok) continue; // 序号非数字，跳过
        
        // 获取/创建数值单元格（第二列）
        QTableWidgetItem* valueItem = table->item(row, 1);
        if (!valueItem) {
            valueItem = new QTableWidgetItem();
            table->setItem(row, 1, valueItem);
        }

        // 短帧：序号超出本帧数据长度，数值列直接显示"无数据"
        if (index < 0 || index >= dataBytes.size()) {
            valueItem->setText("无数据");
            QCheckBox* cb = qobject_cast<QCheckBox*>(table->cellWidget(row, 4));
            valueItem->setBackground(cb && cb->isChecked()
                                     ? QBrush(flagRowColor_) : QBrush());
            prevRecvValues_[row] = "无数据";
            continue;
        }

        // 获取当前字节数据
        uchar byteValue = static_cast<uchar>(dataBytes.at(index));
        
        // 获取进制选择（第三列）
        QString base;
        QComboBox* comboBox = qobject_cast<QComboBox*>(table->cellWidget(row, 2));
        if (comboBox) {
            base = comboBox->currentText();
        } else {
            // 如果没有下拉框，尝试从单元格文本获取
            QTableWidgetItem* baseItem = table->item(row, 2);
            base = baseItem ? baseItem->text() : "十六进制";
        }
        
        // 根据进制选择转换数据
        QString displayValue;
        if (base == "二进制") {
            // 转换为8位二进制，不足补0，并在每4位间添加空格
            QString binStr = QString("%1").arg(byteValue, 8, 2, QChar('0'));
            displayValue = binStr.left(4) + " " + binStr.right(4);
        } else if (base == "十进制") {
            displayValue = QString::number(byteValue, 10);
        } else if (base == "ASCII码") {
            if (byteValue >= 32 && byteValue <= 126) { // 可打印ASCII字符范围
                displayValue = QChar(static_cast<char>(byteValue));
            } else {
                displayValue = QString::number(byteValue, 16).toUpper();
            }
        } else {
            // 默认十六进制
            displayValue = QString::number(byteValue, 16).toUpper();
            if (displayValue.length() < 2) {
                displayValue.prepend("0");
            }
        }
        
        // 与上一次值对比，变化则高亮标记
        if (prevRecvValues_.contains(row) && prevRecvValues_[row] != displayValue) {
            valueItem->setBackground(changeHighlightColor_);  // 字节变化高亮
            highlightTimer_->start(2000);  // 2秒后复位
        }
        prevRecvValues_[row] = displayValue;
        valueItem->setText(displayValue);
    }
}   //表格显示接收到的数据

// 接收表格进制切换时立即刷新
void MainWindow::onRecvBaseChanged() {
    if (!lastRecvData_.isEmpty()) {
        showRecvDataOnForm(lastRecvData_);
    }
}

// 复位接收表格高亮
void MainWindow::resetRecvHighlight() {
    QTableWidget* table = ui->tableWidget_receiveData;
    int rowCount = table->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        QTableWidgetItem* item = table->item(row, 1);
        if (!item) continue;
        // 若该行为"标志"行，复位后仍保留整行高亮底色；否则去色
        QCheckBox* cb = qobject_cast<QCheckBox*>(table->cellWidget(row, 4));
        bool flag = cb && cb->isChecked();
        item->setBackground(flag ? QBrush(flagRowColor_) : QBrush());
    }
}

// 标志复选框状态变化：整行着色 / 去色
void MainWindow::onFlagCheckBoxToggled() {
    QCheckBox* cb = qobject_cast<QCheckBox*>(sender());
    if (!cb) return;
    QTableWidget* table = ui->tableWidget_receiveData;
    int row = -1;
    for (int r = 0; r < table->rowCount(); ++r) {
        if (table->cellWidget(r, 4) == cb) { row = r; break; }
    }
    if (row >= 0) applyFlagRowColor(row, cb->isChecked());
}

// 对某一行（非控件列：字节号/数值/备注）整行着色或去色
void MainWindow::applyFlagRowColor(int row, bool on) {
    QTableWidget* table = ui->tableWidget_receiveData;
    const QBrush brush(on ? QBrush(flagRowColor_) : QBrush());
    for (int c = 0; c < table->columnCount(); ++c) {
        if (c == 2 || c == 4) continue;   // 进制(下拉框) 与 标志(复选框) 为控件列，跳过
        QTableWidgetItem* item = table->item(row, c);
        if (!item) {
            if (!on) continue;            // 去色且本就无项则跳过
            item = new QTableWidgetItem();
            table->setItem(row, c, item);
        }
        item->setBackground(brush);
    }
}

// 遍历所有行，按"标志"复选框状态刷新整行底色（载入模板后调用）
void MainWindow::refreshAllFlagRowColors() {
    QTableWidget* table = ui->tableWidget_receiveData;
    for (int row = 0; row < table->rowCount(); ++row) {
        QCheckBox* cb = qobject_cast<QCheckBox*>(table->cellWidget(row, 4));
        applyFlagRowColor(row, cb && cb->isChecked());
    }
}

void MainWindow::on_pushButton_formSendAddRow_clicked() {
    // 检查是否有选中的行
    QList<QTableWidgetItem*> selectedItems = ui->tableWidget_sendData->selectedItems();
    if (!selectedItems.isEmpty()) {
        // 获取选中行中最小的行号（在选中行的上方插入）
        int minRow = selectedItems.first()->row();
        for (QTableWidgetItem* item : selectedItems) {
            if (item->row() < minRow) {
                minRow = item->row();
            }
        }
        // 在选中行的上方插入新行
        ui->tableWidget_sendData->insertRow(minRow);
        // 自动生成字节号（上一行+1，无上一行则为0）
        fillByteIndexForRow(ui->tableWidget_sendData, minRow);
        
        // 为新插入的行在第三列添加下拉框
        QComboBox* comboBox = new QComboBox();
        comboBox->addItem("二进制");
        comboBox->addItem("十进制");
        comboBox->addItem("十六进制");
        comboBox->addItem("ASCII码");
        comboBox->setCurrentIndex(2); // 默认选择十六进制
        ui->tableWidget_sendData->setCellWidget(minRow, 2, comboBox);
    } else {
        // 没有选中行时，在末尾添加新行
        int rowCount = ui->tableWidget_sendData->rowCount();
        ui->tableWidget_sendData->insertRow(rowCount);
        // 自动生成字节号（上一行+1，无上一行则为0）
        fillByteIndexForRow(ui->tableWidget_sendData, rowCount);
        
        // 为新插入的行在第三列添加下拉框
        QComboBox* comboBox = new QComboBox();
        comboBox->addItem("二进制");
        comboBox->addItem("十进制");
        comboBox->addItem("十六进制");
        comboBox->addItem("ASCII码");
        comboBox->setCurrentIndex(2); // 默认选择十六进制
        ui->tableWidget_sendData->setCellWidget(rowCount, 2, comboBox);
    }
}   //增加行

void MainWindow::on_pushButton_formSendDeleteRow_clicked() {
    // 检查tableWidget_sendData是否有选中的行
    QList<QTableWidgetItem*> selectedItems = ui->tableWidget_sendData->selectedItems();
    if (!selectedItems.isEmpty()) {
        // 获取选中行的行号（使用set去重）
        QSet<int> selectedRows;
        for (QTableWidgetItem* item : selectedItems) {
            selectedRows.insert(item->row());
        }
        
        // 转换为列表并按降序排序（从后往前删除，避免索引变化）
        QList<int> rowsToDelete = selectedRows.values();
        std::sort(rowsToDelete.begin(), rowsToDelete.end(), std::greater<int>());
        
        // 删除选中的行
        for (int row : rowsToDelete) {
            ui->tableWidget_sendData->removeRow(row);
        }
    } else {
        // 如果没有选中任何行，则删除最后一行
        int rowCount = ui->tableWidget_sendData->rowCount();
        if (rowCount > 0) {
            ui->tableWidget_sendData->removeRow(rowCount - 1);
        }
    }
}   //发送删除行

void MainWindow::on_pushButton_formSendClearData_clicked() {
    QList<QTableWidgetItem*> selectedItems = ui->tableWidget_sendData->selectedItems();
    for (QTableWidgetItem* item : selectedItems) {
        item->setText("");
    }
}   //发送清除选中内容

void MainWindow::on_pushButton_formSendSaveTemplate_clicked() {

    QTableWidget* table = ui->tableWidget_sendData;
    formSaveTemplate(table);
}   //发送保存模板

void MainWindow::on_pushButton_formSendLoadTemplate_clicked() {
    QTableWidget* table = ui->tableWidget_sendData;
    formLoadTemplate(table);
}   //发送加载模板

void MainWindow::on_pushButton_formMakeSendData_clicked() {
    // 获取发送数据表格
    QTableWidget* table = ui->tableWidget_sendData;
    int rowCount = table->rowCount();
    
    // 创建一个映射来存储序号和对应的十六进制数据
    QMap<int, QString> dataMap;
    
    // 遍历表格的每一行
    for (int row = 0; row < rowCount; ++row) {
        // 获取序号（第一列）
        QTableWidgetItem* indexItem = table->item(row, 0);
        if (!indexItem) continue;
        
        bool ok;
        int index = indexItem->text().toInt(&ok);
        if (!ok) continue; // 如果序号不是有效数字，则跳过该行
        
        // 获取数据值（第二列）
        QTableWidgetItem* valueItem = table->item(row, 1);
        if (!valueItem) continue;
        
        QString value = valueItem->text();
        if (value.isEmpty()) continue;
        
        // 获取进制选择（第三列）
        QString base;
        QComboBox* comboBox = qobject_cast<QComboBox*>(table->cellWidget(row, 2));
        if (comboBox) {
            base = comboBox->currentText();
        } else {
            // 如果没有下拉框，尝试从单元格文本获取
            QTableWidgetItem* baseItem = table->item(row, 2);
            base = baseItem ? baseItem->text() : "十六进制";
        }
        
        // 根据进制选择转换数据
        QString hexValue;
        if (base == "二进制") {
            // 二进制转十六进制（先移除空格）
            QString cleanValue = value;
            cleanValue.remove(' ');
            bool binOk;
            ulong binValue = cleanValue.toULong(&binOk, 2);
            if (binOk) {
                hexValue = QString::number(binValue, 16).toUpper();
                // 确保是偶数位（字节对齐）
                if (hexValue.length() % 2 != 0) {
                    hexValue.prepend("0");
                }
            }
        } else if (base == "十进制") {
            // 十进制转十六进制
            bool decOk;
            ulong decValue = value.toULong(&decOk, 10);
            if (decOk) {
                hexValue = QString::number(decValue, 16).toUpper();
                // 确保是偶数位（字节对齐）
                if (hexValue.length() % 2 != 0) {
                    hexValue.prepend("0");
                }
            }
        } else if (base == "ASCII码") {
            // ASCII码转十六进制
            QByteArray asciiBytes = value.toUtf8();
            hexValue = asciiBytes.toHex().toUpper();
        } else {
            // 默认十六进制，直接使用（确保是大写）
            hexValue = value.toUpper();
            // 移除可能的0x前缀
            if (hexValue.startsWith("0X")) {
                hexValue = hexValue.mid(2);
            }
            // 验证是否是有效的十六进制字符串
            bool hexOk;
            hexValue.toULong(&hexOk, 16);
            if (!hexOk && !hexValue.isEmpty()) {
                // 如果不是有效的十六进制，保持原样
                hexValue = value.toUpper();
            }
            // 确保是偶数位（字节对齐）
            if (hexValue.length() % 2 != 0) {
                hexValue.prepend("0");
            }
        }
        
        // 将转换后的数据存入映射
        if (!hexValue.isEmpty()) {
            dataMap[index] = hexValue;
        }
    }
    
    // 确定最大序号以确定数据长度
    int maxIndex = -1;
    if (!dataMap.isEmpty()) {
        maxIndex = dataMap.keys().last();
    }
    
    // 构建最终的十六进制字符串
    QString result;
    for (int i = 0; i <= maxIndex; ++i) {
        if (dataMap.contains(i)) {
            result += dataMap[i];
        } else {
            // 如果序号缺失，补充"00"
            result += "00";
        }
        
        // 除了最后一个元素外，其他元素后添加空格
        if (i < maxIndex) {
            result += " ";
        }
    }
    // 将结果填入发送数据文本框
    ui->plainTextEdit_sendData->setPlainText(result);
}   //生成发送数据

void MainWindow::on_pushButton_formRecvAddRow_clicked() {
    // 检查是否有选中的行
    QList<QTableWidgetItem*> selectedItems = ui->tableWidget_receiveData->selectedItems();
    if (!selectedItems.isEmpty()) {
        // 获取选中行中最小的行号（在选中行的上方插入）
        int minRow = selectedItems.first()->row();
        for (QTableWidgetItem* item : selectedItems) {
            if (item->row() < minRow) {
                minRow = item->row();
            }
        }
        // 在选中行的上方插入新行
        ui->tableWidget_receiveData->insertRow(minRow);
        prevRecvValues_.clear();   // 行号已整体变化，清空高亮对比缓存
        // 自动生成字节号（上一行+1，无上一行则为0）
        fillByteIndexForRow(ui->tableWidget_receiveData, minRow);
        // 为新插入的行在第三列添加下拉框
        QComboBox* comboBox = new QComboBox();
        comboBox->addItem("二进制");
        comboBox->addItem("十进制");
        comboBox->addItem("十六进制");
        comboBox->addItem("ASCII码");
        comboBox->setCurrentIndex(2); // 默认选择十六进制
        connect(comboBox, &QComboBox::currentTextChanged,
                this, &MainWindow::onRecvBaseChanged);
        ui->tableWidget_receiveData->setCellWidget(minRow, 2, comboBox);
        // 第五列"标志"复选框（勾选整行高亮）
        {
            QCheckBox* cb = new QCheckBox();
            connect(cb, &QCheckBox::toggled, this, &MainWindow::onFlagCheckBoxToggled);
            ui->tableWidget_receiveData->setCellWidget(minRow, 4, cb);
        }
    } else {
        // 没有选中行时，在末尾添加新行
        int rowCount = ui->tableWidget_receiveData->rowCount();
        ui->tableWidget_receiveData->insertRow(rowCount);
        prevRecvValues_.clear();   // 行结构变化，清空高亮对比缓存
        // 自动生成字节号（上一行+1，无上一行则为0）
        fillByteIndexForRow(ui->tableWidget_receiveData, rowCount);
        // 为新插入的行在第三列添加下拉框
        QComboBox* comboBox = new QComboBox();
        comboBox->addItem("二进制");
        comboBox->addItem("十进制");
        comboBox->addItem("十六进制");
        comboBox->addItem("ASCII码");
        comboBox->setCurrentIndex(2); // 默认选择十六进制
        connect(comboBox, &QComboBox::currentTextChanged,
                this, &MainWindow::onRecvBaseChanged);
        ui->tableWidget_receiveData->setCellWidget(rowCount, 2, comboBox);
        // 第五列"标志"复选框（勾选整行高亮）
        {
            QCheckBox* cb = new QCheckBox();
            connect(cb, &QCheckBox::toggled, this, &MainWindow::onFlagCheckBoxToggled);
            ui->tableWidget_receiveData->setCellWidget(rowCount, 4, cb);
        }
    }
}   //接收增加行

void MainWindow::on_pushButton_formRecvDeleteRow_clicked() {
    // 检查tableWidget是否有选中的行
    QList<QTableWidgetItem*> selectedItems = ui->tableWidget_receiveData->selectedItems();
    if (!selectedItems.isEmpty()) {
        // 获取选中行的行号（使用set去重）
        QSet<int> selectedRows;
        for (QTableWidgetItem* item : selectedItems) {
            selectedRows.insert(item->row());
        }

        // 转换为列表并按降序排序（从后往前删除，避免索引变化）
        QList<int> rowsToDelete = selectedRows.values();
        std::sort(rowsToDelete.begin(), rowsToDelete.end(), std::greater<int>());

        // 删除选中的行
        for (int row : rowsToDelete) {
            ui->tableWidget_receiveData->removeRow(row);
        }
    } else {
        // 如果没有选中任何行，则删除最后一行
        int rowCount = ui->tableWidget_receiveData->rowCount();
        if (rowCount > 0) {
            ui->tableWidget_receiveData->removeRow(rowCount - 1);
        }
    }
    prevRecvValues_.clear();   // 行号已整体变化，清空高亮对比缓存
}   //接收删除行

void MainWindow::on_pushButton_formRecvClearData_clicked() {
    QList<QTableWidgetItem*> selectedItems = ui->tableWidget_receiveData->selectedItems();
    for (QTableWidgetItem* item : selectedItems) {
        item->setText("");
    }
}   //接收清除选中内容

void MainWindow::on_pushButton_formRecvSaveTemplate_clicked() {

    QTableWidget* table = ui->tableWidget_receiveData;
    formSaveTemplate(table);
}   //接收保存模板

void MainWindow::on_pushButton_formRecvLoadTemplate_clicked() {
    QTableWidget* table = ui->tableWidget_receiveData;
    formLoadTemplate(table);
}   //接收加载模板

void MainWindow::formSaveTemplate (const QTableWidget* table){
    // 创建文件保存对话框
    QString fileName = QFileDialog::getSaveFileName(
        this,
        tr("保存发送数据模板"),
        QDir::homePath(),
        tr("CSV文件 (*.csv);;所有文件 (*)")
    );

    // 如果用户取消了保存操作，则返回
    if (fileName.isEmpty()) {
        return;
    }

    // 确保文件扩展名为.csv
    if (!fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        fileName += ".csv";
    }

    // 打开文件进行写入
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(
            this,
            tr("保存失败"),
            tr("无法保存到文件: %1").arg(fileName)
        );
        return;
    }

    // 手动添加UTF-8 BOM
    QByteArray bom = QByteArray::fromHex("EFBBBF");
    file.write(bom);

    // 获取表格的行数和列数
    int rowCount = table->rowCount();
    int columnCount = table->columnCount();

    // 准备写入表头（如果有的话）
    if (table->horizontalHeaderItem(0)) {
        QStringList headerLabels;
        for (int col = 0; col < columnCount; ++col) {
            QTableWidgetItem* headerItem = table->horizontalHeaderItem(col);
            QString headerText = headerItem ? headerItem->text() : QString("列%1").arg(col + 1);
            // 处理可能包含逗号或引号的标题
            if (headerText.contains(',') || headerText.contains('"')) {
                headerText = QString("\"%1\"").arg(headerText.replace("\"", "\"\""));
            }
            headerLabels << headerText;
        }
        file.write((headerLabels.join(",") + "\n").toUtf8());
    }

    // 写入表格数据
    for (int row = 0; row < rowCount; ++row) {
        QStringList rowData;
        for (int col = 0; col < columnCount; ++col) {
            QString cellData;
            
            // 如果是第三列（进制选择列），获取下拉框的当前值
            if (col == 2) {
                QComboBox* comboBox = qobject_cast<QComboBox*>(table->cellWidget(row, col));
                if (comboBox) {
                    cellData = comboBox->currentText();
                } else {
                    QTableWidgetItem* item = table->item(row, col);
                    cellData = item ? item->text() : "";
                }
            } else {
                // 非进制列：若为复选框(如接收表"标志"列)则取其勾选状态
                QWidget* cw = table->cellWidget(row, col);
                if (QCheckBox* cb = qobject_cast<QCheckBox*>(cw)) {
                    cellData = cb->isChecked() ? "1" : "0";
                } else {
                    QTableWidgetItem* item = table->item(row, col);
                    cellData = item ? item->text() : "";
                }
            }
            
            // 处理可能包含逗号或引号的单元格数据
            if (cellData.contains(',') || cellData.contains('"')) {
                cellData = QString("\"%1\"").arg(cellData.replace("\"", "\"\""));
            }
            rowData << cellData;
        }
        file.write((rowData.join(",") + "\n").toUtf8());
    }

    // 关闭文件
    file.close();

    // 提示保存成功
    QMessageBox::information(
        this,
        tr("保存成功"),
        tr("数据已成功保存到: %1").arg(fileName)
    );
}   //保存模板

void MainWindow::formLoadTemplate (QTableWidget* table){
    // 创建文件打开对话框
    QString fileName = QFileDialog::getOpenFileName(
        this,
        tr("加载发送数据模板"),
        QDir::homePath(),
        tr("CSV文件 (*.csv);;所有文件 (*)")
    );

    // 如果用户取消了操作，则返回
    if (fileName.isEmpty()) {
        return;
    }

    // 打开文件进行读取
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(
            this,
            tr("加载失败"),
            tr("无法读取文件: %1").arg(fileName)
        );
        return;
    }

    // 清空当前表格数据
    table->setRowCount(0);
    // 接收表格行结构已变化，清空高亮对比缓存，避免按旧行号误判
    if (table == ui->tableWidget_receiveData) {
        prevRecvValues_.clear();
    }

    // 创建文本流用于读取
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    // 读取所有行
    QStringList lines;
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (!line.isEmpty()) {
            lines.append(line);
        }
    }

    // 关闭文件
    file.close();

    // 如果没有数据，则返回
    if (lines.isEmpty()) {
        QMessageBox::information(
            this,
            tr("加载完成"),
            tr("文件为空")
        );
        return;
    }

    // 解析CSV数据并填充表格
    // 首先确定列数（以第一行数据为准）
    QStringList firstRow = parseCsvLine(lines.first());
    int columnCount = firstRow.size();

    // 接收表格固定有「标志」列(最后一列)，加载旧模板(4列)时需保留该列
    bool isRecvTable = (table == ui->tableWidget_receiveData);
    int targetCols = isRecvTable ? qMax(columnCount, 5) : columnCount;
    table->setColumnCount(targetCols);
    if (isRecvTable && !table->horizontalHeaderItem(4)) {
        table->setHorizontalHeaderItem(4, new QTableWidgetItem("标志"));
    }

    // 填充数据（不包括可能的表头）
    for (int i = 1; i < lines.size(); ++i) {
        QStringList rowData = parseCsvLine(lines.at(i));
        
        // 确保行数据长度与列数一致（不足则补空，多余则截断）
        while (rowData.size() < columnCount) {
            rowData.append("");
        }
        while (rowData.size() > columnCount) {
            rowData.removeLast();
        }
        
        // 插入新行
        int row = table->rowCount();
        table->insertRow(row);
        
        // 填充单元格数据
        for (int col = 0; col < targetCols; ++col) {
            QString cellText = (col < rowData.size()) ? rowData.at(col) : "";

            // 接收表格最后一列为"标志"复选框
            if (isRecvTable && col == targetCols - 1) {
                QCheckBox* cb = new QCheckBox();
                cb->setChecked(cellText == "1");
                connect(cb, &QCheckBox::toggled, this, &MainWindow::onFlagCheckBoxToggled);
                table->setCellWidget(row, col, cb);
                continue;
            }

            QTableWidgetItem* item = new QTableWidgetItem(cellText);
            table->setItem(row, col, item);
            
            // 如果是第三列（进制选择列），设置下拉框选项
            if (col == 2) {
                // 创建下拉框选项
                QComboBox* comboBox = new QComboBox();
                comboBox->addItem("二进制");
                comboBox->addItem("十进制");
                comboBox->addItem("十六进制");
                comboBox->addItem("ASCII码");
                
                // 根据单元格中的文本设置当前选择项
                if (cellText == "二进制") {
                    comboBox->setCurrentIndex(0);
                } else if (cellText == "十进制") {
                    comboBox->setCurrentIndex(1);
                } else if (cellText == "十六进制") {
                    comboBox->setCurrentIndex(2);
                } else if (cellText == "ASCII码") {
                    comboBox->setCurrentIndex(3);
                } else {
                    // 默认选择十六进制
                    comboBox->setCurrentIndex(2);
                }
                
                // 将下拉框添加到表格中
                table->setCellWidget(row, col, comboBox);

                // 接收表格的进制切换立即刷新
                if (isRecvTable) {
                    connect(comboBox, &QComboBox::currentTextChanged,
                            this, &MainWindow::onRecvBaseChanged);
                }
            }
        }
    }

    // 载入后按"标志"复选框状态刷新整行底色
    if (isRecvTable) refreshAllFlagRowColors();

    // 提示加载成功
    QMessageBox::information(
        this,
        tr("加载成功"),
        tr("数据已成功从 %1 加载").arg(fileName)
    );
}   //加载模板

QStringList MainWindow::parseCsvLine(const QString& line)
{
    QStringList fields;
    QString field;
    bool inQuotes = false;

    for (int i = 0; i < line.length(); ++i) {
        QChar ch = line[i];

        if (ch == '"') {
            if (inQuotes && i + 1 < line.length() && line[i + 1] == '"') {
                // 双引号转义，添加一个引号并跳过下一个
                field += '"';
                ++i;
            } else {
                // 切换引号状态
                inQuotes = !inQuotes;
            }
        } else if (ch == ',' && !inQuotes) {
            // 逗号分隔符（不在引号内）
            fields.append(field);
            field.clear();
        } else {
            // 普通字符
            field += ch;
        }
    }

    // 添加最后一个字段
    fields.append(field);

    return fields;
}   //解析CSV行

// 为新插入的行自动生成字节号：上一行的字节号+1，无上一行则为 0
void MainWindow::fillByteIndexForRow(QTableWidget* table, int row) {
    if (!table || row < 0 || row >= table->rowCount()) return;

    int prevIndex = -1;
    if (row > 0) {
        QTableWidgetItem* prevItem = table->item(row - 1, 0);
        if (prevItem) {
            bool ok = false;
            const int value = prevItem->text().toInt(&ok);
            if (ok) prevIndex = value;
        }
    }

    QTableWidgetItem* item = table->item(row, 0);
    if (!item) {
        item = new QTableWidgetItem();
        table->setItem(row, 0, item);
    }
    item->setText(QString::number(prevIndex + 1));
}   //新行自动生成字节号

// 发送表格字节号重复检测：重复的字节号标红
void MainWindow::checkDuplicateSendIndexes() {
    QTableWidget* table = ui->tableWidget_sendData;
    if (!table) return;

    // 按字节号分组统计（仅统计有效整数序号）
    QHash<int, QList<QTableWidgetItem*>> rowsByIndex;
    QList<QTableWidgetItem*> nonNumeric;
    for (int row = 0; row < table->rowCount(); ++row) {
        QTableWidgetItem* item = table->item(row, 0);
        if (!item) continue;
        bool ok = false;
        const int index = item->text().toInt(&ok);
        if (!ok) {
            nonNumeric.append(item);
            continue;
        }
        rowsByIndex[index].append(item);
    }

    // 仅在背景实际变化时设置，避免每 200ms 触发无谓重绘；文字颜色保持不变
    auto applyBackground = [](QTableWidgetItem* item, const QColor& color) {
        if (!color.isValid()) {
            // 恢复正常底色（跟随斑马纹）
            if (item->background().style() != Qt::NoBrush) {
                item->setBackground(QBrush());
            }
            return;
        }
        if (item->background().style() == Qt::NoBrush ||
            item->background().color() != color) {
            item->setBackground(QBrush(color));
        }
    };

    for (QTableWidgetItem* item : nonNumeric) {
        applyBackground(item, QColor());   // 非数字序号：恢复默认底色
    }
    for (auto it = rowsByIndex.constBegin(); it != rowsByIndex.constEnd(); ++it) {
        const bool duplicated = it.value().size() > 1;
        for (QTableWidgetItem* item : it.value()) {
            // 重复：整格红底，文字颜色不变；正常：恢复默认底色
            applyBackground(item, duplicated ? connBadColor_ : QColor());
        }
    }
}   //发送表格重复字节号标红

void MainWindow::on_action_serialSet_triggered() {
    // 创建窗口
    static uart_cfg dialog(this);
    // 一次性连接信号：串口打开成功后建立信号
    connect(&dialog, &uart_cfg::serialConnectionEstablished,
            this, &MainWindow::setupSerialSignals, Qt::UniqueConnection);
    dialog.show();
    dialog.raise();  // 确保窗口提到前面
    dialog.activateWindow();  // 激活窗口
} //串口设置界面

void MainWindow::on_action_UDPSet_triggered() {
    // 创建窗口
    static udp_cfg dialog(this);
    // 一次性连接信号：UDP绑定成功后建立信号
    connect(&dialog, &udp_cfg::udpConnectionEstablished,
            this, &MainWindow::setupUdpSignals, Qt::UniqueConnection);
    dialog.show();
    dialog.raise();  // 确保窗口提到前面
    dialog.activateWindow();  // 激活窗口
}   //UDP设置界面

void MainWindow::on_action_TCPSet_triggered() {
    // 创建窗口
    static tcp_cfg dialog(this);
    // 一次性连接信号：TCP连接建立后设置信号
    connect(&dialog, &tcp_cfg::tcpConnectionEstablished,
            this, &MainWindow::setupTcpSignals, Qt::UniqueConnection);
    dialog.show();
    dialog.raise();  // 确保窗口提到前面
    dialog.activateWindow();  // 激活窗口
}   //TCP设置界面

void MainWindow::on_action_SaveDate_triggered() {
    // 创建窗口
    save_date_cfg* dialog = save_date_cfg::getInstance();
    dialog->show();
    dialog->raise();  // 确保窗口提到前面
    dialog->activateWindow();  // 激活窗口
}   //数据记录界面

void MainWindow::updateStatusBar() {
    // 获取当前时间并格式化
    QDateTime currentTime = QDateTime::currentDateTime();
    QString timeStr = currentTime.toString("yyyy-MM-dd hh:mm:ss");

    // === 先获取三个连接状态 ===
    uart* serial = uart::getInstance();
    bool serialConnected = (serial && serial->isOpen());

    tcp* tcpInstance = tcp::getInstance();
    bool tcpConnected = (tcpInstance && tcpInstance->isConnected());

    udp* udpInstance = udp::getInstance();
    bool udpConnected = (udpInstance &&
        (udpInstance->isUdpBound(udpInstance->udpSocket_Send) ||
         udpInstance->isUdpBound(udpInstance->udpSocket_Recv)));

    // === 全部未连接 → 显示一个"未连接"，隐藏另外两个 ===
    if (!serialConnected && !tcpConnected && !udpConnected) {
        serialLabel->setText("未连接");
        serialLabel->setStyleSheet(
            QString("color: %1;").arg(connBadColor_.name()));
        serialLabel->show();
        TCPLabel->hide();
        UDPLabel->hide();
        timeLabel->setText(timeStr);
        // 跳过下面已连接状态拼接，直接跳到 record 状态更新
        goto updateRecordStatus;
    }

    // === 有连接 → 已连接的显示详情，未连接的隐藏 ===
    timeLabel->setText(timeStr);

    // 串口状态
    if (serialConnected) {
        QString Port = "串口: " + serial->getPort();
        QString BaudRate = "波特率: " + QString::number(serial->getBaudRate());
        QString DataBits = "数据位: " + QString::number(serial->getDataBits());
        QString Parity = "校验位: " + QString::number(serial->getParity());
        QString StopBits = "停止位: " + QString::number(serial->getStopBits());
        serialLabel->setText(Port + " | " + BaudRate + " | " +
                             DataBits + " | " + Parity + " | " + StopBits);
        serialLabel->setStyleSheet(
            QString("color: %1;").arg(connOkColor_.name()));
        serialLabel->show();
    } else {
        serialLabel->hide();
    }

    // TCP 状态
    if (tcpConnected) {
        QString TCPStatus;
        if (tcpInstance->getMode() == tcp::Mode::Client) {
            TCPStatus = "TCP客户端: " + tcpInstance->getServerIp() +
                        ":" + QString::number(tcpInstance->getServerPort());
        } else {
            TCPStatus = "TCP服务端监听: " + tcpInstance->getLocalIp() +
                        ":" + QString::number(tcpInstance->getLocalPort());
        }
        TCPLabel->setText(TCPStatus);
        TCPLabel->setStyleSheet(
            QString("color: %1;").arg(connOkColor_.name()));
        TCPLabel->show();
    } else {
        TCPLabel->hide();
    }

    // UDP 状态
    if (udpConnected) {
        QString sendGroupIp = "发送组IP: " + udpInstance->getSendGroupIp();
        QString sendPort = "发送组端口: " + QString::number(udpInstance->getSendPort());
        QString localIp = "本机IP: " + udpInstance->getLocalIp();
        QString recvGroupIp = "接收组IP: " + udpInstance->getRecvGroupIp();
        QString recvPort = "接收组端口: " + QString::number(udpInstance->getRecvPort());
        UDPLabel->setText(sendGroupIp + " | " + sendPort + " | " +
                          localIp + " | " + recvGroupIp + " | " + recvPort);
        UDPLabel->setStyleSheet(
            QString("color: %1;").arg(connOkColor_.name()));
        UDPLabel->show();
    } else {
        UDPLabel->hide();
    }

updateRecordStatus:
    // 更新数据记录状态
    save_date_cfg* recorder = save_date_cfg::getInstance();
    if (recorder->getRecordingStatus()) {
        int count = recorder->getCurrentRecordCount();
        recordLabel->setText(QString("数据记录: 记录中... (%1 条)").arg(count));
        recordLabel->setStyleSheet(
            QString("color: %1; font-weight: bold;").arg(recordActiveColor_.name()));
    } else {
        recordLabel->setText("数据记录: 未记录");
        recordLabel->setStyleSheet(
            QString("color: %1;").arg(recordIdleColor_.name()));
    }
} //更新状态栏处理

void MainWindow::processReceivedData(
    const QByteArray& data,
    const QString& protocol,
    const QString& peerAddress,
    const QString& localAddress,
    int peerPort,
    int localPort,
    bool isTcpUdp)
{
    // ---- 标志位筛选判断 ----
    // 过滤激活条件：开关已勾选 且 已点"应用筛选"
    bool filterActive = recvFilterEnabled_ && recvFilterArmed_;
    bool pass = filterActive ? matchFlagBits(data) : true;

    // 表格刷新：开关未开 -> 正常刷新；开关开但未应用 -> 冻结(不刷新)；
    //          开关开且已应用 -> 仅命中才刷新
    bool updateTable = recvFilterEnabled_ ? (recvFilterArmed_ && pass) : true;
    if (updateTable) {
        showRecvDataOnForm(data);
    }

    // 格式化并追加到接收显示区（HEX 区始终显示全部，不过滤）
    QString displayData = showReceiveData(data, ui->checkBox_hexReceive->isChecked());
    ui->plainTextEdit_receiveDataViewer->appendPlainText(displayData);

    // 记录数据：仅命中的包写入 CSV（未命中完全丢弃）
    if (pass) {
        save_date_cfg* recorder = save_date_cfg::getInstance();
        if (isTcpUdp) {
            recorder->recordTcpUdpData(protocol, peerAddress, localAddress,
                                        peerPort, localPort, data.size(), data);
        } else {
            recorder->recordSerialData(protocol, data.size(), data);
        }
    }

    // 自动清除超量行
    checkLimitDataViewerLines();
}   //接收数据公共处理

bool MainWindow::matchFlagBits(const QByteArray& data) {
    for (auto it = flagExpectedBytes_.constBegin();
         it != flagExpectedBytes_.constEnd(); ++it) {
        int idx = it.key();
        if (idx < 0 || idx >= data.size()) return false;
        if (static_cast<uchar>(data.at(idx)) != it.value()) return false;
    }
    return true;
}   //标志位匹配

void MainWindow::on_checkBox_recvFilter_stateChanged(int state) {
    recvFilterEnabled_ = (state == Qt::Checked);
    if (recvFilterEnabled_) {
        // 进入配置/冻结模式：清掉上一次已应用的标志，表格冻结在当前帧
        recvFilterArmed_ = false;
        flagExpectedBytes_.clear();
        ui->pushButton_recvFilterApply->setEnabled(true);
    } else {
        // 关闭：恢复实时显示，清除标志
        recvFilterArmed_ = false;
        flagExpectedBytes_.clear();
        ui->pushButton_recvFilterApply->setEnabled(false);
    }
}   //标志位筛选开关

void MainWindow::on_pushButton_recvFilterApply_clicked() {
    if (!recvFilterEnabled_) return;

    // 从冻结/当前帧(lastRecvData_)捕获被勾选标志行的预期原始字节
    QTableWidget* table = ui->tableWidget_receiveData;
    flagExpectedBytes_.clear();

    bool anyFlag = false;
    for (int row = 0; row < table->rowCount(); ++row) {
        QCheckBox* cb = qobject_cast<QCheckBox*>(table->cellWidget(row, 4));
        if (!cb || !cb->isChecked()) continue;

        QTableWidgetItem* idxItem = table->item(row, 0);
        if (!idxItem) continue;
        bool ok;
        int idx = idxItem->text().toInt(&ok);
        if (!ok) continue;
        if (idx < 0 || idx >= lastRecvData_.size()) {
            QMessageBox::warning(
                this, tr("标志位"),
                tr("字节号 %1 超出当前数据长度(%2)，无法作为标志位")
                    .arg(idx).arg(lastRecvData_.size()));
            return; // 中止应用
        }
        flagExpectedBytes_[idx] = static_cast<uchar>(lastRecvData_.at(idx));
        anyFlag = true;
    }

    if (!anyFlag) {
        QMessageBox::information(
            this, tr("标志位"), tr("请先在接收表格勾选至少一个标志位行"));
        return;
    }

    recvFilterArmed_ = true;
    QMessageBox::information(
        this, tr("标志位"),
        tr("已启用筛选，共 %1 个标志位").arg(flagExpectedBytes_.size()));
}   //应用标志位筛选

void MainWindow::handleUdpData()
{
    udp* udpInstance = udp::getInstance();

    // 检查接收套接字是否有数据可读
    while (udpInstance->udpSocket_Recv->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(udpInstance->udpSocket_Recv->pendingDatagramSize());

        QHostAddress senderAddress;
        quint16 senderPort;
        udpInstance->udpSocket_Recv->readDatagram(
            datagram.data(), datagram.size(), &senderAddress, &senderPort);

        processReceivedData(datagram, "UDP接收",
            senderAddress.toString(), udpInstance->getLocalIp(),
            senderPort, udpInstance->getRecvPort(), true);
    }

    // 检查发送套接字是否有数据（回环监控，单独处理）
    save_date_cfg* recorder = save_date_cfg::getInstance();
    while (udpInstance->udpSocket_Send->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(udpInstance->udpSocket_Send->pendingDatagramSize());

        QHostAddress senderAddress;
        quint16 senderPort;
        udpInstance->udpSocket_Send->readDatagram(
            datagram.data(), datagram.size(), &senderAddress, &senderPort);

        QString data = showReceiveData(datagram, ui->checkBox_hexSend->isChecked());
        ui->plainTextEdit_sendDataViewer->appendPlainText(data);

        recorder->recordTcpUdpData("UDP发送", senderAddress.toString(),
            udpInstance->getLocalIp(), senderPort, udpInstance->getSendPort(),
            datagram.size(), datagram);
    }
}   //UDP数据处理

void MainWindow::on_pushButton_sendData_clicked() {
    onSendData();
} //手动发送数据处理

void MainWindow::onAutoSend()
{
    if (!onSendData())
    {
        ui->checkBox_autoSend->setChecked(false);
    }
} //自动发送处理

bool MainWindow::onSendData()
{
    // 数据为空
    if (ui->plainTextEdit_sendData->toPlainText().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入要发送的数据");
        return false;
    }

    // 处理发送数据
    std::string data = ui->plainTextEdit_sendData->toPlainText().
            toStdString();
    QByteArray sendData;
    bool hexSend = ui->checkBox_hexSend->isChecked();
    sendData = sendDataProcess(data, hexSend);

    // 如果返回数据为空
    if (sendData.isEmpty()) {
        QMessageBox::warning(this, "警告", "需发送数据错误");
        return  false;
    }

    //记录发送时间/获取当前时间并格式化
    QDateTime currentTime = QDateTime::currentDateTime();
    QString timeStr = currentTime.toString("yyyy-MM-dd hh:mm:ss:zzz");
    QString sentData;   //发送完成数据
    bool ishex = ui->checkBox_hexSend->isChecked();
    // 使用实际发送的字节数，而不是原始字符串长度
    int actualByteCount = sendData.size();
    if (hexSend)
    {
        // 十六进制显示：将实际发送的数据转换为十六进制字符串显示
        QString hexDisplay = sendData.toHex(' ').toUpper();
        sentData = "发送-" + timeStr + "-" + hexDisplay + "(" + QString::number(actualByteCount) + ")";
    }else
    {
        sentData = "发送-" + timeStr + "-" + QString::fromStdString(data) + "(" + QString::number(actualByteCount) + ")";
    }
    
    // 数据记录
    save_date_cfg* recorder = save_date_cfg::getInstance();
    bool anySent = false;

    // 如果串口已连接，则串口发送
    uart* uart = uart::getInstance();
    if (uart->isOpen()) {
        uart->sendData(sendData);
        // 记录串口发送数据
        recorder->recordSerialData("串口发送", actualByteCount, sendData);
        anySent = true;
    }
    //TCP已连接，则TCP发送
    tcp* tcpInstance = tcp::getInstance();
    if (tcpInstance && tcpInstance->isConnected())
    {
        tcpInstance->sendData(sendData);
        // 记录TCP发送数据（安全获取已连接客户端信息，服务端tcpSocket_可能为空）
        QTcpSocket* tcpSendSock = tcpInstance->tcpSocket_;
        if (!tcpSendSock && !tcpInstance->clientSockets_.isEmpty()) {
            tcpSendSock = tcpInstance->clientSockets_.last();
        }
        QString localAddress = tcpSendSock ? tcpSendSock->localAddress().toString() : "";
        QString peerAddress = tcpSendSock ? tcpSendSock->peerAddress().toString() : "";
        int localPort = tcpSendSock ? tcpSendSock->localPort() : 0;
        int peerPort = tcpSendSock ? tcpSendSock->peerPort() : 0;
        recorder->recordTcpUdpData("TCP发送", localAddress, peerAddress, localPort, peerPort, actualByteCount, sendData);
        anySent = true;
    }
    //UDP已连接，则UDP发送
    udp* udpInstance = udp::getInstance();
    if (udpInstance && udpInstance->isUdpBound(udpInstance->udpSocket_Send))
    {
        udpInstance->sendData(sendData);
        // 记录UDP发送数据
        QString localAddress = udpInstance->getLocalIp();
        int localPort = udpInstance->getSendPort();
        QString destAddress = udpInstance->getSendGroupIp();
        int destPort = udpInstance->getSendPort();
        recorder->recordTcpUdpData("UDP发送", localAddress, destAddress, localPort, destPort, actualByteCount, sendData);
        anySent = true;
    }

    // 发送成功则显示一次（避免多协议重复显示）
    if (anySent) {
        ui->plainTextEdit_sendDataViewer->appendPlainText(sentData);
        checkLimitDataViewerLines();
    }

    if (ui->checkBox_clearAftersend->isChecked())
    {
        ui->plainTextEdit_sendData->clear();
    }
    return true;
}   //发送数据处理

void MainWindow::on_checkBox_autoSend_stateChanged() {
    if (ui->plainTextEdit_sendData->toPlainText().isEmpty()) {
        // 如果没有数据可发送，直接返回并警告
        QMessageBox::warning(this, "警告", "请输入要发送的数据");
        //取消自动发送
        ui->checkBox_autoSend->setChecked(false);
    }
    if (ui->checkBox_autoSend->isChecked()) {
        // 获取自动发送间隔（毫秒）
        int interval = ui->lineEdit_autoSendDelay->text().toInt();
        
        // 检查间隔是否有效
        if (interval <= 0) {
            ui->checkBox_autoSend->setChecked(false);
            QMessageBox::warning(this, "警告", "请输入有效的发送间隔");
            //取消自动发送
            ui->checkBox_autoSend->setChecked(false);
            return;
        }

        // 启动自动发送定时器
        autoSendTimer->start(interval);
    } else {
        // 停止自动发送定时器
        autoSendTimer->stop();
    }
} //自动发送按钮处理

QByteArray MainWindow::sendDataProcess(const std::string& data,
                                   bool isHex) {
    // 创建一个空的QByteArray用于存储处理后的数据
    QByteArray byteArray;

    // 判断是否为十六进制数据
    if (isHex) {
        // 十六进制数据处理分支
        // 预处理：移除所有空白字符（空格、回车、换行、制表符等）
        std::string hexData;
        for (char c : data) {
            // 使用isspace移除所有空白字符
            if (!std::isspace(static_cast<unsigned char>(c))) {
                hexData += c;
            }
        }
        
        // 检查处理后的数据长度是否为偶数
        if (hexData.length() % 2 != 0) {
            return byteArray;
        }

        // 每次处理两个字符（一个字节）
        for (size_t i = 0; i < hexData.length(); i += 2) {
            // 检查是否还有足够的字符
            if (i + 1 >= hexData.length()) {
                return byteArray;
            }
            
            // 从字符串中提取两个字符作为十六进制表示
            QString byteStr = QString::fromStdString(
                    hexData.substr(i, 2));
            
            // 用于检查转换是否成功的布尔变量
            bool ok;
            
            // 将十六进制字符串转换为字符
            char byte = byteStr.toInt(&ok, 16);
            
            // 检查转换是否成功
            if (!ok) {
                // 如果转换失败，则返回空的byteArray
                return byteArray;
            } else {
                // 转换成功时，将字节添加到byteArray中
                byteArray.append(byte);
            }
        }
    } else {
        // 非十六进制数据处理分支
        // 直接将std::string转换为QByteArray
        byteArray = QByteArray::fromStdString(data);
    }

    // 返回处理后的QByteArray
    return byteArray;
} //处理数据

void MainWindow::handleSerialData() {
    uart* uartInstance = uart::getInstance();
    if (!uartInstance || !uartInstance->isOpen()) {
        return;
    }
    QSerialPort* serialPort = uartInstance->serialPort_;
    QByteArray data = serialPort->readAll();

    if (!uartInstance->getIsAutoFrame()) {
        // 不使用自动帧处理，逐字节处理
        processReceivedData(data, "串口接收", "", "", 0, 0, false);
    } else {
        // 使用自动帧处理，将数据添加到缓冲区
        receivedDataBuffer_.append(data);

        // 重启定时器（模拟空闲中断）
        frameTimer_->start(uartInstance->getAutoFrameTime());
    }
}   //处理串口数据接收

QString MainWindow::showReceiveData(const QByteArray& data, bool isHex) {
    //创建处理后返回值
    QString processedData;
    //获取接收数据时间戳
    QDateTime time = QDateTime::currentDateTime();
    QString timeString = time.toString("yyyy-MM-dd hh:mm:ss.zzz");
    // 直接使用原始字节数组的长度
    int byteCount = data.size();
    //如果16进制显示
    if (isHex)
    {
        // 将数据转换为十六进制表示，并在每两个字符之间添加空格
        QString hexString = data.toHex(' ').toUpper();
        processedData = "接收-"+timeString+"-"+hexString+"("+QString::number(byteCount)+")";
        return processedData;
    }
    else
    {
        processedData = "接收-"+timeString+"-"+QString::fromUtf8(data)+"("+QString::number(byteCount)+")";
        return processedData;
    }
}   //显示接收数据

void MainWindow::on_pushButton_sendDataClear_clicked() {
    // 清空发送数据输入框
    ui->plainTextEdit_sendData->clear();
}   //清空发送数据输入框

void MainWindow::on_pushButton_sendDataViewerClear_clicked() {
    // 获取当前光标位置
    QTextCursor cursor = ui->plainTextEdit_sendDataViewer->textCursor();
    
    // 如果有选中的文本，则只删除选中的行
    if (cursor.hasSelection()) {
        // 获取选中区域的起始和结束行号
        int startBlock = cursor.selectionStart();
        int endBlock = cursor.selectionEnd();
        
        // 设置光标位置并选择整行
        cursor.setPosition(startBlock);
        cursor.movePosition(QTextCursor::StartOfLine);
        cursor.setPosition(endBlock, QTextCursor::KeepAnchor);
        cursor.movePosition(QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
        
        // 删除选中的行
        cursor.removeSelectedText();
    } else {
        // 如果没有选中文本，则清除全部内容
        ui->plainTextEdit_sendDataViewer->clear();
    }
}   //清除发送记录

void MainWindow::on_pushButton_receiveDataViewerClear_clicked() {
    ui->plainTextEdit_receiveDataViewer->clear();
}   //清除接收数据处理

void MainWindow::checkLimitDataViewerLines() {
    const int MAX_LINES = 500;

    auto trimViewer = [](QPlainTextEdit* viewer, int maxLines) {
        QTextDocument* doc = viewer->document();
        // blockCount 包含末尾空块，实际条目数 = blockCount - 1
        int entries = doc->blockCount() - 1;
        if (entries > maxLines) {
            int removeCount = entries - maxLines;
            // 定位到第一个保留块（跳过要删除的块）
            QTextBlock block = doc->firstBlock();
            for (int i = 0; i < removeCount; ++i) {
                block = block.next();
            }
            // 选中头部到保留块之前的内容并删除
            QTextCursor cursor(doc->firstBlock());
            cursor.setPosition(block.position(), QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        }
    };

    trimViewer(ui->plainTextEdit_sendDataViewer, MAX_LINES);
    trimViewer(ui->plainTextEdit_receiveDataViewer, MAX_LINES);
}//保留最新500条记录
void MainWindow::handleTcpData()
{
    tcp* tcpInstance = tcp::getInstance();
    if (!tcpInstance) {
        return;
    }

    // 使用 sender() 获取实际触发信号的 socket，支持多客户端
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) {
        return;
    }

    while (socket->bytesAvailable() > 0) {
        QByteArray data = socket->readAll();
        processReceivedData(data, "TCP接收",
            socket->peerAddress().toString(), socket->localAddress().toString(),
            socket->peerPort(), socket->localPort(), true);
    }
}   //TCP数据处理

void MainWindow::setupTcpSignals()
{
    tcp* tcpInstance = tcp::getInstance();
    if (!tcpInstance || !tcpInstance->isConnected()) {
        return;
    }

    if (tcpInstance->getMode() == tcp::Mode::Client) {
        // 客户端模式：连接 readyRead
        if (tcpInstance->tcpSocket_) {
            connect(tcpInstance->tcpSocket_, &QTcpSocket::readyRead,
                    this, &MainWindow::handleTcpData, Qt::UniqueConnection);
        }
    } else {
        // 服务端模式：先断开旧连接防止重复，再持久监听新连接
        disconnect(tcpInstance->tcpServer_, &QTcpServer::newConnection,
                   this, nullptr);
        connect(tcpInstance->tcpServer_, &QTcpServer::newConnection,
                this, [this, tcpInstance]() {
                    while (tcpInstance->tcpServer_->hasPendingConnections()) {
                        QTcpSocket* client = tcpInstance->tcpServer_->nextPendingConnection();
                        tcpInstance->clientSockets_.append(client);
                        tcpInstance->tcpSocket_ = client;
                        connect(client, &QTcpSocket::readyRead,
                                this, &MainWindow::handleTcpData, Qt::UniqueConnection);
                        connect(client, &QTcpSocket::disconnected,
                                this, [this, tcpInstance, client]() {
                                    tcpInstance->clientSockets_.removeAll(client);
                                    if (tcpInstance->tcpSocket_ == client) {
                                        tcpInstance->tcpSocket_ = tcpInstance->clientSockets_.isEmpty()
                                            ? nullptr : tcpInstance->clientSockets_.last();
                                    }
                                    client->deleteLater();
                                });
                    }
                });
    }
}   //一次性建立TCP信号连接

void MainWindow::setupUdpSignals()
{
    udp* udpInstance = udp::getInstance();
    if (!udpInstance) {
        return;
    }

    // 断开旧连接防止重复，再重新连接
    disconnect(udpInstance->udpSocket_Recv, &QUdpSocket::readyRead,
               this, &MainWindow::handleUdpData);
    disconnect(udpInstance->udpSocket_Send, &QUdpSocket::readyRead,
               this, &MainWindow::handleUdpData);

    connect(udpInstance->udpSocket_Recv, &QUdpSocket::readyRead,
            this, &MainWindow::handleUdpData, Qt::UniqueConnection);
    connect(udpInstance->udpSocket_Send, &QUdpSocket::readyRead,
            this, &MainWindow::handleUdpData, Qt::UniqueConnection);

    // 绑定/加组到挂信号的这段时间里可能已经收到报文，这里主动抽一次，
    // 否则要等下一帧才会触发 readyRead（首帧看起来"丢了"）
    if (udpInstance->udpSocket_Recv->hasPendingDatagrams() ||
        udpInstance->udpSocket_Send->hasPendingDatagrams()) {
        handleUdpData();
    }
}   //一次性建立UDP信号连接

void MainWindow::setupSerialSignals()
{
    uart* uartInstance = uart::getInstance();
    if (!uartInstance || !uartInstance->isOpen()) {
        return;
    }

    // 断开旧连接防止重复，再重新连接
    disconnect(uartInstance->serialPort_, &QSerialPort::readyRead,
               this, &MainWindow::handleSerialData);
    connect(uartInstance->serialPort_, &QSerialPort::readyRead,
            this, &MainWindow::handleSerialData, Qt::UniqueConnection);
}   //一次性建立串口信号连接


