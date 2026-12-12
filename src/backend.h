#pragma once

#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QVariantList>
#include <QTimer>

// The control panel's state: it reads the neon-mode CLI and the Omarchy shell
// plugin list, and runs their commands without blocking the window. Commands
// are started as argument lists (never through a shell), and every string that
// comes back from a command is clamped and shown as plain text.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool pluginInstalled READ pluginInstalled NOTIFY pluginInstalledChanged)
    Q_PROPERTY(QString pluginPath READ pluginPath CONSTANT)
    Q_PROPERTY(bool omarchyAvailable READ omarchyAvailable NOTIFY pluginsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyAction READ busyAction NOTIFY busyChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY statusChanged)
    Q_PROPERTY(QString theme READ theme NOTIFY statusChanged)
    Q_PROPERTY(QString boot READ boot NOTIFY statusChanged)
    Q_PROPERTY(QString plymouth READ plymouth NOTIFY statusChanged)
    Q_PROPERTY(bool statusLoaded READ statusLoaded NOTIFY statusChanged)
    Q_PROPERTY(bool statusLoading READ statusLoading NOTIFY statusChanged)
    Q_PROPERTY(QString statusError READ statusError NOTIFY statusChanged)
    Q_PROPERTY(QVariantList plugins READ plugins NOTIFY pluginsChanged)
    Q_PROPERTY(bool pluginsLoaded READ pluginsLoaded NOTIFY pluginsChanged)
    Q_PROPERTY(bool pluginsLoading READ pluginsLoading NOTIFY pluginsChanged)
    Q_PROPERTY(QString pluginsError READ pluginsError NOTIFY pluginsChanged)
    Q_PROPERTY(bool pluginBusy READ pluginBusy NOTIFY pluginsChanged)
    Q_PROPERTY(QString pendingPluginId READ pendingPluginId NOTIFY pluginsChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    enum class NeonAction { On, Off, Status };

    struct Status {
        bool enabled = false;
        QString theme;
        QString boot = QStringLiteral("none");
        QString plymouth;
        bool valid = false;
    };

    explicit Backend(QObject *parent = nullptr);
    Backend(const QString &neonModePath, const QString &omarchyPath, QObject *parent = nullptr);
    ~Backend() override;

    bool pluginInstalled() const { return m_pluginInstalled; }
    QString pluginPath() const { return m_neonModePath; }
    bool omarchyAvailable() const
    {
        return !m_omarchyPath.isEmpty() && QFileInfo(m_omarchyPath).isExecutable();
    }
    bool busy() const { return !m_busyAction.isEmpty(); }
    QString busyAction() const { return m_busyAction; }
    bool enabled() const { return m_status.enabled; }
    QString theme() const { return m_status.theme; }
    QString boot() const { return m_status.boot; }
    QString plymouth() const { return m_status.plymouth; }
    bool statusLoaded() const { return m_statusLoaded; }
    bool statusLoading() const { return m_statusProcess.state() != QProcess::NotRunning; }
    QString statusError() const { return m_statusError; }
    QVariantList plugins() const { return m_plugins; }
    bool pluginsLoaded() const { return m_pluginsLoaded; }
    bool pluginsLoading() const { return m_pluginProcess.state() != QProcess::NotRunning && m_pendingPluginId.isEmpty(); }
    QString pluginsError() const { return m_pluginsError; }
    bool pluginBusy() const { return m_pluginProcess.state() != QProcess::NotRunning; }
    QString pendingPluginId() const { return m_pendingPluginId; }
    QString errorMessage() const { return m_errorMessage; }

    static QString clamp(const QString &text, int limit = 240);
    static QString lastErrorLine(const QByteArray &stderrText);
    static Status parseStatus(const QByteArray &json, QString *error = nullptr);
    static QVariantList parsePlugins(const QByteArray &json, QString *error = nullptr);
    static void sortPlugins(QVariantList &plugins);
    static QStringList neonArguments(NeonAction action, bool userOnly = false);
    static QStringList pluginListArguments();
    static QStringList pluginToggleArguments(const QString &id, bool enable);

    // Used by `sri status`, which must work without a window.
    bool readStatusSync(Status &status, QString &error);

public slots:
    void refresh();
    void refreshStatus();
    void refreshPlugins();
    void setNeonMode(bool enabled);
    void setDesktopOnly(bool enabled);
    void republish();
    void setPluginEnabled(const QString &id, bool enabled);
    void dismissError();

signals:
    void pluginInstalledChanged();
    void busyChanged();
    void statusChanged();
    void pluginsChanged();
    void errorMessageChanged();

private:
    void prepareProcess(QProcess &process);
    void startNeon(NeonAction action, bool userOnly, const QString &busyLabel);
    void finishStatus();
    void finishNeonAction(int exitCode, QProcess::ExitStatus exitStatus);
    void finishPluginCommand(int exitCode, QProcess::ExitStatus exitStatus);
    void updatePluginInstalled();
    void setError(const QString &message);
    QString actionErrorMessage(const QString &program, int exitCode, const QByteArray &stderrText) const;

    QString m_neonModePath;
    QString m_omarchyPath;

    QProcess m_statusProcess;
    QProcess m_actionProcess;
    QProcess m_pluginProcess;
    QTimer m_statusTimeout;
    QTimer m_pluginTimeout;

    Status m_status;
    bool m_statusLoaded = false;
    bool m_statusTimedOut = false;
    bool m_statusAgain = false;
    QString m_statusError;

    QVariantList m_plugins;
    bool m_pluginsLoaded = false;
    bool m_pluginTimedOut = false;
    QString m_pluginsError;
    QString m_pendingPluginId;

    QString m_busyAction;
    bool m_pluginInstalled = false;
    QString m_errorMessage;
};
