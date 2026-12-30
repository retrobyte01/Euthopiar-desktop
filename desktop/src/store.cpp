#include "store.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

namespace {

constexpr const char *kDefaultRepoUrl =
    "https://raw.githubusercontent.com/TheARCreactorGUY/Plugins/main/manifest.json";

QString normalizeType(const QString &raw) {
    const QString t = raw.trimmed().toLower();
    if (t == "tv_series" || t == "series" || t == "show" || t == "tv")
        return "tv";
    if (t == "anime")
        return "anime";
    return "movie";
}

} // namespace

Store::Store(const QString &dataDir, QObject *parent)
    : QObject(parent)
    , m_dataDir(dataDir.isEmpty()
                    ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/euthopiar"
                    : dataDir) {
    QDir().mkpath(m_dataDir);
    QDir().mkpath(pluginsDir());
    loadAll();
}

QString Store::pluginsDir() const {
    return m_dataDir + "/plugins";
}

QString Store::itemKey(const QString &id, const QString &type) {
    return normalizeType(type) + ":" + id.trimmed();
}

QString Store::historyKey(const QString &id, const QString &type, int season, int episode) {
    const QString normType = normalizeType(type);
    if (normType == "movie")
        return normType + ":" + id.trimmed();
    return QString("%1:%2:s%3e%4").arg(normType, id.trimmed()).arg(season).arg(episode);
}

QJsonObject Store::sanitizeMediaItem(const QVariantMap &item) {
    QJsonObject obj;
    obj["id"] = item.value("id").toString().trimmed();
    obj["title"] = item.value("title").toString().trimmed();
    obj["type"] = normalizeType(item.value("type").toString());
    obj["year"] = item.value("year").toInt();
    obj["rating"] = item.value("rating").toString();
    obj["rtRating"] = item.value("rtRating").toString();
    obj["posterUrl"] = item.value("posterUrl").toString();
    obj["backdropUrl"] = item.value("backdropUrl").toString();
    obj["logoUrl"] = item.value("logoUrl").toString();
    obj["overview"] = item.value("overview").toString();
    obj["contentRating"] = item.value("contentRating").toString();
    obj["imdbId"] = item.value("imdbId").toString();
    obj["originalLanguage"] = item.value("originalLanguage").toString();
    return obj;
}

bool Store::saveJson(const QString &fileName, const QJsonValue &value) const {
    QDir().mkpath(m_dataDir);
    const QString path = m_dataDir + "/" + fileName;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QJsonDocument doc = value.isArray() ? QJsonDocument(value.toArray())
                                              : QJsonDocument(value.toObject());
    const QByteArray bytes = doc.toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size())
        return false;
    return file.commit();
}

QJsonValue Store::readJson(const QString &fileName) const {
    QFile file(m_dataDir + "/" + fileName);
    if (!file.open(QIODevice::ReadOnly))
        return QJsonValue();
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (doc.isArray())
        return doc.array();
    if (doc.isObject())
        return doc.object();
    return QJsonValue();
}

void Store::loadAll() {
    m_settings = {
        {"appearanceMode", "obsidian"},
        {"glassStyle", "liquid"},
        {"glassIntensity", 0.72},
        {"regionPreset", "global"},
        {"preferredQuality", "1080p"},
        {"hwdecEnabled", true},
        {"vlcExtraArgs", ""},
        {"tmdbApiKey", ""},
        {"subdlApiKey", ""},
        {"traktClientId", ""},
        {"simklClientId", ""},
        {"officialRepoUrl", QString::fromLatin1(kDefaultRepoUrl)}
    };
    if (const QJsonValue v = readJson("settings.json"); v.isObject()) {
        const QVariantMap saved = v.toObject().toVariantMap();
        for (auto it = saved.begin(); it != saved.end(); ++it)
            m_settings.insert(it.key(), it.value());
    }

    m_library.clear();
    if (const QJsonValue v = readJson("library.json"); v.isArray()) {
        for (const QJsonValue &entry : v.toArray()) {
            if (entry.isObject())
                m_library.append(entry.toObject().toVariantMap());
        }
    }

    m_history.clear();
    if (const QJsonValue v = readJson("history.json"); v.isArray()) {
        for (const QJsonValue &entry : v.toArray()) {
            if (entry.isObject())
                m_history.append(entry.toObject().toVariantMap());
        }
    }

    m_playlists.clear();
    if (const QJsonValue v = readJson("playlists.json"); v.isArray()) {
        for (const QJsonValue &entry : v.toArray()) {
            if (entry.isObject())
                m_playlists.append(entry.toObject().toVariantMap());
        }
    }
}

