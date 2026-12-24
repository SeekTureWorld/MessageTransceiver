#include <QApplication>
#include <QDir>
#include "form/mainwindow/mainwindow.h"

int main(int argc, char* argv[]) {
    QApplication a(argc, argv);
    
    // 添加插件路径（必须在创建任何窗口之前）
    QApplication::addLibraryPath(QCoreApplication::applicationDirPath() + "/plugins");
    
    a.setWindowIcon(QIcon(":/icons/logo.ico"));  // 设置全局图标

    // 主题（QSS + 可配置颜色）由 MainWindow::init() 统一应用，详见 theme_config.h

    MainWindow w;
    w.show();
    return QApplication::exec();
}