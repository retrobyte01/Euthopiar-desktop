#include "pluginengine.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

constexpr const char *kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";

bool writeFileAtomic(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    if (file.write(data) != data.size())
        return false;
    return file.commit();
}

} // namespace

PluginEngine::PluginEngine(const QString &pluginsDir, QObject *parent)
    : QObject(parent)
    , m_pluginsDir(pluginsDir) {
    QDir().mkpath(m_pluginsDir);
    m_runnerPath = ensureRunnerScript();
    loadRegistry();
}

PluginEngine::~PluginEngine() {
    cancelResolution();
}

QString PluginEngine::findNodeExecutable() {
    QString exe = QStandardPaths::findExecutable("node");
    if (!exe.isEmpty())
        return exe;
#ifdef Q_OS_WIN
    const QStringList candidates{
        qEnvironmentVariable("ProgramFiles") + "/nodejs/node.exe",
        qEnvironmentVariable("ProgramFiles(x86)") + "/nodejs/node.exe",
        qEnvironmentVariable("LocalAppData") + "/Programs/nodejs/node.exe"
    };
    for (const QString &path : candidates) {
        if (!path.startsWith('/') && QFileInfo::exists(path))
            return path;
    }
#endif
    return {};
}

QString PluginEngine::repoHash(const QString &repoUrl) {
    if (repoUrl.trimmed().isEmpty() || repoUrl.compare("local", Qt::CaseInsensitive) == 0)
        return "local";
    const QByteArray hash = QCryptographicHash::hash(repoUrl.trimmed().toUtf8(), QCryptographicHash::Sha256);
    return "repo_" + QString::fromLatin1(hash.toHex().left(12));
}

QString PluginEngine::ensureRunnerScript() const {
    const QString target = m_pluginsDir + "/plugin_runner.mjs";
    QFile res(":/plugin_runner.mjs");
    if (res.open(QIODevice::ReadOnly))
        writeFileAtomic(target, res.readAll());
    return target;
}

void PluginEngine::loadRegistry() {
    m_plugins.clear();
    m_repos.clear();

    if (QFile f(m_pluginsDir + "/registry.json"); f.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue &rv : root.value("repositories").toArray())
            m_repos << rv.toString();
        for (const QJsonValue &pv : root.value("plugins").toArray()) {
            const QVariantMap pm = pv.toObject().toVariantMap();
            if (QFileInfo::exists(pm.value("scriptPath").toString()))
                m_plugins.append(pm);
        }
    }
}