QVariant Store::setting(const QString &key, const QVariant &fallback) const {
    return m_settings.contains(key) ? m_settings.value(key) : fallback;
}

void Store::setSetting(const QString &key, const QVariant &value) {
    if (m_settings.value(key) == value)
        return;
    m_settings.insert(key, value);
    saveJson("settings.json", QJsonObject::fromVariantMap(m_settings));
    emit settingsChanged();
}

QVariantList Store::libraryItems(const QString &bucket) const {
    const QString b = bucket.trimmed().toLower();
    if (b.isEmpty() || b == "all")
        return m_library;
    QVariantList filtered;
    for (const QVariant &v : m_library) {
        const QVariantMap entry = v.toMap();
        if (entry.value(b).toBool())
            filtered.append(entry);
    }
    return filtered;
}

bool Store::isInBucket(const QString &id, const QString &type, const QString &bucket) const {
    const QString key = itemKey(id, type);
    const QString b = bucket.trimmed().toLower();
    for (const QVariant &v : m_library) {
        const QVariantMap entry = v.toMap();
        if (itemKey(entry.value("id").toString(), entry.value("type").toString()) == key)
            return entry.value(b).toBool();
    }
    return false;
}

void Store::toggleBucket(const QVariantMap &item, const QString &bucket) {
    const QString id = item.value("id").toString().trimmed();
    const QString type = normalizeType(item.value("type").toString());
    if (id.isEmpty())
        return;
    const QString b = bucket.trimmed().toLower();
    if (b != "watchlist" && b != "favorites" && b != "completed")
        return;

    const QString key = itemKey(id, type);
    int idx = -1;
    for (int i = 0; i < m_library.size(); ++i) {
        const QVariantMap e = m_library[i].toMap();
        if (itemKey(e.value("id").toString(), e.value("type").toString()) == key) {
            idx = i;
            break;
        }
    }

    QVariantMap entry = idx >= 0 ? m_library[idx].toMap() : sanitizeMediaItem(item).toVariantMap();
    const bool newState = !entry.value(b).toBool();
    entry[b] = newState;
    entry["updatedAt"] = QDateTime::currentSecsSinceEpoch();
    if (!entry.contains("addedAt"))
        entry["addedAt"] = entry["updatedAt"];

    // Refresh metadata fields if provided
    if (!item.value("title").toString().isEmpty()) {
        const QVariantMap fresh = sanitizeMediaItem(item).toVariantMap();
        for (auto it = fresh.begin(); it != fresh.end(); ++it) {
            if (!it.value().toString().isEmpty() || it.key() == "year")
                entry[it.key()] = it.value();
        }
    }

    const bool anyFlag = entry.value("watchlist").toBool()
                         || entry.value("favorites").toBool()
                         || entry.value("completed").toBool();

    if (idx >= 0) {
        if (anyFlag)
            m_library[idx] = entry;
        else
            m_library.removeAt(idx);
    } else if (anyFlag) {
        m_library.prepend(entry);
    }

    QJsonArray arr;
    for (const QVariant &v : m_library)
        arr.append(QJsonObject::fromVariantMap(v.toMap()));
    saveJson("library.json", arr);
    emit libraryChanged();
}

