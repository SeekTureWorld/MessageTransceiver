#pragma once

#include <QDialog>
#include <QColor>
#include "theme_config.h"

namespace Ui {
class ThemeSettings;
}

// 单个可配色行的描述：标签 + 指向 ThemeConfig 中对应 QColor 成员
struct ColorDef {
    QString label;
    QColor ThemeConfig::* member;
};

class ThemeSettings : public QDialog {
    Q_OBJECT

public:
    explicit ThemeSettings(const ThemeConfig& current, QWidget* parent = nullptr);
    ~ThemeSettings();

signals:
    // save=true 时主窗口会持久化到 QSettings
    void applyTheme(const ThemeConfig& cfg, bool save);

private slots:
    void onColorButtonClicked();
    void on_comboBox_theme_currentIndexChanged(int index);
    void on_pushButton_apply_clicked();
    void on_pushButton_ok_clicked();
    void on_pushButton_reset_clicked();
    void on_pushButton_cancel_clicked();

protected:
    void reject() override;

private:
    Ui::ThemeSettings* ui;
    ThemeConfig cfg_;
    ThemeConfig original_;

    // 全部可配色行（按分组顺序，dialog 内动态生成）
    QVector<ColorDef> colorDefs() const;

    void buildColorRows();          // 在滚动区 formColors 动态建行
    void syncUiFromCfg();           // 同步 combo + 所有色块按钮
    void updateColorButton(int row, const QColor& c);
};