void PluginEngine::saveRegistry() const {
    QJsonObject root;
    QJsonArray repos;
    for (const QString &r : m_repos)
        repos.append(r);
    root["repositories"] = repos;

    QJsonArray plugins;
    for (const QVariant &v : m_plugins)
        plugins.append(QJsonObject::fromVariantMap(v.toMap()));
    root["plugins"] = plugins;

    writeFileAtomic(m_pluginsDir + "/registry.json", QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool PluginEngine::supportsType(const QVariantMap &plugin, const QString &mediaType) {
    const QVariantList types = plugin.value("supportedTypes").toList();
    if (types.isEmpty())
        return true;
    const QString norm = mediaType.trimmed().toLower();
    for (const QVariant &tv : types) {
        const QString t = tv.toString().trimmed().toLower();
        if (t == norm || t == "all")
            return true;
        if (norm == "anime" && (t == "tv" || t == "movie"))
            return true;
    }
    return false;
}

void PluginEngine::syncRepository(const QString &manifestUrl) {
    const QString urlStr = manifestUrl.trimmed();
    if (urlStr.isEmpty())
        return;

    m_syncing = true;
    m_syncInstalled = 0;
    emit syncingChanged();

    QNetworkRequest req{QUrl(urlStr)};
    req.setRawHeader("User-Agent", kUserAgent);
    req.setRawHeader("Cache-Control", "no-cache");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);

    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, urlStr] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_syncing = false;
            emit syncingChanged();
            emit syncFinished(0, tr("Failed to fetch manifest: %1").arg(reply->errorString()));
            return;
        }

        const QJsonObject manifest = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonArray scrapers = manifest.value("scrapers").toArray();
        if (scrapers.isEmpty()) {
            m_syncing = false;
            emit syncingChanged();
            emit syncFinished(0, tr("Manifest contained no streaming plugins."));
            return;
        }

        if (!m_repos.contains(urlStr))
            m_repos.append(urlStr);

        const QString rId = repoHash(urlStr);
        const QString repoDir = m_pluginsDir + "/" + rId;
        QDir().mkpath(repoDir);
        const QString baseUrl = urlStr.left(urlStr.lastIndexOf('/') + 1);

        m_syncTotal = scrapers.size();
        m_syncPending = m_syncTotal;
        for (const QJsonValue &sv : scrapers) {
            const QJsonObject so = sv.toObject();
            const QString rawId = so.value("id").toString().trimmed();
            const QString filename = so.value("filename").toString().trimmed();
            if (rawId.isEmpty() || filename.isEmpty()) {
                --m_syncPending;
                continue;
            }
            const QString scriptUrl = filename.startsWith("http") ? filename : baseUrl + filename;
            QNetworkRequest sreq{QUrl(scriptUrl)};
            sreq.setRawHeader("User-Agent", kUserAgent);
            sreq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
            sreq.setTransferTimeout(15000);

            QNetworkReply *sr = m_net.get(sreq);
            connect(sr, &QNetworkReply::finished, this, [this, sr, so, rawId, rId, repoDir, urlStr] {
                sr->deleteLater();
                if (sr->error() == QNetworkReply::NoError) {
                    const QByteArray code = sr->readAll();
                    if (code.contains("getStreams")) {
                        const QString localPath = repoDir + "/" + rawId + ".js";
                        if (writeFileAtomic(localPath, code)) {
                            const QString namespacedId = rId + ":" + rawId;
                            bool keptEnabled = so.value("enabled").toBool(true);
                            int existingIdx = -1;
                            for (int i = 0; i < m_plugins.size(); ++i) {
                                if (m_plugins[i].toMap().value("id").toString() == namespacedId) {
                                    existingIdx = i;
                                    const QVariant enVal = m_plugins[i].toMap().value("enabled");
                                    keptEnabled = enVal.isValid() ? enVal.toBool() : true;
                                    break;
                                }
                            }
                            QVariantList types;
                            for (const QJsonValue &tv : so.value("supportedTypes").toArray())
                                types.append(tv.toString());
                            QVariantList formats;
                            for (const QJsonValue &fv : so.value("formats").toArray())
                                formats.append(fv.toString());

                            QVariantMap entry{
                                {"id", namespacedId},
                                {"rawId", rawId},
                                {"repoId", rId},
                                {"repositoryUrl", urlStr},
                                {"name", so.value("name").toString(rawId)},
                                {"description", so.value("description").toString()},
                                {"version", so.value("version").toString("1.0.0")},
                                {"supportedTypes", types},
                                {"formats", formats},
                                {"enabled", keptEnabled},
                                {"scriptPath", localPath}
                            };
                            if (existingIdx >= 0)
                                m_plugins[existingIdx] = entry;
                            else
                                m_plugins.append(entry);
                            ++m_syncInstalled;
                        }
                    }
                }

                if (--m_syncPending <= 0) {
                    saveRegistry();
                    m_syncing = false;
                    emit pluginsChanged();
                    emit syncingChanged();
                    emit syncFinished(m_syncInstalled,
                                      tr("Synced %1 of %2 plugins.").arg(m_syncInstalled).arg(m_syncTotal));
                }
            });
        }

        if (m_syncPending <= 0) {
            saveRegistry();
            m_syncing = false;
            emit pluginsChanged();
            emit syncingChanged();
            emit syncFinished(0, tr("No valid plugins found."));
        }
    });
}

void PluginEngine::removeRepository(const QString &manifestUrl) {
    const QString rId = repoHash(manifestUrl);
    m_repos.removeAll(manifestUrl);
    for (int i = m_plugins.size() - 1; i >= 0; --i) {
        if (m_plugins[i].toMap().value("repoId").toString() == rId)
            m_plugins.removeAt(i);
    }
    QDir(m_pluginsDir + "/" + rId).removeRecursively();
    saveRegistry();
    emit pluginsChanged();
}

void PluginEngine::togglePlugin(const QString &pluginId, bool enabled) {
    for (int i = 0; i < m_plugins.size(); ++i) {
        QVariantMap pm = m_plugins[i].toMap();
        if (pm.value("id").toString() == pluginId) {
            pm["enabled"] = enabled;
            m_plugins[i] = pm;
            saveRegistry();
            emit pluginsChanged();
            return;
        }
    }
}

bool PluginEngine::removePlugin(const QString &pluginId) {
    for (int i = 0; i < m_plugins.size(); ++i) {
        const QVariantMap pm = m_plugins[i].toMap();
        if (pm.value("id").toString() == pluginId) {
            const QString path = pm.value("scriptPath").toString();
            if (!path.isEmpty())
                QFile::remove(path);
            m_plugins.removeAt(i);
            saveRegistry();
            emit pluginsChanged();
            return true;
        }
    }
    return false;
}

