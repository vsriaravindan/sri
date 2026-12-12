#include "backend.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

namespace {
constexpr int kStatusTimeoutMs = 15000;
constexpr int kPluginTimeoutMs = 30000;
constexpr int kPluginToggleTimeoutMs = 90000;
constexpr int kMaxText = 240;

QString defaultNeonModePath()
{
    return QDir::homePath() + QStringLiteral("/.config/omarchy/plugins/sri.hud/neon-mode");
}

QString defaultOmarchyPath()
{
    return QStandardPaths::findExecutable(QStringLiteral("omarchy"));
}
} // namespace

Backend::Backend(QObject *parent)
    : Backend(QString(), QString(), parent)
{
}

Backend::Backend(const QString &neonModePath, const QString &omarchyPath, QObject *parent)
    : QObject(parent),
      m_neonModePath(neonModePath.isEmpty() ? defaultNeonModePath() : neonModePath),
      m_omarchyPath(omarchyPath.isEmpty() ? defaultOmarchyPath() : omarchyPath)
{
    prepareProcess(m_statusProcess);
    prepareProcess(m_actionProcess);
    prepareProcess(m_pluginProcess);

    m_statusTimeout.setSingleShot(true);
    m_statusTimeout.setInterval(kStatusTimeoutMs);
    connect(&m_statusTimeout, &QTimer::timeout, this, [this] {
        if (m_statusProcess.state() == QProcess::NotRunning)
            return;
        // Killing the process makes it finish with a crash status; the flag
        // lets the handler report the timeout rather than the signal.
        m_statusTimedOut = true;
        m_statusProcess.kill();
    });
    connect(&m_statusProcess, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                finishStatus();
                Q_UNUSED(exitCode)
                Q_UNUSED(exitStatus)
            });
    connect(&m_statusProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_statusTimeout.stop();
        m_statusLoaded = false;
        m_statusError = tr("Could not run %1.").arg(m_neonModePath);
        emit statusChanged();
    });

    m_pluginTimeout.setSingleShot(true);
    connect(&m_pluginTimeout, &QTimer::timeout, this, [this] {
        if (m_pluginProcess.state() == QProcess::NotRunning)
            return;
        m_pluginTimedOut = true;
        m_pluginProcess.kill();
    });
    connect(&m_pluginProcess, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                finishPluginCommand(exitCode, exitStatus);
            });
    connect(&m_pluginProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_pluginTimeout.stop();
        const bool wasToggle = !m_pendingPluginId.isEmpty();
        m_pendingPluginId.clear();
        m_pluginTimedOut = false;
        const QString message = tr("Could not run %1.").arg(m_omarchyPath);
        if (wasToggle)
            setError(message);
        else
            m_pluginsError = message;
        m_pluginsLoaded = true;
        emit pluginsChanged();
    });

    connect(&m_actionProcess, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                finishNeonAction(exitCode, exitStatus);
            });
    connect(&m_actionProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_busyAction.clear();
        setError(tr("Could not run %1.").arg(m_neonModePath));
        emit busyChanged();
        refreshStatus();
    });

    updatePluginInstalled();
}

Backend::~Backend()
{
    for (QProcess *process : {&m_statusProcess, &m_actionProcess, &m_pluginProcess}) {
        if (process->state() == QProcess::NotRunning)
            continue;
        process->kill();
        process->waitForFinished(1000);
    }
}

void Backend::prepareProcess(QProcess &process)
{
    process.setProcessChannelMode(QProcess::SeparateChannels);
}

QString Backend::clamp(const QString &text, int limit)
{
    QString clean = text;
    // Control characters would break the single-line labels and make the
    // output impossible to read, so they become spaces. simplified() trims
    // the ends and collapses runs of whitespace, including newlines.
    clean.replace(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f]")), QStringLiteral(" "));
    clean = clean.simplified();
    if (limit > 0 && clean.size() > limit)
        clean.truncate(limit);
    return clean.trimmed();
}

