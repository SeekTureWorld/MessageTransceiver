#pragma once

#include <QString>
#include <QColor>
#include <QSettings>
#include <QVariant>
#include <QMetaType>

// 主题配置：集中管理"全部有颜色的部分"，供 QSS 生成与表格/状态栏代码着色共用。
// 每个有色元素都是独立可配字段；深/浅色仅决定默认值，可逐项覆盖。

// 深 / 浅 色基底默认值（前向声明，供 ThemeConfig 默认构造使用）
struct ThemeConfig;
ThemeConfig themeDefaults(bool dark);

struct ThemeConfig {
    bool   dark = true;   // 深色 / 浅色（切换时套用对应默认基底，但各颜色仍可独立改）

    // —— 基础：背景 / 文字 / 面板 ——
    QColor bg            = QColor("#2b2b2b");  // QWidget 通用背景
    QColor text          = QColor("#e0e0e0");  // 通用文字
    QColor panel         = QColor("#232323");  // 主窗口 / 菜单栏 / 状态栏 背景

    // —— 分组框 ——
    QColor groupBorder   = QColor("#3a3a3a");  // 分组边框
    QColor groupTitle    = QColor("#4fc3f7");  // 分组标题字色

    // —— 表格 ——
    QColor tableBg       = QColor("#1e1e1e");  // 表格背景
    QColor grid          = QColor("#333333");  // 网格线
    QColor headerBg      = QColor("#37474f");  // 表头背景
    QColor headerText    = QColor("#eceff1");  // 表头文字
    QColor headerBorder  = QColor("#455a64");  // 表头边框
    QColor tableSelection= QColor("#1976d2");  // 表格 / 下拉选中
    QColor flagRow       = QColor("#7c4d9b");  // 接收表"标志"行整行高亮
    QColor changeHighlight=QColor("#ffc850");  // 字节变化高亮
    QColor zebra         = QColor("#262626");  // 表格斑马纹（交替行底色）

    // —— 输入框 / 下拉 ——
    QColor inputBg       = QColor("#1e1e1e");  // 输入框背景
    QColor inputBorder   = QColor("#555555");  // 输入框边框
    QColor inputText     = QColor("#e0e0e0");  // 输入框文字

    // —— 按钮（悬停/按下/禁用由基底派生，见 buildAppStyleSheet）——
    QColor btnBg         = QColor("#3a3a3a");  // 按钮背景
    QColor btnBorder     = QColor("#555555");  // 按钮边框
    QColor btnText       = QColor("#e0e0e0");  // 按钮文字
    QColor sendButton    = QColor("#2e7d32");  // 发送按钮
    QColor menuSel       = QColor("#37474f");  // 菜单项选中背景

    // —— 状态栏 / 数据记录标签 ——
    QColor statusText    = QColor("#b0b0b0");  // 状态栏文字
    QColor recordIdle    = QColor("#b0b0b0");  // 数据记录：空闲
    QColor recordActive  = QColor("#4caf50");  // 数据记录：记录中
    QColor connOk        = QColor("#4caf50");  // 连接状态：已连接
    QColor connBad       = QColor("#ef5350");  // 连接状态：未连接/断开

    // 默认构造 = 深色默认基底（内联初值）；不再调用 themeDefaults，避免与下方工厂互递归导致栈溢出
    ThemeConfig() = default;
};

// 深 / 浅 色基底默认值
inline ThemeConfig themeDefaults(bool dark) {
    ThemeConfig t;
    t.dark = dark;
    if (dark) {
        t.bg             = QColor("#2b2b2b");
        t.text           = QColor("#e0e0e0");
        t.panel          = QColor("#232323");
        t.groupBorder    = QColor("#3a3a3a");
        t.groupTitle     = QColor("#4fc3f7");
        t.tableBg        = QColor("#1e1e1e");
        t.grid           = QColor("#333333");
        t.headerBg       = QColor("#37474f");
        t.headerText     = QColor("#eceff1");
        t.headerBorder   = QColor("#455a64");
        t.tableSelection = QColor("#1976d2");
        t.flagRow        = QColor("#7c4d9b");
        t.changeHighlight= QColor("#ffc850");
        t.zebra         = QColor("#262626");
        t.inputBg        = QColor("#1e1e1e");
        t.inputBorder    = QColor("#555555");
        t.inputText      = QColor("#e0e0e0");
        t.btnBg          = QColor("#3a3a3a");
        t.btnBorder      = QColor("#555555");
        t.btnText        = QColor("#e0e0e0");
        t.sendButton     = QColor("#2e7d32");
        t.menuSel        = QColor("#37474f");
        t.statusText     = QColor("#b0b0b0");
        t.recordIdle     = QColor("#b0b0b0");
        t.recordActive   = QColor("#4caf50");
        t.connOk         = QColor("#4caf50");
        t.connBad        = QColor("#ef5350");
    } else {
        t.bg             = QColor("#f5f5f5");
        t.text           = QColor("#212121");
        t.panel          = QColor("#e8e8e8");
        t.groupBorder    = QColor("#c8c8c8");
        t.groupTitle     = QColor("#0277bd");
        t.tableBg        = QColor("#ffffff");
        t.grid           = QColor("#e0e0e0");
        t.headerBg       = QColor("#dcdcdc");
        t.headerText     = QColor("#212121");
        t.headerBorder   = QColor("#bcbcbc");
        t.tableSelection = QColor("#1976d2");
        t.flagRow        = QColor("#7c4d9b");
        t.changeHighlight= QColor("#ef6c00");
        t.zebra         = QColor("#f0f0f0");
        t.inputBg        = QColor("#ffffff");
        t.inputBorder    = QColor("#bdbdbd");
        t.inputText      = QColor("#212121");
        t.btnBg          = QColor("#e0e0e0");
        t.btnBorder      = QColor("#bdbdbd");
        t.btnText        = QColor("#212121");
        t.sendButton     = QColor("#2e7d32");
        t.menuSel        = QColor("#dcdcdc");
        t.statusText     = QColor("#616161");
        t.recordIdle     = QColor("#616161");
        t.recordActive   = QColor("#2e7d32");
        t.connOk         = QColor("#2e7d32");
        t.connBad        = QColor("#c62828");
    }
    return t;
}

