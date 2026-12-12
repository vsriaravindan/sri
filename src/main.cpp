// sri — one window for the neon theme stack and the Omarchy shell plugins.

#include <QGuiApplication>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTextStream>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

void printUsage()
{
    QTextStream out(stdout);
    out << "sri — control panel for the neon theme stack and shell plugins\n\n"
        << "usage:\n"
        << "  sri                  open the window\n"
        << "  sri open             open the window\n"
        << "  sri status --json    print the neon-mode status as JSON, no window\n"
        << "  sri status           print the neon-mode status as text\n"
        << "  sri --help           show this help\n";
}

// The agent-facing path: read the status without a display. The platform is
// forced offscreen before QGuiApplication so no Wayland or X connection is
// attempted, whether or not the caller has a session.
int runStatusCommand(const QStringList &arguments)
{
    Backend backend;
    Backend::Status status;
    QString error;
    const bool ok = backend.readStatusSync(status, error);

    QJsonObject object;
    object.insert(QStringLiteral("pluginInstalled"), backend.pluginInstalled());
    object.insert(QStringLiteral("enabled"), status.valid ? status.enabled : false);
    object.insert(QStringLiteral("theme"), status.theme);
    object.insert(QStringLiteral("boot"), status.valid ? status.boot : QStringLiteral("none"));
    object.insert(QStringLiteral("plymouth"), status.plymouth);

    if (arguments.contains(QStringLiteral("--json"))) {
        QTextStream(stdout) << QJsonDocument(object).toJson(QJsonDocument::Compact) << Qt::endl;
    } else {
        QTextStream out(stdout);
        out << "enabled: " << (object.value(QStringLiteral("enabled")).toBool() ? "true" : "false")
            << "\ntheme: " << object.value(QStringLiteral("theme")).toString()
            << "\nboot: " << object.value(QStringLiteral("boot")).toString()
            << "\nplymouth: " << object.value(QStringLiteral("plymouth")).toString()
            << "\nplugin installed: "
            << (backend.pluginInstalled() ? "true" : "false") << Qt::endl;
    }

    if (!ok) {
        QTextStream(stderr) << (error.isEmpty() ? QStringLiteral("Could not read the neon status.")
                                                : error)
                            << Qt::endl;
        return 1;
    }
    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    QStringList arguments;
    arguments.reserve(qMax(0, argc - 1));
    for (int index = 1; index < argc; ++index)
        arguments << QString::fromLocal8Bit(argv[index]);

    const QString command = arguments.value(0);
    const bool statusCommand = command == QLatin1String("status");
    if (statusCommand)
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("sri"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setDesktopFileName(QStringLiteral("sri"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("sri")));

    if (statusCommand)
        return runStatusCommand(arguments);

    if (command == QLatin1String("--help") || command == QLatin1String("-h")
        || command == QLatin1String("help")) {
        printUsage();
        return 0;
    }
    if (!command.isEmpty() && command != QLatin1String("open")) {
        QTextStream(stderr) << "sri: unknown command '" << command << "'\n\n";
        printUsage();
        return 2;
    }

    QQuickStyle::setStyle(QStringLiteral("Material"));

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    // Reads only: the status and the plugin list are loaded when the window
    // opens, but no toggle is ever run until the user asks for one.
    backend.refresh();

    return app.exec();
}