QString Backend::lastErrorLine(const QByteArray &stderrText)
{
    const QStringList lines = QString::fromUtf8(stderrText).split(QLatin1Char('\n'));
    for (auto line = lines.crbegin(); line != lines.crend(); ++line) {
        const QString cleaned = clamp(*line);
        if (!cleaned.isEmpty())
            return cleaned;
    }
    return {};
}

Backend::Status Backend::parseStatus(const QByteArray &json, QString *error)
{
    Status status;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error)
            *error = tr("The neon-mode status was not valid JSON.");
        return status;
    }

    const QJsonObject object = document.object();
    if (!object.contains(QStringLiteral("enabled")) && !object.contains(QStringLiteral("theme"))
        && !object.contains(QStringLiteral("boot")) && !object.contains(QStringLiteral("plymouth"))) {
        if (error)
            *error = tr("The neon-mode status JSON had no known fields.");
        return status;
    }

    status.enabled = object.value(QStringLiteral("enabled")).toBool(false);
    status.theme = clamp(object.value(QStringLiteral("theme")).toString(), 160);
    status.plymouth = clamp(object.value(QStringLiteral("plymouth")).toString(), 160);
    status.boot = clamp(object.value(QStringLiteral("boot")).toString(), 40).toLower();
    if (status.boot.isEmpty())
        status.boot = QStringLiteral("none");
    status.valid = true;
    return status;
}

QVariantList Backend::parsePlugins(const QByteArray &json, QString *error)
{
    QVariantList plugins;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        if (error)
            *error = tr("The plugin list was not a JSON array.");
        return plugins;
    }

    for (const QJsonValue &value : document.array()) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        const QString id = clamp(object.value(QStringLiteral("id")).toString(), 160);
        if (id.isEmpty())
            continue;

        QString name = clamp(object.value(QStringLiteral("name")).toString(), 160);
        if (name.isEmpty())
            name = id;

        QVariantList kinds;
        const QJsonArray kindArray = object.value(QStringLiteral("kinds")).toArray();
        for (const QJsonValue &kind : kindArray) {
            const QString cleaned = clamp(kind.toString(), 40);
            if (!cleaned.isEmpty())
                kinds.append(cleaned);
        }

        const bool enabled = object.value(QStringLiteral("enabled")).toBool(false);
        const bool firstParty = object.value(QStringLiteral("firstParty")).toBool(false);

        QVariantMap plugin;
        plugin.insert(QStringLiteral("id"), id);
        plugin.insert(QStringLiteral("name"), name);
        plugin.insert(QStringLiteral("enabled"), enabled);
        plugin.insert(QStringLiteral("state"), enabled ? QStringLiteral("enabled") : QStringLiteral("disabled"));
        plugin.insert(QStringLiteral("source"), firstParty ? QStringLiteral("first-party")
                                                           : QStringLiteral("third-party"));
        plugin.insert(QStringLiteral("kinds"), kinds);
        plugin.insert(QStringLiteral("canDisable"), object.value(QStringLiteral("canDisable")).toBool(true));
        plugins.append(plugin);
    }

    sortPlugins(plugins);
    return plugins;
}

void Backend::sortPlugins(QVariantList &plugins)
{
    std::stable_sort(plugins.begin(), plugins.end(), [](const QVariant &left, const QVariant &right) {
        const QVariantMap a = left.toMap();
        const QVariantMap b = right.toMap();
        const bool aEnabled = a.value(QStringLiteral("enabled")).toBool();
        const bool bEnabled = b.value(QStringLiteral("enabled")).toBool();
        if (aEnabled != bEnabled)
            return aEnabled;
        const int byName = QString::compare(a.value(QStringLiteral("name")).toString(),
                                            b.value(QStringLiteral("name")).toString(),
                                            Qt::CaseInsensitive);
        if (byName != 0)
            return byName < 0;
        return a.value(QStringLiteral("id")).toString() < b.value(QStringLiteral("id")).toString();
    });
}

QStringList Backend::neonArguments(NeonAction action, bool userOnly)
{
    QStringList arguments;
    switch (action) {
    case NeonAction::On:
        arguments << QStringLiteral("on");
        break;
    case NeonAction::Off:
        arguments << QStringLiteral("off");
        break;
    case NeonAction::Status:
        arguments << QStringLiteral("status");
        break;
    }
    if (userOnly && action != NeonAction::Status)
        arguments << QStringLiteral("--user-only");
    return arguments;
}