void Store::removeLibraryItem(const QString &id, const QString &type) {
    const QString key = itemKey(id, type);
    bool removed = false;
    for (int i = m_library.size() - 1; i >= 0; --i) {
        const QVariantMap e = m_library[i].toMap();
        if (itemKey(e.value("id").toString(), e.value("type").toString()) == key) {
            m_library.removeAt(i);
            removed = true;
        }
    }
    if (!removed)
        return;
    QJsonArray arr;
    for (const QVariant &v : m_library)
        arr.append(QJsonObject::fromVariantMap(v.toMap()));
    saveJson("library.json", arr);
    emit libraryChanged();
}

QVariantList Store::historyItems() const {
    return m_history;
}

QVariantList Store::continueWatchingItems() const {
    // Most recent entry per title that isn't completed yet (or shows latest episode).
    QVariantList out;
    QSet<QString> seen;
    for (const QVariant &v : m_history) {
        const QVariantMap e = v.toMap();
        const QString tk = itemKey(e.value("id").toString(), e.value("type").toString());
        if (seen.contains(tk))
            continue;
        seen.insert(tk);
        if (!e.value("completed").toBool()) {
            out.append(e);
        }
        if (out.size() >= 20)
            break;
    }
    return out;
}

QVariantMap Store::progressFor(const QString &id, const QString &type, int season, int episode) const {
    const QString key = historyKey(id, type, season, episode);
    for (const QVariant &v : m_history) {
        const QVariantMap e = v.toMap();
        if (historyKey(e.value("id").toString(), e.value("type").toString(),
                       e.value("season").toInt(), e.value("episode").toInt()) == key) {
            return e;
        }
    }
    return {};
}

void Store::recordProgress(const QVariantMap &item, int season, int episode,
                           double positionSec, double durationSec, bool completed) {
    const QString id = item.value("id").toString().trimmed();
    const QString type = normalizeType(item.value("type").toString());
    if (id.isEmpty())
        return;

    const bool isDone = completed || (durationSec > 60.0 && (positionSec / durationSec) >= 0.90);
    const QString key = historyKey(id, type, season, episode);
    QVariantMap entry = sanitizeMediaItem(item).toVariantMap();
    entry["season"] = season;
    entry["episode"] = episode;
    entry["positionSec"] = qMax(0.0, positionSec);
    entry["durationSec"] = qMax(0.0, durationSec);
    entry["progress"] = (durationSec > 0.0) ? qBound(0.0, positionSec / durationSec, 1.0) : (isDone ? 1.0 : 0.0);
    entry["completed"] = isDone;
    entry["updatedAt"] = QDateTime::currentSecsSinceEpoch();

    // Move updated entry to the front for recency ordering.
    for (int i = m_history.size() - 1; i >= 0; --i) {
        const QVariantMap e = m_history[i].toMap();
        if (historyKey(e.value("id").toString(), e.value("type").toString(),
                       e.value("season").toInt(), e.value("episode").toInt()) == key) {
            // Preserve existing poster/title if caller sent minimal payload.
            if (entry.value("title").toString().isEmpty())
                entry["title"] = e.value("title");
            if (entry.value("posterUrl").toString().isEmpty())
                entry["posterUrl"] = e.value("posterUrl");
            if (entry.value("backdropUrl").toString().isEmpty())
                entry["backdropUrl"] = e.value("backdropUrl");
            m_history.removeAt(i);
        }
    }
    m_history.prepend(entry);
    while (m_history.size() > 500)
        m_history.removeLast();

    QJsonArray arr;
    for (const QVariant &v : m_history)
        arr.append(QJsonObject::fromVariantMap(v.toMap()));
    saveJson("history.json", arr);
    emit historyChanged();
}