// 由基底派生：按钮悬停/按下/禁用（避免给每档都配一个相近色，保持对话框聚焦主要色）
inline QColor hoverOf (const QColor& c, bool dark) { return dark ? c.lighter(120) : c.darker(110); }
inline QColor pressOf (const QColor& c, bool dark) { return dark ? c.darker(120)  : c.darker(130); }
inline QColor disBgOf (const QColor& c, bool dark) { return dark ? c.darker(110)  : c.lighter(106); }

// 由配置生成整套应用 QSS（深/浅色基底 + 全部可配置颜色）
inline QString buildAppStyleSheet(const ThemeConfig& t) {
    const QString bg      = t.bg.name();
    const QString text    = t.text.name();
    const QString panel   = t.panel.name();
    const QString gBorder = t.groupBorder.name();
    const QString gTitle  = t.groupTitle.name();
    const QString tBg     = t.tableBg.name();
    const QString grid    = t.grid.name();
    const QString hBg     = t.headerBg.name();
    const QString hText   = t.headerText.name();
    const QString hBorder = t.headerBorder.name();
    const QString sel     = t.tableSelection.name();
    const QString iBg     = t.inputBg.name();
    const QString iBorder = t.inputBorder.name();
    const QString iText   = t.inputText.name();
    const QString btnBg   = t.btnBg.name();
    const QString btnBord = t.btnBorder.name();
    const QString btnTxt  = t.btnText.name();
    const QString btnHov  = hoverOf(t.btnBg, t.dark).name();
    const QString btnPre  = pressOf(t.btnBg, t.dark).name();
    const QString btnDis  = disBgOf(t.btnBg, t.dark).name();
    const QString btnDisT = t.dark ? "#777777" : "#9e9e9e";
    const QString send    = t.sendButton.name();
    const QString sendHov = hoverOf(t.sendButton, t.dark).name();
    const QString menuSel = t.menuSel.name();
    const QString statTxt = t.statusText.name();
    const QString zebra   = t.zebra.name();

    return QString(R"(
        QWidget { background-color: %1; color: %2; font-size: 10pt; }
        QMainWindow, QMenuBar, QStatusBar { background-color: %3; }
        QGroupBox {
            border: 1px solid %4; border-radius: 6px;
            margin-top: 12px; padding-top: 10px;
            font-weight: bold; color: %5;
        }
        QGroupBox#groupBox_sendLog, QGroupBox#groupBox_recv { margin-top: 2px; padding-top: 2px; }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; }
        QTableWidget {
            background-color: %6; gridline-color: %7;
            border: 1px solid %4;
            selection-background-color: %8; selection-color: #ffffff;
            alternate-background-color: %26;
        }
        QHeaderView::section {
            background-color: %9; color: %10;
            border: 1px solid %11; padding: 4px;
        }
        QLineEdit, QPlainTextEdit, QComboBox, QSpinBox {
            background-color: %12; border: 1px solid %13;
            border-radius: 4px; padding: 3px; color: %14;
        }
        QPlainTextEdit { font-family: "Consolas","Courier New",monospace; }
        QComboBox QAbstractItemView {
            background-color: %12; color: %14;
            selection-background-color: %8;
        }
        QPushButton {
            background-color: %15; border: 1px solid %16;
            border-radius: 5px; padding: 5px 12px; color: %17;
        }
        QPushButton:hover { background-color: %18; }
        QPushButton:pressed { background-color: %19; }
        QPushButton:disabled { background-color: %20; color: %21; }
        QPushButton#pushButton_sendData { background-color: %22; font-weight: bold; }
        QPushButton#pushButton_sendData:hover { background-color: %23; }
        QCheckBox, QRadioButton { spacing: 4px; }
        QScrollArea { border: none; }
        QStatusBar { color: %24; }
        QMenuBar::item:selected { background-color: %25; }
    )")
    .arg(bg, text, panel, gBorder, gTitle,
         tBg, grid, sel, hBg, hText, hBorder,
         iBg, iBorder, iText, btnBg, btnBord, btnTxt, btnHov,
         btnPre, btnDis, btnDisT, send, sendHov, statTxt, menuSel, zebra);
}

