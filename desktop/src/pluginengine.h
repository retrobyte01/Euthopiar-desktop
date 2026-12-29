#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// Manages Euthopiar/Nuvio QuickJS-compatible JavaScript streaming plugins and
// executes them in parallel via the bundled plugin_runner.mjs host script.
class PluginEngine : public QObject {
    Q_OBJECT

public:
    explicit PluginEngine(const QString &pluginsDir, QObject *parent = nullptr);
    ~PluginEngine() override;

    QVariantList installedPlugins() const { return m_plugins; }
    QStringList repositories() const { return m_repos; }
    bool isSyncing() const { return m_syncing; }
    bool isResolving() const { return !m_activeProcs.isEmpty(); }
    int pendingPlugins() const { return m_activeProcs.size(); }

    static QString findNodeExecutable();
    void syncRepository(const QString &manifestUrl);
    void removeRepository(const QString &manifestUrl);
    void togglePlugin(const QString &pluginId, bool enabled);
    bool removePlugin(const QString &pluginId);
    bool installLocalScript(const QString &filePath);

    void resolveStreams(const QVariantMap &mediaArgs);
    void cancelResolution();

signals:
    void pluginsChanged();
    void syncingChanged();
    void syncFinished(int installedCount, const QString &message);
    void resolvingChanged();
    void streamsBatchReady(const QString &providerId, const QVariantList &streams);
    void resolutionFinished(int totalStreams);

private:
    static QString repoHash(const QString &repoUrl);
    static bool supportsType(const QVariantMap &plugin, const QString &mediaType);

    void loadRegistry();
    void saveRegistry() const;
    QString ensureRunnerScript() const;

    QString m_pluginsDir;
    QString m_runnerPath;
    QNetworkAccessManager m_net;
    QVariantList m_plugins;
    QStringList m_repos;
    bool m_syncing = false;
    int m_syncPending = 0;
    int m_syncInstalled = 0;
    int m_syncTotal = 0;
    int m_totalStreams = 0;
    QList<QProcess *> m_activeProcs;
};