QStringList Backend::pluginListArguments()
{
    return {QStringLiteral("plugin"), QStringLiteral("list"), QStringLiteral("--json")};
}

QStringList Backend::pluginToggleArguments(const QString &id, bool enable)
{
    // The id stays its own argument: no shell is involved, so a plugin id can
    // never be parsed as part of a command line.
    return {QStringLiteral("plugin"), enable ? QStringLiteral("enable") : QStringLiteral("disable"), id};
}

bool Backend::readStatusSync(Status &status, QString &error)
{
    updatePluginInstalled();
    if (!m_pluginInstalled) {
        error = tr("Plugin not installed.");
        return false;
    }

    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(m_neonModePath, neonArguments(NeonAction::Status));
    if (!process.waitForStarted(5000)) {
        error = tr("Could not run %1.").arg(m_neonModePath);
        return false;
    }
    if (!process.waitForFinished(kStatusTimeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        error = tr("neon-mode status timed out.");
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        error = lastErrorLine(process.readAllStandardError());
        if (error.isEmpty())
            error = tr("neon-mode status exited with code %1.").arg(process.exitCode());
        return false;
    }

    QString parseError;
    status = parseStatus(process.readAllStandardOutput(), &parseError);
    if (!status.valid) {
        error = parseError;
        return false;
    }
    return true;
}

void Backend::refresh()
{
    refreshStatus();
    refreshPlugins();
}

void Backend::refreshStatus()
{
    updatePluginInstalled();

    if (!m_pluginInstalled) {
        m_statusTimeout.stop();
        m_status = Status();
        m_statusLoaded = false;
        m_statusError.clear();
        emit statusChanged();
        return;
    }

    if (m_statusProcess.state() != QProcess::NotRunning) {
        // A status command is already in flight; run one more once it lands so
        // the refresh the user asked for is never dropped.
        m_statusAgain = true;
        return;
    }

    m_statusAgain = false;
    m_statusTimedOut = false;
    m_statusError.clear();
    m_statusProcess.start(m_neonModePath, neonArguments(NeonAction::Status));
    m_statusTimeout.start();
    emit statusChanged();
}

void Backend::finishStatus()
{
    m_statusTimeout.stop();
    const QByteArray output = m_statusProcess.readAllStandardOutput();
    const QByteArray errorOutput = m_statusProcess.readAllStandardError();

    if (m_statusTimedOut) {
        m_statusError = tr("neon-mode status timed out.");
    } else if (m_statusProcess.exitStatus() != QProcess::NormalExit || m_statusProcess.exitCode() != 0) {
        m_statusError = lastErrorLine(errorOutput);
        if (m_statusError.isEmpty())
            m_statusError = tr("neon-mode status exited with code %1.").arg(m_statusProcess.exitCode());
    } else {
        QString parseError;
        const Status parsed = parseStatus(output, &parseError);
        if (parsed.valid) {
            m_status = parsed;
            m_statusLoaded = true;
            m_statusError.clear();
        } else {
            m_statusError = parseError;
        }
    }

    m_statusTimedOut = false;
    updatePluginInstalled();
    emit statusChanged();

    if (m_statusAgain) {
        m_statusAgain = false;
        refreshStatus();
    }
}

void Backend::refreshPlugins()
{
    if (m_pluginProcess.state() != QProcess::NotRunning)
        return;

    if (!omarchyAvailable()) {
        m_pluginsLoaded = true;
        m_pluginsError = tr("The omarchy command was not found.");
        emit pluginsChanged();
        return;
    }

    m_pluginTimedOut = false;
    m_pluginsError.clear();
    m_pendingPluginId.clear();
    m_pluginProcess.start(m_omarchyPath, pluginListArguments());
    m_pluginTimeout.start(kPluginTimeoutMs);
    emit pluginsChanged();
}

void Backend::finishPluginCommand(int exitCode, QProcess::ExitStatus exitStatus)
{
    m_pluginTimeout.stop();
    const bool wasToggle = !m_pendingPluginId.isEmpty();
    const QByteArray output = m_pluginProcess.readAllStandardOutput();
    const QByteArray errorOutput = m_pluginProcess.readAllStandardError();

    QString failure;
    if (m_pluginTimedOut)
        failure = tr("The omarchy plugin command timed out.");
    else if (exitStatus != QProcess::NormalExit || exitCode != 0)
        failure = actionErrorMessage(m_omarchyPath, exitCode, errorOutput);

    if (wasToggle) {
        if (!failure.isEmpty())
            setError(failure);
    } else if (!failure.isEmpty()) {
        m_pluginsError = failure;
        m_pluginsLoaded = true;
    } else {
        QString parseError;
        const QVariantList parsed = parsePlugins(output, &parseError);
        if (parseError.isEmpty()) {
            m_plugins = parsed;
            m_pluginsLoaded = true;
            m_pluginsError.clear();
        } else {
            m_pluginsError = parseError;
            m_pluginsLoaded = true;
        }
    }

    m_pendingPluginId.clear();
    m_pluginTimedOut = false;
    emit pluginsChanged();

    if (wasToggle)
        refreshPlugins();
}

void Backend::setNeonMode(bool enabled)
{
    startNeon(enabled ? NeonAction::On : NeonAction::Off, false, enabled ? QStringLiteral("on")
                                                                        : QStringLiteral("off"));
}

void Backend::setDesktopOnly(bool enabled)
{
    startNeon(enabled ? NeonAction::On : NeonAction::Off, true,
              enabled ? QStringLiteral("desktop-on") : QStringLiteral("desktop-off"));
}

void Backend::republish()
{
    startNeon(NeonAction::On, false, QStringLiteral("republish"));
}

void Backend::startNeon(NeonAction action, bool userOnly, const QString &busyLabel)
{
    updatePluginInstalled();
    if (!m_pluginInstalled) {
        setError(tr("Plugin not installed: %1").arg(m_neonModePath));
        return;
    }
    if (busy())
        return;

    setError(QString());
    m_busyAction = busyLabel;
    emit busyChanged();
    m_actionProcess.start(m_neonModePath, neonArguments(action, userOnly));
}

void Backend::finishNeonAction(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray errorOutput = m_actionProcess.readAllStandardError();
    m_busyAction.clear();

    if (exitStatus != QProcess::NormalExit || exitCode != 0)
        setError(actionErrorMessage(m_neonModePath, exitCode, errorOutput));

    emit busyChanged();
    // The command may have changed the theme, the snapshot, or the boot
    // layers; always read the status again once it exits.
    refreshStatus();
}

QString Backend::actionErrorMessage(const QString &program, int exitCode, const QByteArray &stderrText) const
{
    QString message = lastErrorLine(stderrText);
    if (message.isEmpty())
        message = tr("%1 exited with code %2.").arg(QFileInfo(program).fileName()).arg(exitCode);
    return message;
}

void Backend::setPluginEnabled(const QString &id, bool enabled)
{
    const QString pluginId = clamp(id, 160);
    if (pluginId.isEmpty())
        return;
    if (m_pluginProcess.state() != QProcess::NotRunning)
        return;
    if (!omarchyAvailable()) {
        setError(tr("The omarchy command was not found."));
        return;
    }

    setError(QString());
    m_pendingPluginId = pluginId;
    m_pluginTimedOut = false;
    m_pluginProcess.start(m_omarchyPath, pluginToggleArguments(pluginId, enabled));
    m_pluginTimeout.start(kPluginToggleTimeoutMs);
    emit pluginsChanged();
}

void Backend::dismissError()
{
    setError(QString());
}

void Backend::updatePluginInstalled()
{
    const bool installed = QFileInfo(m_neonModePath).isExecutable();
    if (installed == m_pluginInstalled)
        return;
    m_pluginInstalled = installed;
    emit pluginInstalledChanged();
}

void Backend::setError(const QString &message)
{
    const QString clean = clamp(message, 400);
    if (clean == m_errorMessage)
        return;
    m_errorMessage = clean;
    emit errorMessageChanged();
}