void Store::toggleEpisodeWatched(const QVariantMap &item, int season, int episode) {
    const QString id = item.value("id").toString().trimmed();
    const QString type = normalizeType(item.value("type").toString());
    const QVariantMap prev = progressFor(id, type, season, episode);
    const bool currentlyDone = prev.value("completed").toBool();
    recordProgress(item, season, episode, currentlyDone ? 0.0 : prev.value("durationSec").toDouble(),
                   prev.value("durationSec").toDouble(), !currentlyDone);
}

void Store::removeHistoryItem(const QString &id, const QString &type) {
    const QString tk = itemKey(id, type);
    bool removed = false;
    for (int i = m_history.size() - 1; i >= 0; --i) {
        const QVariantMap e = m_history[i].toMap();
        if (itemKey(e.value("id").toString(), e.value("type").toString()) == tk) {
            m_history.removeAt(i);
            removed = true;
        }
    }
    if (!removed)
        return;
    QJsonArray arr;
    for (const QVariant &v : m_history)
        arr.append(QJsonObject::fromVariantMap(v.toMap()));
    saveJson("history.json", arr);
    emit historyChanged();
}

QVariantList Store::playlists() const {
    return m_playlists;
}

QString Store::createPlaylist(const QString &name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return {};
    QVariantMap pl;
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    pl["id"] = id;
    pl["name"] = trimmed;
    pl["createdAt"] = QDateTime::currentSecsSinceEpoch();
    pl["items"] = QVariantList();
    m_playlists.append(pl);

    QJsonArray arr;
    for (const QVariant &v : m_playlists)
        arr.append(QJsonObject::fromVariantMap(v.toMap()));
    saveJson("playlists.json", arr);
    emit playlistsChanged();
    return id;
}

void Store::renamePlaylist(const QString &playlistId, const QString &newName) {
    const QString trimmed = newName.trimmed();
    if (trimmed.isEmpty())
        return;
    for (int i = 0; i < m_playlists.size(); ++i) {
        QVariantMap pl = m_playlists[i].toMap();
        if (pl.value("id").toString() == playlistId) {
            pl["name"] = trimmed;
            m_playlists[i] = pl;
            QJsonArray arr;
            for (const QVariant &v : m_playlists)
                arr.append(QJsonObject::fromVariantMap(v.toMap()));
            saveJson("playlists.json", arr);
            emit playlistsChanged();
            return;
        }
    }
}

void Store::deletePlaylist(const QString &playlistId) {
    for (int i = m_playlists.size() - 1; i >= 0; --i) {
        if (m_playlists[i].toMap().value("id").toString() == playlistId) {
            m_playlists.removeAt(i);
            QJsonArray arr;
            for (const QVariant &v : m_playlists)
                arr.append(QJsonObject::fromVariantMap(v.toMap()));
            saveJson("playlists.json", arr);
            emit playlistsChanged();
            return;
        }
    }
}

void Store::addToPlaylist(const QString &playlistId, const QVariantMap &item) {
    const QString id = item.value("id").toString().trimmed();
    const QString type = normalizeType(item.value("type").toString());
    if (id.isEmpty())
        return;
    const QString key = itemKey(id, type);
    for (int i = 0; i < m_playlists.size(); ++i) {
        QVariantMap pl = m_playlists[i].toMap();
        if (pl.value("id").toString() != playlistId)
            continue;
        QVariantList items = pl.value("items").toList();
        for (const QVariant &existing : items) {
            const QVariantMap em = existing.toMap();
            if (itemKey(em.value("id").toString(), em.value("type").toString()) == key)
                return;
        }
        items.prepend(sanitizeMediaItem(item).toVariantMap());
        pl["items"] = items;
        m_playlists[i] = pl;
        QJsonArray arr;
        for (const QVariant &v : m_playlists)
            arr.append(QJsonObject::fromVariantMap(v.toMap()));
        saveJson("playlists.json", arr);
        emit playlistsChanged();
        return;
    }
}

