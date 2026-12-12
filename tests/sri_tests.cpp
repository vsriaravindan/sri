#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

bool writeFile(const QString &path, const QByteArray &contents, bool executable = false)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    if (file.write(contents) != contents.size())
        return false;
    file.close();
    if (!executable)
        return true;
    return QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                                           | QFile::ReadGroup | QFile::ExeGroup);
}

QString readText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

// A fake neon-mode that records its arguments and answers `status` with a
// status of the test's choosing.
QString fakeNeonMode(const QTemporaryDir &dir, const QString &statusJson,
                     const QByteArray &onStderr = {}, int onExit = 0)
{
    const QString script = dir.filePath("neon-mode");
    const QString log = dir.filePath("neon.log");
    const QByteArray body = "#!/bin/sh\n"
                            "printf '%s\\n' \"$*\" >> '" + log.toUtf8() + "'\n"
                            "case \"$1\" in\n"
                            "  status) printf '%s\\n' '" + statusJson.toUtf8() + "'; exit 0 ;;\n"
                            "  on) printf '%s' '" + onStderr + "' >&2; exit " + QByteArray::number(onExit) + " ;;\n"
                            "  off) exit " + QByteArray::number(onExit) + " ;;\n"
                            "esac\n"
                            "exit 2\n";
    return writeFile(script, body, true) ? script : QString();
}

QString fakeOmarchy(const QTemporaryDir &dir, const QByteArray &listJson)
{
    const QString script = dir.filePath("omarchy");
    const QString log = dir.filePath("omarchy.log");
    const QByteArray body = "#!/bin/sh\n"
                            "printf '%s\\n' \"$*\" >> '" + log.toUtf8() + "'\n"
                            "if [ \"$1\" = plugin ] && [ \"$2\" = list ]; then\n"
                            "  printf '%s\\n' '" + listJson + "'; exit 0\n"
                            "fi\n"
                            "exit 0\n";
    return writeFile(script, body, true) ? script : QString();
}

} // namespace

class SriTests : public QObject {
    Q_OBJECT

private slots:
    // ---------------------------------------------------------------- commands
    void neonCommandLines()
    {
        QCOMPARE(Backend::neonArguments(Backend::NeonAction::On), QStringList{"on"});
        QCOMPARE(Backend::neonArguments(Backend::NeonAction::Off), QStringList{"off"});
        QCOMPARE(Backend::neonArguments(Backend::NeonAction::Status), QStringList{"status"});
        QCOMPARE(Backend::neonArguments(Backend::NeonAction::On, true),
                 (QStringList{"on", "--user-only"}));
        QCOMPARE(Backend::neonArguments(Backend::NeonAction::Off, true),
                 (QStringList{"off", "--user-only"}));
        // Status never takes --user-only, even if a caller passes it.
        QCOMPARE(Backend::neonArguments(Backend::NeonAction::Status, true),
                 QStringList{"status"});
    }

    void pluginCommandLines()
    {
        QCOMPARE(Backend::pluginListArguments(),
                 (QStringList{"plugin", "list", "--json"}));
        QCOMPARE(Backend::pluginToggleArguments("sri.hud", true),
                 (QStringList{"plugin", "enable", "sri.hud"}));
        QCOMPARE(Backend::pluginToggleArguments("sri.hud", false),
                 (QStringList{"plugin", "disable", "sri.hud"}));

        // A hostile-looking id stays one argument; there is no shell to parse.
        const QStringList hostile = Backend::pluginToggleArguments("x; rm -rf /", false);
        QCOMPARE(hostile.size(), 3);
        QCOMPARE(hostile.at(2), QString("x; rm -rf /"));
    }

    // ----------------------------------------------------------------- parsing
    void statusParsing()
    {
        QString error;
        const Backend::Status status = Backend::parseStatus(
            R"({"enabled":true,"theme":"neon-hud","boot":"done","plymouth":"neon-hud"})", &error);
        QVERIFY2(status.valid, qPrintable(error));
        QVERIFY(status.enabled);
        QCOMPARE(status.theme, QString("neon-hud"));
        QCOMPARE(status.boot, QString("done"));
        QCOMPARE(status.plymouth, QString("neon-hud"));
    }

