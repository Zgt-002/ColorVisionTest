#include "bank.h"
#include "window.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ColorVisionTest"));
    QApplication::setApplicationDisplayName(QStringLiteral("色觉测试"));

    QDir appFolder(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
    // macOS 的可执行文件在 .app 内，外部 banks 目录放在 .app 同级。
    if (appFolder.path().endsWith(".app/Contents/MacOS"))
        appFolder.cd("../../..");
#endif
    QStringList errors;
    const auto banks = loadBanks(appFolder.filePath("banks"), errors);
    if (banks.isEmpty()) {
        QMessageBox::critical(nullptr, QStringLiteral("无法开始测试"),
                              QStringLiteral("没有可用题库。\n") + errors.join('\n'));
        return 1;
    }
    if (!errors.isEmpty())
        QMessageBox::warning(nullptr, QStringLiteral("部分题库无法加载"), errors.join('\n'));

    MainWindow window(banks);
    window.show();
    return app.exec();
}
