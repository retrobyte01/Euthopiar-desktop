#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "catalogclient.h"
#include "cloudsync.h"
#include "vlcplayer.h"
#include "pluginengine.h"
#include "store.h"

// Facade exposed to QML as `backend`. Owns persistence, catalog/TMDB fetching,
// the Euthopiar JavaScript plugin engine, Google/Supabase cloud sync, and
// native VLC playback with RC socket IPC.
class Backend : public QObject {
    Q_OBJECT

    // Navigation & global UI status
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool catalogLoading READ catalogLoading NOTIFY catalogChanged)
    Q_PROPERTY(bool detailsLoading READ detailsLoading NOTIFY detailsChanged)
    Q_PROPERTY(bool searchLoading READ searchLoading NOTIFY searchChanged)
    Q_PROPERTY(bool discoverLoading READ discoverLoading NOTIFY discoverChanged)
    Q_PROPERTY(bool vlcAvailable READ vlcAvailable CONSTANT)
    Q_PROPERTY(bool nodeAvailable READ nodeAvailable CONSTANT)
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY playingChanged)

    // Catalog & discovery
    Q_PROPERTY(QVariantList heroItems READ heroItems NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList homeRows READ homeRows NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList animeRows READ animeRows NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList topTenItems READ topTenItems NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList topTenTvItems READ topTenTvItems NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList topTenAnimeItems READ topTenAnimeItems NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchChanged)
    QString lastSearchQuery() const { return m_lastSearchQuery; }
    Q_PROPERTY(QString lastSearchQuery READ lastSearchQuery NOTIFY searchChanged)
    Q_PROPERTY(QVariantList discoverResults READ discoverResults NOTIFY discoverChanged)

    // Details & episodes
    Q_PROPERTY(QVariantMap currentDetails READ currentDetails NOTIFY detailsChanged)
    Q_PROPERTY(QVariantList currentEpisodes READ currentEpisodes NOTIFY episodesChanged)
    Q_PROPERTY(int currentSeason READ currentSeason NOTIFY episodesChanged)

    // Streams
    Q_PROPERTY(QVariantList resolvedStreams READ resolvedStreams NOTIFY streamsChanged)
    Q_PROPERTY(bool streamsResolving READ streamsResolving NOTIFY streamsChanged)
    Q_PROPERTY(int pendingStreamPlugins READ pendingStreamPlugins NOTIFY streamsChanged)
    Q_PROPERTY(QVariantMap streamTarget READ streamTarget NOTIFY streamsChanged)
    Q_PROPERTY(int streamSeason READ streamSeason NOTIFY streamsChanged)
    Q_PROPERTY(int streamEpisode READ streamEpisode NOTIFY streamsChanged)

    // Library, history & playlists
    Q_PROPERTY(QVariantList libraryItems READ libraryItems NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList continueWatching READ continueWatching NOTIFY historyChanged)
    Q_PROPERTY(QVariantList historyItems READ historyItems NOTIFY historyChanged)
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)

    // Plugins
    Q_PROPERTY(QVariantList installedPlugins READ installedPlugins NOTIFY pluginsChanged)
    Q_PROPERTY(QStringList pluginRepositories READ pluginRepositories NOTIFY pluginsChanged)
    Q_PROPERTY(bool pluginsSyncing READ pluginsSyncing NOTIFY pluginsChanged)
    Q_PROPERTY(int enabledPluginCount READ enabledPluginCount NOTIFY pluginsChanged)

    // Account & Cloud Sync
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY syncChanged)
    Q_PROPERTY(bool syncBusy READ syncBusy NOTIFY syncChanged)
    Q_PROPERTY(bool syncConfigured READ syncConfigured NOTIFY syncChanged)
    Q_PROPERTY(bool supabaseConfigured READ supabaseConfigured NOTIFY syncChanged)
    Q_PROPERTY(QString accountEmail READ accountEmail NOTIFY syncChanged)
    Q_PROPERTY(QString accountName READ accountName NOTIFY syncChanged)
    Q_PROPERTY(QString accountAvatar READ accountAvatar NOTIFY syncChanged)
    Q_PROPERTY(QString accountProvider READ accountProvider NOTIFY syncChanged)
    Q_PROPERTY(QString lastSyncedText READ lastSyncedText NOTIFY syncChanged)
    Q_PROPERTY(QString syncError READ syncError NOTIFY syncChanged)

    // Settings
    Q_PROPERTY(QString appearanceMode READ appearanceMode NOTIFY settingsChanged)
    Q_PROPERTY(QString glassStyle READ glassStyle NOTIFY settingsChanged)
    Q_PROPERTY(double glassIntensity READ glassIntensity NOTIFY settingsChanged)
    Q_PROPERTY(QString regionPreset READ regionPreset NOTIFY settingsChanged)
    Q_PROPERTY(QString preferredQuality READ preferredQuality NOTIFY settingsChanged)
    Q_PROPERTY(bool hwdecEnabled READ hwdecEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString vlcExtraArgs READ vlcExtraArgs NOTIFY settingsChanged)
    Q_PROPERTY(QString tmdbApiKey READ tmdbApiKey NOTIFY settingsChanged)
    Q_PROPERTY(QString subdlApiKey READ subdlApiKey NOTIFY settingsChanged)
    Q_PROPERTY(QString traktClientId READ traktClientId NOTIFY settingsChanged)
    Q_PROPERTY(QString simklClientId READ simklClientId NOTIFY settingsChanged)
    Q_PROPERTY(QString supabaseUrl READ supabaseUrl NOTIFY settingsChanged)
    Q_PROPERTY(QString supabaseAnonKey READ supabaseAnonKey NOTIFY settingsChanged)
    Q_PROPERTY(QString googleClientId READ googleClientId NOTIFY settingsChanged)
    Q_PROPERTY(QString googleClientSecret READ googleClientSecret NOTIFY settingsChanged)
    Q_PROPERTY(QString officialRepoUrl READ officialRepoUrl NOTIFY settingsChanged)