    void statusParsingKeepsTheFourBootStates()
    {
        for (const QString boot : {"done", "partial", "pending-revert", "none"}) {
            const QByteArray json = "{\"enabled\":true,\"theme\":\"x\",\"boot\":\"" + boot.toUtf8()
                                    + "\",\"plymouth\":\"y\"}";
            const Backend::Status status = Backend::parseStatus(json);
            QVERIFY(status.valid);
            QCOMPARE(status.boot, boot);
        }

        // A missing boot field is the same as nothing applied.
        const Backend::Status missing =
            Backend::parseStatus(R"({"enabled":false,"theme":"x","plymouth":"y"})");
        QVERIFY(missing.valid);
        QCOMPARE(missing.boot, QString("none"));
        QVERIFY(!missing.enabled);
    }

    void statusParsingRejectsGarbage()
    {
        QString error;
        const Backend::Status empty = Backend::parseStatus("not json", &error);
        QVERIFY(!empty.valid);
        QVERIFY(!error.isEmpty());

        error.clear();
        const Backend::Status objectless = Backend::parseStatus(R"(["done"])", &error);
        QVERIFY(!objectless.valid);
        QVERIFY(!error.isEmpty());

        error.clear();
        const Backend::Status unknown = Backend::parseStatus("{}", &error);
        QVERIFY(!unknown.valid);
        QVERIFY(!error.isEmpty());
    }

    void statusStringsAreClamped()
    {
        const QString longTheme(400, QLatin1Char('t'));
        const QByteArray json = "{\"enabled\":true,\"theme\":\"" + longTheme.toUtf8()
                                + "\\n  \",\"boot\":\" DONE \",\"plymouth\":\"plain\"}";
        const Backend::Status status = Backend::parseStatus(json);
        QVERIFY(status.valid);
        QCOMPARE(status.boot, QString("done"));
        QVERIFY(status.theme.size() <= 160);
        QVERIFY(!status.theme.contains(QLatin1Char('\n')));
    }

    void textHelpersTrimAndClamp()
    {
        QCOMPARE(Backend::clamp("  a\n\tb  "), QString("a b"));
        QCOMPARE(Backend::clamp(QString(300, QLatin1Char('x')), 20).size(), 20);
        QCOMPARE(Backend::lastErrorLine("\n\nfirst\n  last line  \n\n"), QString("last line"));
        QCOMPARE(Backend::lastErrorLine(""), QString());
    }

