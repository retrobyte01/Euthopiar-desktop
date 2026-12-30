#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// Atomic JSON persistence for Euthopiar's library, watch history, custom
// playlists, and settings under ~/.local/share/euthopiar/ (or a custom directory
// in tests).
class Store : public QObject {
    Q_OBJECT

public:
    explicit Store(const QString &dataDir = {}, QObject *parent = nullptr);

    QString dataDir() const { return m_dataDir; }
    QString pluginsDir() const;

    // Settings
    QVariantMap settings() const { return m_settings; }
    QVariant setting(const QString &key, const QVariant &fallback = {}) const;
    void setSetting(const QString &key, const QVariant &value);

    // Library (watchlist / favorites / completed)
    QVariantList libraryItems(const QString &bucket = "all") const;
    bool isInBucket(const QString &id, const QString &type, const QString &bucket) const;
    void toggleBucket(const QVariantMap &item, const QString &bucket);
    void removeLibraryItem(const QString &id, const QString &type);

    // History & Continue Watching
    QVariantList historyItems() const;
    QVariantList continueWatchingItems() const;
    QVariantMap progressFor(const QString &id, const QString &type, int season = 0, int episode = 0) const;
    void recordProgress(const QVariantMap &item, int season, int episode,
                        double positionSec, double durationSec, bool completed = false);
    void toggleEpisodeWatched(const QVariantMap &item, int season, int episode);
    void removeHistoryItem(const QString &id, const QString &type);

    // Playlists
    QVariantList playlists() const;
    QString createPlaylist(const QString &name);
    void renamePlaylist(const QString &playlistId, const QString &newName);
    void deletePlaylist(const QString &playlistId);
    void addToPlaylist(const QString &playlistId, const QVariantMap &item);
    void removeFromPlaylist(const QString &playlistId, const QString &id, const QString &type);
    bool isInPlaylist(const QString &playlistId, const QString &id, const QString &type) const;

    // Local JSON backup
    bool exportBackup(const QString &filePath) const;
    bool importBackup(const QString &filePath);

signals:
    void settingsChanged();
    void libraryChanged();
    void historyChanged();
    void playlistsChanged();

private:
    static QString itemKey(const QString &id, const QString &type);
    static QString historyKey(const QString &id, const QString &type, int season, int episode);
    static QJsonObject sanitizeMediaItem(const QVariantMap &item);

    void loadAll();
    bool saveJson(const QString &fileName, const QJsonValue &value) const;
    QJsonValue readJson(const QString &fileName) const;

    QString m_dataDir;
    QVariantMap m_settings;
    QVariantList m_library;
    QVariantList m_history;
    QVariantList m_playlists;
};