public:
    explicit Backend(const QString &dataDir = {}, bool autoLoad = true, QObject *parent = nullptr);

    QString statusMessage() const { return m_statusMessage; }
    bool catalogLoading() const { return m_catalogLoading; }
    bool detailsLoading() const { return m_detailsLoading; }
    bool searchLoading() const { return m_searchLoading; }
    bool discoverLoading() const { return m_discoverLoading; }
    bool vlcAvailable() const;
    bool nodeAvailable() const;
    bool isPlaying() const { return m_vlc.isPlaying(); }

    QVariantList heroItems() const { return m_heroItems; }
    QVariantList homeRows() const { return m_homeRows; }
    QVariantList animeRows() const { return m_animeRows; }
    QVariantList topTenItems() const { return m_topTenItems; }
    QVariantList topTenTvItems() const { return m_topTenTvItems; }
    QVariantList topTenAnimeItems() const { return m_topTenAnimeItems; }
    QVariantList searchResults() const { return m_searchResults; }
    QVariantList discoverResults() const { return m_discoverResults; }

    QVariantMap currentDetails() const { return m_currentDetails; }
    QVariantList currentEpisodes() const { return m_currentEpisodes; }
    int currentSeason() const { return m_currentSeason; }

    QVariantList resolvedStreams() const { return m_resolvedStreams; }
    bool streamsResolving() const { return m_plugins.isResolving(); }
    int pendingStreamPlugins() const { return m_plugins.pendingPlugins(); }
    QVariantMap streamTarget() const { return m_streamTarget; }
    int streamSeason() const { return m_streamSeason; }
    int streamEpisode() const { return m_streamEpisode; }

    QVariantList libraryItems() const { return m_store.libraryItems("all"); }
    QVariantList continueWatching() const { return m_store.continueWatchingItems(); }
    QVariantList historyItems() const { return m_store.historyItems(); }
    QVariantList playlists() const { return m_store.playlists(); }

    QVariantList installedPlugins() const { return m_plugins.installedPlugins(); }
    QStringList pluginRepositories() const { return m_plugins.repositories(); }
    bool pluginsSyncing() const { return m_plugins.isSyncing(); }
    int enabledPluginCount() const;

    bool signedIn() const { return m_sync.isSignedIn(); }
    bool syncBusy() const { return m_sync.isBusy(); }
    bool syncConfigured() const { return m_sync.isConfigured(); }
    bool supabaseConfigured() const { return m_sync.hasSupabaseConfig(); }
    QString accountEmail() const { return m_sync.email(); }
    QString accountName() const { return m_sync.displayName(); }
    QString accountAvatar() const { return m_sync.avatarUrl(); }
    QString accountProvider() const { return m_sync.provider(); }
    QString lastSyncedText() const { return m_sync.lastSyncedText(); }
    QString syncError() const { return m_sync.lastError(); }

    QString appearanceMode() const { return m_store.setting("appearanceMode", "obsidian").toString(); }
    QString glassStyle() const { return m_store.setting("glassStyle", "liquid").toString(); }
    double glassIntensity() const { return m_store.setting("glassIntensity", 0.72).toDouble(); }
    QString regionPreset() const { return m_store.setting("regionPreset", "global").toString(); }
    QString preferredQuality() const { return m_store.setting("preferredQuality", "1080p").toString(); }
    bool hwdecEnabled() const { return m_store.setting("hwdecEnabled", true).toBool(); }
    QString vlcExtraArgs() const { return m_store.setting("vlcExtraArgs", "").toString(); }
    QString tmdbApiKey() const { return m_store.setting("tmdbApiKey", "").toString(); }
    QString subdlApiKey() const { return m_store.setting("subdlApiKey", "").toString(); }
    QString traktClientId() const { return m_store.setting("traktClientId", "").toString(); }
    QString simklClientId() const { return m_store.setting("simklClientId", "").toString(); }
    QString supabaseUrl() const { return m_store.setting("supabaseUrl", "").toString(); }
    QString supabaseAnonKey() const { return m_store.setting("supabaseAnonKey", "").toString(); }
    QString googleClientId() const { return m_store.setting("googleClientId", "").toString(); }
    QString googleClientSecret() const { return m_store.setting("googleClientSecret", "").toString(); }
    QString officialRepoUrl() const { return m_store.setting("officialRepoUrl", "").toString(); }

    // Catalog & search
    Q_INVOKABLE void refreshCatalog(bool forceRefresh = false);
    Q_INVOKABLE void search(const QString &query, const QString &typeFilter = "all", int year = 0);
    Q_INVOKABLE void discover(const QString &mediaType, int genreId = 0, int year = 0,
                              const QString &sortBy = "popularity.desc");

    // Details & episodes
    Q_INVOKABLE void openDetails(const QVariantMap &item);
    Q_INVOKABLE void selectSeason(int seasonNumber);
    Q_INVOKABLE void clearDetails();
    Q_INVOKABLE QVariantMap nextEpisodeFor(const QString &id, const QString &type) const;

    // Library, history & playlists
    Q_INVOKABLE QVariantList libraryForBucket(const QString &bucket, const QString &sortBy = "recent") const;
    Q_INVOKABLE bool isInBucket(const QString &id, const QString &type, const QString &bucket) const;
    Q_INVOKABLE void toggleBucket(const QVariantMap &item, const QString &bucket);
    Q_INVOKABLE void removeLibraryItem(const QString &id, const QString &type);
    Q_INVOKABLE QVariantMap progressFor(const QString &id, const QString &type, int season = 0, int episode = 0) const;
    Q_INVOKABLE void toggleEpisodeWatched(const QVariantMap &item, int season, int episode);
    Q_INVOKABLE void removeHistoryItem(const QString &id, const QString &type);
    Q_INVOKABLE QString createPlaylist(const QString &name);
    Q_INVOKABLE void renamePlaylist(const QString &playlistId, const QString &newName);
    Q_INVOKABLE void deletePlaylist(const QString &playlistId);
    Q_INVOKABLE void addToPlaylist(const QString &playlistId, const QVariantMap &item);
    Q_INVOKABLE void removeFromPlaylist(const QString &playlistId, const QString &id, const QString &type);
    Q_INVOKABLE bool isInPlaylist(const QString &playlistId, const QString &id, const QString &type) const;

    // Streams & VLC playback
    Q_INVOKABLE void findStreams(const QVariantMap &mediaItem, int season = 0, int episode = 0);
    Q_INVOKABLE void cancelStreamSearch();
    Q_INVOKABLE void playStream(const QVariantMap &stream, bool resume = true);
    Q_INVOKABLE void playTrailer(const QString &youtubeKey, const QString &title);
    Q_INVOKABLE void stopPlayback();

    // Plugins
    Q_INVOKABLE void syncOfficialPlugins();
    Q_INVOKABLE void syncPluginRepository(const QString &manifestUrl);
    Q_INVOKABLE void removePluginRepository(const QString &manifestUrl);
    Q_INVOKABLE void togglePlugin(const QString &pluginId, bool enabled);
    Q_INVOKABLE bool removePlugin(const QString &pluginId);
    Q_INVOKABLE bool installLocalPlugin(const QString &filePath);

    // Account & Cloud Sync
    Q_INVOKABLE void signInWithGoogle();
    Q_INVOKABLE void cancelSignIn();
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void syncNow();
    Q_INVOKABLE bool exportBackup(const QString &filePath = {});
    Q_INVOKABLE bool importBackup(const QString &filePath);
    Q_INVOKABLE QString defaultBackupPath() const;

    // Settings
    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE void notify(const QString &message);