    void pluginListParsing()
    {
        const QByteArray json = R"([
            {"id":"b","name":"Beta","kinds":["panel"],"enabled":false,"firstParty":false},
            {"id":"a","name":"Alpha","kinds":["bar-widget","service"],"enabled":true,"firstParty":true},
            {"name":"No id"},
            {"id":"c","name":"   ","enabled":true,"firstParty":true}
        ])";

        QString error;
        QVariantList plugins = Backend::parsePlugins(json, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(plugins.size(), 3);

        // Enabled first, then by name; the idless entry is skipped and an
        // empty name falls back to the id.
        const QVariantMap first = plugins.at(0).toMap();
        QCOMPARE(first.value("id").toString(), QString("a"));
        QCOMPARE(first.value("name").toString(), QString("Alpha"));
        QCOMPARE(first.value("state").toString(), QString("enabled"));
        QCOMPARE(first.value("source").toString(), QString("first-party"));
        QCOMPARE(first.value("kinds").toList().size(), 2);

        QCOMPARE(plugins.at(1).toMap().value("id").toString(), QString("c"));
        QCOMPARE(plugins.at(1).toMap().value("name").toString(), QString("c"));
        QCOMPARE(plugins.at(2).toMap().value("id").toString(), QString("b"));
        QCOMPARE(plugins.at(2).toMap().value("state").toString(), QString("disabled"));
        QCOMPARE(plugins.at(2).toMap().value("source").toString(), QString("third-party"));
    }

    void pluginListParsingRejectsGarbage()
    {
        QString error;
        Backend::parsePlugins("not json", &error);
        QVERIFY(!error.isEmpty());

        error.clear();
        Backend::parsePlugins(R"({"plugins":[]})", &error);
        QVERIFY(!error.isEmpty());

        error.clear();
        const QVariantList empty = Backend::parsePlugins("[]", &error);
        QVERIFY(error.isEmpty());
        QVERIFY(empty.isEmpty());
    }

    void pluginListSortsEnabledByName()
    {
        const QVariantList plugins = Backend::parsePlugins(R"([
            {"id":"1","name":"zeta","enabled":true},
            {"id":"2","name":"beta","enabled":true},
            {"id":"3","name":"Alpha","enabled":false}
        ])");
        QCOMPARE(plugins.at(0).toMap().value("name").toString(), QString("beta"));
        QCOMPARE(plugins.at(1).toMap().value("name").toString(), QString("zeta"));
        QCOMPARE(plugins.at(2).toMap().value("name").toString(), QString("Alpha"));
    }

    // ------------------------------------------------------------------ theme
    void themeFallsBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath("theme/colors.toml"), "accent = \"#112233\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString response = dir.filePath("response.json");
        const QString command = dir.filePath("hyprctl");
        QVERIFY(writeFile(command,
                          "#!/bin/sh\ncat '" + response.toUtf8() + "'\n", true));
        QVERIFY(writeFile(response, "{\"int\":0}"));

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        QVERIFY(writeFile(response, "{\"int\":6}"));
        QTRY_COMPARE(theme.radius(), 6);
    }

    // -------------------------------------------------------------- translator
    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Translator translator(dir.filePath("language"), dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorShipsEnglishPluralForms()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Translator translator(dir.filePath("language"), QStringLiteral(":/i18n"));
        QCOMPARE(translator.language(), QString("en"));
        // QTranslator returns the form with %n intact; Qt and QML substitute
        // the count when the string is actually rendered.
        QCOMPARE(translator.translate("Main", "%n plugins", nullptr, 1), QString("%n plugin"));
        QCOMPARE(translator.translate("Main", "%n plugins", nullptr, 8), QString("%n plugins"));
    }

    void translatorFollowsRegionalCatalog()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath("language"), "pt-BR\n"));
        QVERIFY(writeFile(dir.filePath("pt.json"), R"({"Save":"Guardar","Open":"Abrir"})"));
        QVERIFY(writeFile(dir.filePath("pt-BR.json"), R"({"Save":"Salvar"})"));

        Translator translator(dir.filePath("language"), dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    // ---------------------------------------------------------------- backend
    void missingPluginIsReported()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Backend backend(dir.filePath("missing-neon-mode"), dir.filePath("omarchy"));
        QVERIFY(!backend.pluginInstalled());
        QCOMPARE(backend.pluginPath(), dir.filePath("missing-neon-mode"));

        backend.refreshStatus();
        QVERIFY(!backend.statusLoaded());
        QVERIFY(backend.statusError().isEmpty());
    }

    void actionRunsAsynchronouslyAndRefreshesStatus()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString neon = fakeNeonMode(
            dir, R"({"enabled":true,"theme":"neon-hud","boot":"done","plymouth":"neon-hud"})");
        QVERIFY(!neon.isEmpty());
        const QString log = dir.filePath("neon.log");
        Backend backend(neon, dir.filePath("omarchy"));

        QVERIFY(backend.pluginInstalled());
        backend.setNeonMode(true);
        QVERIFY(backend.busy());
        QCOMPARE(backend.busyAction(), QString("on"));

        QTRY_VERIFY(!backend.busy());
        QTRY_VERIFY(backend.statusLoaded());
        QVERIFY(backend.enabled());
        QCOMPARE(backend.boot(), QString("done"));
        QVERIFY(readText(log).contains("on"));

        // The action exits before the status command, so the log also proves
        // the status was read again rather than reused.
        QTRY_VERIFY(readText(log).contains("status"));
    }

    void failedActionShowsLastStderrLine()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString neon = fakeNeonMode(
            dir, R"({"enabled":false,"theme":"matte-black","boot":"partial","plymouth":"default"})",
            "warning: the dialog was dismissed\nneon-mode: login and boot were left alone\n", 1);
        QVERIFY(!neon.isEmpty());
        Backend backend(neon, dir.filePath("omarchy"));

        backend.setNeonMode(true);
        QTRY_VERIFY(!backend.busy());
        QCOMPARE(backend.errorMessage(), QString("neon-mode: login and boot were left alone"));

        QTRY_VERIFY(backend.statusLoaded());
        QCOMPARE(backend.boot(), QString("partial"));
        QVERIFY(!backend.enabled());
    }

    void desktopOnlySwitchPassesUserOnly()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString neon = fakeNeonMode(
            dir, R"({"enabled":true,"theme":"neon-hud","boot":"none","plymouth":"default"})");
        QVERIFY(!neon.isEmpty());
        const QString log = dir.filePath("neon.log");
        Backend backend(neon, dir.filePath("omarchy"));

        backend.setDesktopOnly(true);
        QTRY_VERIFY(!backend.busy());
        QTRY_VERIFY(backend.statusLoaded());
        QVERIFY(readText(log).contains("on --user-only"));
    }

    void syncStatusWorksWithoutAWindow()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString neon = fakeNeonMode(
            dir, R"({"enabled":true,"theme":"neon-hud","boot":"pending-revert","plymouth":"neon-hud"})");
        QVERIFY(!neon.isEmpty());
        Backend backend(neon, dir.filePath("omarchy"));

        Backend::Status status;
        QString error;
        QVERIFY2(backend.readStatusSync(status, error), qPrintable(error));
        QVERIFY(status.valid);
        QVERIFY(status.enabled);
        QCOMPARE(status.theme, QString("neon-hud"));
        QCOMPARE(status.boot, QString("pending-revert"));
        QCOMPARE(status.plymouth, QString("neon-hud"));
    }

    void pluginListReadsAndSorts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString omarchy = fakeOmarchy(
            dir, R"([{"id":"sri.hud","name":"Neon HUD","kinds":["bar-widget"],"enabled":true,"firstParty":false},{"id":"omarchy.audio","name":"Audio","kinds":["bar-widget"],"enabled":false,"firstParty":true}])");
        QVERIFY(!omarchy.isEmpty());
        Backend backend(dir.filePath("neon-mode"), omarchy);

        backend.refreshPlugins();
        QTRY_VERIFY(backend.pluginsLoaded());
        QVERIFY(backend.pluginsError().isEmpty());
        QCOMPARE(backend.plugins().size(), 2);
        QCOMPARE(backend.plugins().at(0).toMap().value("id").toString(), QString("sri.hud"));
        QCOMPARE(backend.plugins().at(1).toMap().value("id").toString(), QString("omarchy.audio"));
        QVERIFY(backend.pluginsLoading() == false);
    }

    void pluginToggleRunsThenRefreshes()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString omarchy = fakeOmarchy(
            dir, R"([{"id":"sri.hud","name":"Neon HUD","kinds":["bar-widget"],"enabled":true,"firstParty":false}])");
        QVERIFY(!omarchy.isEmpty());
        const QString log = dir.filePath("omarchy.log");
        Backend backend(dir.filePath("neon-mode"), omarchy);

        backend.refreshPlugins();
        QTRY_VERIFY(backend.pluginsLoaded());

        backend.setPluginEnabled("sri.hud", false);
        QVERIFY(backend.pluginBusy());
        QCOMPARE(backend.pendingPluginId(), QString("sri.hud"));
        QTRY_VERIFY(!backend.pluginBusy());
        QVERIFY(backend.pendingPluginId().isEmpty());
        QTRY_VERIFY(readText(log).contains("plugin disable sri.hud"));
        // The toggle is followed by a fresh list, not by a local patch.
        QTRY_VERIFY(readText(log).count("plugin list --json") >= 2);
    }

    void pluginErrorIsVisibleNotSilent()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Backend backend(dir.filePath("neon-mode"), dir.filePath("missing-omarchy"));
        QVERIFY(!backend.omarchyAvailable());
        backend.refreshPlugins();
        QVERIFY(backend.pluginsLoaded());
        QVERIFY(!backend.pluginsError().isEmpty());
    }
};

QTEST_MAIN(SriTests)
#include "sri_tests.moc"
