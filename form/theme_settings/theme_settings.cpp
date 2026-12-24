#include "theme_settings.h"
#include "ui_theme_settings.h"
#include <QColorDialog>
#include <QPushButton>
#include <QLabel>

ThemeSettings::ThemeSettings(const ThemeConfig& current, QWidget* parent)
    : QDialog(parent), ui(new Ui::ThemeSettings), cfg_(current), original_(current) {
    ui->setupUi(this);

    buildColorRows();

    connect(ui->pushButton_apply, &QPushButton::clicked, this, &ThemeSettings::on_pushButton_apply_clicked);
    connect(ui->pushButton_ok, &QPushButton::clicked, this, &ThemeSettings::on_pushButton_ok_clicked);
    connect(ui->pushButton_reset, &QPushButton::clicked, this, &ThemeSettings::on_pushButton_reset_clicked);
    connect(ui->pushButton_cancel, &QPushButton::clicked, this, &ThemeSettings::on_pushButton_cancel_clicked);
    connect(ui->comboBox_theme, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ThemeSettings::on_comboBox_theme_currentIndexChanged);

    syncUiFromCfg();
}

ThemeSettings::~ThemeSettings() {
    delete ui;
}

// 全部可配色行（标签 + ThemeConfig 成员指针），按视觉分组顺序排列
QVector<ColorDef> ThemeSettings::colorDefs() const {
    return {
        // 基础
        {tr("主背景"),           &ThemeConfig::bg},
        {tr("通用文字"),         &ThemeConfig::text},
        {tr("面板背景(主窗/菜单/状态栏)"), &ThemeConfig::panel},
        // 分组框
        {tr("分组边框"),         &ThemeConfig::groupBorder},
        {tr("分组标题"),         &ThemeConfig::groupTitle},
        // 表格
        {tr("表格背景"),         &ThemeConfig::tableBg},
        {tr("网格线"),           &ThemeConfig::grid},
        {tr("表头背景"),         &ThemeConfig::headerBg},
        {tr("表头文字"),         &ThemeConfig::headerText},
        {tr("表头边框"),         &ThemeConfig::headerBorder},
        {tr("表格选中"),         &ThemeConfig::tableSelection},
        {tr("标志行高亮"),       &ThemeConfig::flagRow},
        {tr("字节变化高亮"),     &ThemeConfig::changeHighlight},
        {tr("斑马纹(交替行)"),   &ThemeConfig::zebra},
        // 输入框 / 下拉
        {tr("输入框背景"),       &ThemeConfig::inputBg},
        {tr("输入框边框"),       &ThemeConfig::inputBorder},
        {tr("输入框文字"),       &ThemeConfig::inputText},
        // 按钮
        {tr("按钮背景"),         &ThemeConfig::btnBg},
        {tr("按钮边框"),         &ThemeConfig::btnBorder},
        {tr("按钮文字"),         &ThemeConfig::btnText},
        {tr("发送按钮"),         &ThemeConfig::sendButton},
        {tr("菜单项选中"),       &ThemeConfig::menuSel},
        // 状态栏 / 记录标签 / 连接
        {tr("状态栏文字"),       &ThemeConfig::statusText},
        {tr("记录标签-空闲"),    &ThemeConfig::recordIdle},
        {tr("记录标签-记录中"),  &ThemeConfig::recordActive},
        {tr("连接-已连接"),      &ThemeConfig::connOk},
        {tr("连接-未连接"),      &ThemeConfig::connBad},
    };
}

void ThemeSettings::buildColorRows() {
    auto defs = colorDefs();
    for (int i = 0; i < defs.size(); ++i) {
        const ColorDef& d = defs[i];
        auto* label = new QLabel(d.label, this);
        auto* btn = new QPushButton(this);
        btn->setMinimumHeight(24);
        btn->setProperty("colorRow", i);   // 记录行号，点击时反查
        connect(btn, &QPushButton::clicked, this, &ThemeSettings::onColorButtonClicked);
        ui->formColors->addRow(label, btn);
    }
}

void ThemeSettings::syncUiFromCfg() {
    ui->comboBox_theme->setCurrentIndex(cfg_.dark ? 0 : 1);
    auto defs = colorDefs();
    for (int i = 0; i < defs.size(); ++i) {
        updateColorButton(i, cfg_.*(defs[i].member));
    }
}

void ThemeSettings::updateColorButton(int row, const QColor& c) {
    // formColors 的行内字段控件是第 1 列（index 1）的 widget
    QLayoutItem* item = ui->formColors->itemAt(row, QFormLayout::FieldRole);
    if (!item) return;
    auto* btn = qobject_cast<QPushButton*>(item->widget());
    if (!btn) return;
    btn->setStyleSheet(QString("background-color: %1; border: 1px solid #888; border-radius: 4px;").arg(c.name()));
    btn->setText(c.name());   // 同时显示色值，便于辨识
    btn->setToolTip(c.name());
}

void ThemeSettings::onColorButtonClicked() {
    auto* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;
    bool ok = false;
    int row = btn->property("colorRow").toInt();
    auto defs = colorDefs();
    if (row < 0 || row >= defs.size()) return;
    const ColorDef& d = defs[row];
    QColor current = cfg_.*(d.member);
    QColor picked = QColorDialog::getColor(current, this, tr("选择颜色 - %1").arg(d.label));
    if (picked.isValid()) {
        cfg_.*(d.member) = picked;
        updateColorButton(row, picked);
        emit applyTheme(cfg_, false);   // 实时预览
    }
}

void ThemeSettings::on_comboBox_theme_currentIndexChanged(int index) {
    bool wantDark = (index == 0);
    if (wantDark != cfg_.dark) {
        cfg_ = themeDefaults(wantDark);   // 套用对应基底（含当前已展开的全部颜色）
        syncUiFromCfg();
    }
    emit applyTheme(cfg_, false);          // 切换深/浅色实时预览
}

void ThemeSettings::on_pushButton_apply_clicked() {
    emit applyTheme(cfg_, false);       // 预览，不持久化
}

void ThemeSettings::on_pushButton_ok_clicked() {
    emit applyTheme(cfg_, true);        // 应用并持久化
    accept();
}

void ThemeSettings::on_pushButton_reset_clicked() {
    cfg_ = themeDefaults(cfg_.dark);    // 恢复当前模式的默认基底
    syncUiFromCfg();
    emit applyTheme(cfg_, false);       // 预览默认
}

void ThemeSettings::on_pushButton_cancel_clicked() {
    reject();   // reject() 已负责还原到打开时的主题（不持久化）
}

void ThemeSettings::reject() {
    emit applyTheme(original_, false);  // 关闭（含 ESC/点 X）也还原实时改动
    QDialog::reject();
}