inline ThemeConfig loadTheme() {
    QSettings s("MessageTransceiver", "MessageTransceiver");

    // 先确定深/浅色基底：缺失或损坏的单项颜色一律回退到该基底默认值。
    // 旧版本用二进制 QVariant 保存颜色，跨版本/跨构建读取失败时会得到无效色，
    // 导致打开程序后主题异常，必须点"重置默认"才恢复。
    const bool dark = s.value("theme/dark", true).toBool();
    ThemeConfig t = themeDefaults(dark);

    auto loadColor = [&s](const char* key, QColor& dst) {
        const QVariant v = s.value(QString::fromLatin1(key));
        if (!v.isValid()) return;   // 无记录：保留当前基底默认值

        // 兼容旧版本：颜色以二进制 QVariant 保存
        if (v.metaType().id() == QMetaType::QColor) {
            const QColor c = v.value<QColor>();
            if (c.isValid()) dst = c;
            return;
        }

        // 新版本：颜色以 "#RRGGBB" 字符串保存
        const QString str = v.toString().trimmed();
        if (str.isEmpty()) return;
        const QColor c(str);
        if (c.isValid()) dst = c;
    };

    loadColor("theme/bg",              t.bg);
    loadColor("theme/text",            t.text);
    loadColor("theme/panel",           t.panel);
    loadColor("theme/groupBorder",     t.groupBorder);
    loadColor("theme/groupTitle",      t.groupTitle);
    loadColor("theme/tableBg",         t.tableBg);
    loadColor("theme/grid",            t.grid);
    loadColor("theme/headerBg",        t.headerBg);
    loadColor("theme/headerText",      t.headerText);
    loadColor("theme/headerBorder",    t.headerBorder);
    loadColor("theme/tableSelection",  t.tableSelection);
    loadColor("theme/flagRow",         t.flagRow);
    loadColor("theme/changeHighlight", t.changeHighlight);
    loadColor("theme/zebra",           t.zebra);
    loadColor("theme/inputBg",         t.inputBg);
    loadColor("theme/inputBorder",     t.inputBorder);
    loadColor("theme/inputText",       t.inputText);
    loadColor("theme/btnBg",           t.btnBg);
    loadColor("theme/btnBorder",       t.btnBorder);
    loadColor("theme/btnText",         t.btnText);
    loadColor("theme/sendButton",      t.sendButton);
    loadColor("theme/menuSel",         t.menuSel);
    loadColor("theme/statusText",      t.statusText);
    loadColor("theme/recordIdle",      t.recordIdle);
    loadColor("theme/recordActive",    t.recordActive);
    loadColor("theme/connOk",          t.connOk);
    loadColor("theme/connBad",         t.connBad);
    return t;
}

inline void saveTheme(const ThemeConfig& t) {
    QSettings s("MessageTransceiver", "MessageTransceiver");
    s.setValue("theme/dark", t.dark);
    // 统一以 "#RRGGBB" 字符串保存，避免二进制 QVariant 跨版本读取失败
    s.setValue("theme/bg",              t.bg.name());
    s.setValue("theme/text",            t.text.name());
    s.setValue("theme/panel",           t.panel.name());
    s.setValue("theme/groupBorder",     t.groupBorder.name());
    s.setValue("theme/groupTitle",      t.groupTitle.name());
    s.setValue("theme/tableBg",         t.tableBg.name());
    s.setValue("theme/grid",            t.grid.name());
    s.setValue("theme/headerBg",        t.headerBg.name());
    s.setValue("theme/headerText",      t.headerText.name());
    s.setValue("theme/headerBorder",    t.headerBorder.name());
    s.setValue("theme/tableSelection",  t.tableSelection.name());
    s.setValue("theme/flagRow",         t.flagRow.name());
    s.setValue("theme/changeHighlight", t.changeHighlight.name());
    s.setValue("theme/zebra",           t.zebra.name());
    s.setValue("theme/inputBg",         t.inputBg.name());
    s.setValue("theme/inputBorder",     t.inputBorder.name());
    s.setValue("theme/inputText",       t.inputText.name());
    s.setValue("theme/btnBg",           t.btnBg.name());
    s.setValue("theme/btnBorder",       t.btnBorder.name());
    s.setValue("theme/btnText",         t.btnText.name());
    s.setValue("theme/sendButton",      t.sendButton.name());
    s.setValue("theme/menuSel",         t.menuSel.name());
    s.setValue("theme/statusText",      t.statusText.name());
    s.setValue("theme/recordIdle",      t.recordIdle.name());
    s.setValue("theme/recordActive",    t.recordActive.name());
    s.setValue("theme/connOk",          t.connOk.name());
    s.setValue("theme/connBad",         t.connBad.name());
    s.sync();   // 立即落盘，避免调试被强制结束时丢失
}