bool PluginEngine::installLocalScript(const QString &filePath) {
    QFileInfo info(filePath);
    if (!info.exists() || !info.isFile())
        return false;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray code = f.readAll();
    if (!code.contains("getStreams"))
        return false;

    const QString rawId = info.completeBaseName().toLower().replace(' ', '_');
    const QString localDir = m_pluginsDir + "/local";
    const QString dest = localDir + "/" + rawId + ".js";
    if (!writeFileAtomic(dest, code))
        return false;

    const QString id = "local:" + rawId;
    QVariantMap entry{
        {"id", id},
        {"rawId", rawId},
        {"repoId", "local"},
        {"repositoryUrl", "local"},
        {"name", info.completeBaseName()},
        {"description", tr("Locally imported plugin")},
        {"version", "local"},
        {"supportedTypes", QVariantList{"movie", "tv", "anime"}},
        {"formats", QVariantList{"m3u8", "mp4", "mkv"}},
        {"enabled", true},
        {"scriptPath", dest}
    };

    bool updated = false;
    for (int i = 0; i < m_plugins.size(); ++i) {
        if (m_plugins[i].toMap().value("id").toString() == id) {
            m_plugins[i] = entry;
            updated = true;
            break;
        }
    }
    if (!updated)
        m_plugins.append(entry);
    saveRegistry();
    emit pluginsChanged();
    return true;
}

void PluginEngine::cancelResolution() {
    if (m_activeProcs.isEmpty())
        return;
    const auto procs = m_activeProcs;
    m_activeProcs.clear();
    for (QProcess *p : procs) {
        p->disconnect(this);
        if (p->state() != QProcess::NotRunning) {
            p->kill();
            p->waitForFinished(500);
        }
        p->deleteLater();
    }
    emit resolvingChanged();
}

void PluginEngine::resolveStreams(const QVariantMap &mediaArgs) {
    cancelResolution();
    m_runnerPath = ensureRunnerScript();
    m_totalStreams = 0;

    const QString nodeExe = findNodeExecutable();
    if (nodeExe.isEmpty()) {
        emit resolutionFinished(0);
        return;
    }

    const QString rawType = mediaArgs.value("mediaType").toString();
    const QString mediaType = rawType.isEmpty() ? QStringLiteral("movie") : rawType;
    QList<QVariantMap> targets;
    for (const QVariant &v : m_plugins) {
        const QVariantMap pm = v.toMap();
        if (!pm.value("enabled").toBool())
            continue;
        if (!supportsType(pm, mediaType))
            continue;
        if (!QFileInfo::exists(pm.value("scriptPath").toString()))
            continue;
        targets.append(pm);
    }

    if (targets.isEmpty()) {
        emit resolutionFinished(0);
        return;
    }

    for (const QVariantMap &plugin : targets) {
        QVariantMap args = mediaArgs;
        args["scraperId"] = plugin.value("rawId").toString();
        args["timeoutMs"] = 18000;
        const QString argsJson = QString::fromUtf8(
            QJsonDocument(QJsonObject::fromVariantMap(args)).toJson(QJsonDocument::Compact));

        auto *proc = new QProcess(this);
        m_activeProcs.append(proc);

        connect(proc, &QProcess::finished, this, [this, proc, plugin](int, QProcess::ExitStatus) {
            m_activeProcs.removeAll(proc);
            const QByteArray out = proc->readAllStandardOutput().trimmed();
            const QString providerId = plugin.value("rawId").toString();
            proc->deleteLater();

            QVariantList streams;
            if (!out.isEmpty()) {
                // Take the final JSON line in case anything slipped to stdout.
                const QList<QByteArray> lines = out.split('\n');
                const QJsonObject obj = QJsonDocument::fromJson(lines.last()).object();
                for (const QJsonValue &sv : obj.value("streams").toArray())
                    streams.append(sv.toObject().toVariantMap());
            }
            if (!streams.isEmpty()) {
                m_totalStreams += streams.size();
                emit streamsBatchReady(providerId, streams);
            }
            emit resolvingChanged();
            if (m_activeProcs.isEmpty())
                emit resolutionFinished(m_totalStreams);
        });

        connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
            if (!m_activeProcs.contains(proc))
                return;
            m_activeProcs.removeAll(proc);
            proc->deleteLater();
            emit resolvingChanged();
            if (m_activeProcs.isEmpty())
                emit resolutionFinished(m_totalStreams);
        });

        proc->start(nodeExe, {m_runnerPath, plugin.value("scriptPath").toString(), argsJson});
    }
    emit resolvingChanged();
}