void Store::removeFromPlaylist(const QString &playlistId, const QString &id, const QString &type) {
    const QString key = itemKey(id, type);
    for (int i = 0; i < m_playlists.size(); ++i) {
        QVariantMap pl = m_playlists[i].toMap();
        if (pl.value("id").toString() != playlistId)
            continue;
        QVariantList items = pl.value("items").toList();
        bool changed = false;
        for (int j = items.size() - 1; j >= 0; --j) {
            const QVariantMap em = items[j].toMap();
            if (itemKey(em.value("id").toString(), em.value("type").toString()) == key) {
                items.removeAt(j);
                changed = true;
            }
        }
        if (!changed)
            return;
        pl["items"] = items;
        m_playlists[i] = pl;
        QJsonArray arr;
        for (const QVariant &v : m_playlists)
            arr.append(QJsonObject::fromVariantMap(v.toMap()));
        saveJson("playlists.json", arr);
        emit playlistsChanged();
        return;
    }
}

bool Store::isInPlaylist(const QString &playlistId, const QString &id, const QString &type) const {
    const QString key = itemKey(id, type);
    for (const QVariant &v : m_playlists) {
        const QVariantMap pl = v.toMap();
        if (pl.value("id").toString() != playlistId)
            continue;
        for (const QVariant &existing : pl.value("items").toList()) {
            const QVariantMap em = existing.toMap();
            if (itemKey(em.value("id").toString(), em.value("type").toString()) == key)
                return true;
        }
    }
    return false;
}

bool Store::exportBackup(const QString &filePath) const {
    if (filePath.trimmed().isEmpty())
        return false;
    QString target = filePath.trimmed();
    if (target.startsWith("file://"))
        target = QUrl(target).toLocalFile();
    QDir().mkpath(QFileInfo(target).absolutePath());

    QJsonObject backup{
        {"version", 1},
        {"exportedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"library", QJsonArray::fromVariantList(libraryItems("all"))},
        {"history", QJsonArray::fromVariantList(historyItems())},
        {"playlists", QJsonArray::fromVariantList(playlists())},
        {"settings", QJsonObject::fromVariantMap(settings())}
    };
    QSaveFile file(target);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray bytes = QJsonDocument(backup).toJson(QJsonDocument::Indented);
    return file.write(bytes) == bytes.size() && file.commit();
}

bool Store::importBackup(const QString &filePath) {
    if (filePath.trimmed().isEmpty())
        return false;
    QString source = filePath.trimmed();
    if (source.startsWith("file://"))
        source = QUrl(source).toLocalFile();
    QFile file(source);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject backup = QJsonDocument::fromJson(file.readAll()).object();
    if (backup.isEmpty())
        return false;

    for (const QJsonValue &v : backup.value("library").toArray()) {
        const QVariantMap m = v.toObject().toVariantMap();
        const QString id = m.value("id").toString();
        const QString type = m.value("type").toString();
        if (m.value("watchlist").toBool() && !isInBucket(id, type, "watchlist"))
            toggleBucket(m, "watchlist");
        if (m.value("favorites").toBool() && !isInBucket(id, type, "favorites"))
            toggleBucket(m, "favorites");
        if (m.value("completed").toBool() && !isInBucket(id, type, "completed"))
            toggleBucket(m, "completed");
    }
    for (const QJsonValue &v : backup.value("history").toArray()) {
        const QVariantMap m = v.toObject().toVariantMap();
        recordProgress(m, m.value("season").toInt(), m.value("episode").toInt(),
                       m.value("positionSec").toDouble(), m.value("durationSec").toDouble(),
                       m.value("completed").toBool());
    }
    for (const QJsonValue &v : backup.value("playlists").toArray()) {
        const QJsonObject pl = v.toObject();
        const QString name = pl.value("name").toString().trimmed();
        if (name.isEmpty())
            continue;
        const QString pid = createPlaylist(name);
        for (const QJsonValue &iv : pl.value("items").toArray())
            addToPlaylist(pid, iv.toObject().toVariantMap());
    }
    emit libraryChanged();
    emit historyChanged();
    emit playlistsChanged();
    return true;
}