signals:
    void statusChanged();
    void catalogChanged();
    void detailsChanged();
    void episodesChanged();
    void searchChanged();
    void discoverChanged();
    void streamsChanged();
    void libraryChanged();
    void historyChanged();
    void playlistsChanged();
    void pluginsChanged();
    void syncChanged();
    void settingsChanged();
    void playingChanged();

private:
    void setStatus(const QString &msg, int clearMs = 4500);
    void sortStreams();

    Store m_store;
    CatalogClient m_catalog;
    PluginEngine m_plugins;
    CloudSync m_sync;
    VlcPlayer m_vlc;

    QString m_statusMessage;
    QTimer m_statusTimer;

    bool m_catalogLoading = false;
    bool m_detailsLoading = false;
    bool m_searchLoading = false;
    bool m_discoverLoading = false;

    QVariantList m_heroItems;
    QVariantList m_homeRows;
    QVariantList m_animeRows;
    QVariantList m_topTenItems;
    QVariantList m_topTenTvItems;
    QVariantList m_topTenAnimeItems;
    QVariantList m_searchResults;
    QString m_lastSearchQuery;
    QVariantList m_discoverResults;

    QVariantMap m_currentDetails;
    QVariantList m_currentEpisodes;
    int m_currentSeason = 1;

    QVariantList m_resolvedStreams;
    QVariantMap m_streamTarget;
    int m_streamSeason = 0;
    int m_streamEpisode = 0;
};
