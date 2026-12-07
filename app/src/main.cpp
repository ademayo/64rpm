// SPDX-License-Identifier: MIT
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include <cstdio>
#include <clocale>
#include <cstring>

#if defined(Q_OS_UNIX)
#include <langinfo.h>
#endif

#include "backend.h"

int main(int argc, char *argv[])
{
#if defined(Q_OS_UNIX)
    // Qt requires a UTF-8 locale and switches to C.UTF-8 itself when it sees
    // another charset. Do that before Qt starts so it does not warn.
    std::setlocale(LC_ALL, "");
    const char *codeset = nl_langinfo(CODESET);
    if (codeset && std::strcmp(codeset, "UTF-8") != 0 && std::strcmp(codeset, "utf8") != 0
        && std::setlocale(LC_ALL, "C.UTF-8")) {
        qputenv("LC_ALL", "C.UTF-8");
    }
#endif
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("64RPM"));
    QCoreApplication::setApplicationName(QStringLiteral("64RPM Editor"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    const QStringList args = QCoreApplication::arguments();
    bool buildMode = false;
    QString projectDir;
    QString saveBundlePath;
    int initialPage = 0;
    for (int i = 1; i < args.size(); ++i) {
        if (args[i] == QStringLiteral("--version")) {
            std::printf("64RPM %s\n", qPrintable(QCoreApplication::applicationVersion()));
            return 0;
        } else if (args[i] == QStringLiteral("--build")) buildMode = true;
        else if (args[i] == QStringLiteral("--save-bundle") && i + 1 < args.size())
            saveBundlePath = args[++i];
        else if (args[i] == QStringLiteral("--page") && i + 1 < args.size()) initialPage = args[++i].toInt();
        else if (!args[i].startsWith(QLatin1Char('-'))) projectDir = args[i];
    }

    Backend backend;
    backend.setBatchMode(buildMode);

    if (!projectDir.isEmpty()) {
        if (projectDir.endsWith(QStringLiteral(".rpm64"), Qt::CaseInsensitive))
            backend.openBundle(QUrl::fromLocalFile(projectDir));
        else backend.loadProjectPath(projectDir);
    }
    if (!saveBundlePath.isEmpty()) {
        if (!backend.hasProject()) return 2;
        return backend.saveBundle(QUrl::fromLocalFile(saveBundlePath)) ? 0 : 2;
    }

    if (buildMode) {
        QObject::connect(&backend, &Backend::buildFinished, &app, [&app](bool ok) { app.exit(ok ? 0 : 1); });
        if (!backend.hasProject()) return 2;
        if (!backend.build()) return 2;
        return app.exec();
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("initialPage"), initialPage);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) return -1;
    return app.exec();
}
