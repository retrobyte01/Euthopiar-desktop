#include "backend.h"

#include <QDateTime>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

Backend::Backend(const QString &dataDir, bool autoLoad, QObject *parent)
    : QObject(parent)
    , m_store(dataDir, this)
    , m_plugins(m_store.pluginsDir(), this)
    , m_sync(&m_store, this) {
    m_catalog.setTmdbApiKey(tmdbApiKey());
    m_catalog.setRegionPreset(regionPreset());

    m_statusTimer.setSingleShot(true);
    connect(&m_statusTimer, &QTimer::timeout, this, [this] {
        m_statusMessage.clear();
        emit statusChanged();
    });

    // Forward store signals
    connect(&m_store, &Store::libraryChanged, this, &Backend::libraryChanged);
    connect(&m_store, &Store::historyChanged, this, &Backend::historyChanged);
    connect(&m_store, &Store::playlistsChanged, this, &Backend::playlistsChanged);
    connect(&m_store, &Store::settingsChanged, this, [this] {
        m_catalog.setTmdbApiKey(tmdbApiKey());
        m_catalog.setRegionPreset(regionPreset());
        emit settingsChanged();
        emit syncChanged();
    });

    // Cloud sync signals
    connect(&m_sync, &CloudSync::stateChanged, this, &Backend::syncChanged);
    connect(&m_sync, &CloudSync::syncMessage, this, [this](const QString &msg) {
        setStatus(msg);
    });
    connect(&m_sync, &CloudSync::dataMerged, this, [this] {
        emit libraryChanged();
        emit historyChanged();
        emit playlistsChanged();
    });

    // Catalog signals
    connect(&m_catalog, &CatalogClient::homeCatalogReady, this,
            [this](const QVariantList &rows, const QVariantList &hero) {
                m_homeRows = rows;
                m_heroItems = hero;
                m_catalogLoading = false;
                emit catalogChanged();
            });
    connect(&m_catalog, &CatalogClient::animeCatalogReady, this, [this](const QVariantList &rows) {
        m_animeRows = rows;
        emit catalogChanged();
    });
    connect(&m_catalog, &CatalogClient::topTenReady, this,
            [this](const QVariantList &movies, const QVariantList &tv, const QVariantList &anime) {
                m_topTenItems = movies;
                m_topTenTvItems = tv;
                m_topTenAnimeItems = anime;
                emit catalogChanged();
            });
    connect(&m_catalog, &CatalogClient::searchReady, this,
            [this](const QString &query, const QVariantList &items) {
                m_lastSearchQuery = query;
                m_searchResults = items;
                m_searchLoading = false;
                emit searchChanged();
            });
    connect(&m_catalog, &CatalogClient::detailsReady, this, [this](const QVariantMap &details) {
        m_currentDetails = details;
        m_detailsLoading = false;
        emit detailsChanged();
        const QVariantList seasons = details.value("seasons").toList();
        if (!seasons.isEmpty()) {
            const QVariantMap resume = nextEpisodeFor(details.value("id").toString(), details.value("type").toString());
            const int targetSeason = resume.value("season").toInt() > 0
                                         ? resume.value("season").toInt()
                                         : qMax(1, seasons.first().toMap().value("seasonNumber").toInt());
            m_currentSeason = targetSeason;
            m_catalog.fetchSeasonEpisodes(details.value("id").toString(), targetSeason);
        }
    });
    connect(&m_catalog, &CatalogClient::seasonReady, this,
            [this](const QString &id, int seasonNumber, const QVariantList &episodes) {
                if (m_currentDetails.value("id").toString() != id)
                    return;
                m_currentSeason = seasonNumber;
                m_currentEpisodes = episodes;
                emit episodesChanged();
            });
    connect(&m_catalog, &CatalogClient::discoverReady, this, [this](const QVariantList &items) {
        m_discoverResults = items;
        m_discoverLoading = false;
        emit discoverChanged();
    });
    connect(&m_catalog, &CatalogClient::errorOccurred, this, [this](const QString &msg) {
        m_catalogLoading = false;
        m_detailsLoading = false;
        m_searchLoading = false;
        m_discoverLoading = false;
        emit catalogChanged();
        emit detailsChanged();
        emit searchChanged();
        emit discoverChanged();
        setStatus(msg);
    });

    // Plugin engine signals
    connect(&m_plugins, &PluginEngine::pluginsChanged, this, &Backend::pluginsChanged);
    connect(&m_plugins, &PluginEngine::syncingChanged, this, &Backend::pluginsChanged);
    connect(&m_plugins, &PluginEngine::syncFinished, this, [this](int, const QString &message) {
        setStatus(message);
        emit pluginsChanged();
    });
    connect(&m_plugins, &PluginEngine::resolvingChanged, this, &Backend::streamsChanged);
    connect(&m_plugins, &PluginEngine::streamsBatchReady, this,
            [this](const QString &, const QVariantList &streams) {
                m_resolvedStreams.append(streams);
                sortStreams();
                emit streamsChanged();
            });
    connect(&m_plugins, &PluginEngine::resolutionFinished, this, [this](int total) {
        emit streamsChanged();
        if (total == 0)
            setStatus(tr("No playable streams found from enabled plugins."));
    });

    // mpv signals
    connect(&m_mpv, &MpvPlayer::playingChanged, this, &Backend::playingChanged);
    connect(&m_mpv, &MpvPlayer::progressUpdated, this,
            [this](const QVariantMap &item, int s, int e, double pos, double dur) {
                m_store.recordProgress(item, s, e, pos, dur);
            });
    connect(&m_mpv, &MpvPlayer::playbackFinished, this,
            [this](const QVariantMap &item, int s, int e, double pos, double dur) {
                m_store.recordProgress(item, s, e, pos, dur);
                setStatus(tr("Saved playback progress."));
            });
    connect(&m_mpv, &MpvPlayer::errorOccurred, this, [this](const QString &msg) {
        setStatus(msg);
    });

    if (autoLoad) {
        refreshCatalog(false);
        discover("movie", 0, 0, "popularity.desc");
    }
}

bool Backend::mpvAvailable() const {
    return m_mpv.isAvailable();
}

bool Backend::nodeAvailable() const {
    return !QStandardPaths::findExecutable("node").isEmpty();
}

int Backend::enabledPluginCount() const {
    int count = 0;
    for (const QVariant &v : m_plugins.installedPlugins()) {
        if (v.toMap().value("enabled").toBool())
            ++count;
    }
    return count;
}

void Backend::setStatus(const QString &msg, int clearMs) {
    m_statusMessage = msg;
    emit statusChanged();
    if (clearMs > 0)
        m_statusTimer.start(clearMs);
    else
        m_statusTimer.stop();
}

void Backend::notify(const QString &message) {
    setStatus(message);
}

void Backend::sortStreams() {
    const QString pref = preferredQuality().trimmed().toLower();
    auto prefBonus = [&pref](const QVariantMap &m) {
        const QString q = m.value("quality").toString().toLower();
        if (pref == "4k" || pref == "2160p")
            return (q.contains("2160") || q.contains("4k")) ? 50.0 : 0.0;
        if (pref == "1080p")
            return q.contains("1080") ? 80.0 : 0.0;
        if (pref == "720p")
            return q.contains("720") ? 120.0 : 0.0;
        return 0.0;
    };
    std::sort(m_resolvedStreams.begin(), m_resolvedStreams.end(), [&](const QVariant &a, const QVariant &b) {
        const QVariantMap am = a.toMap();
        const QVariantMap bm = b.toMap();
        return (am.value("score").toDouble() + prefBonus(am)) > (bm.value("score").toDouble() + prefBonus(bm));
    });
}

void Backend::refreshCatalog(bool forceRefresh) {
    m_catalogLoading = true;
    emit catalogChanged();
    m_catalog.fetchHomeCatalog(forceRefresh);
    m_catalog.fetchAnimeCatalog();
    m_catalog.fetchTopTen();
}

void Backend::search(const QString &query, const QString &typeFilter, int year) {
    m_lastSearchQuery = query.trimmed();
    if (m_lastSearchQuery.isEmpty()) {
        m_searchResults.clear();
        m_searchLoading = false;
        emit searchChanged();
        return;
    }
    m_searchLoading = true;
    emit searchChanged();
    m_catalog.searchMulti(m_lastSearchQuery, typeFilter, year);
}

void Backend::discover(const QString &mediaType, int genreId, int year, const QString &sortBy) {
    m_discoverLoading = true;
    emit discoverChanged();
    m_catalog.discover(mediaType, genreId, year, sortBy);
}

void Backend::openDetails(const QVariantMap &item) {
    const QString id = item.value("id").toString().trimmed();
    const QString rawType = item.value("type").toString();
    const QString type = rawType.isEmpty() ? QStringLiteral("movie") : rawType;
    if (id.isEmpty())
        return;
    m_currentDetails = item;
    m_currentEpisodes.clear();
    m_currentSeason = 1;
    m_detailsLoading = true;
    emit detailsChanged();
    emit episodesChanged();
    m_catalog.fetchDetails(id, type);
}

void Backend::selectSeason(int seasonNumber) {
    const QString id = m_currentDetails.value("id").toString();
    if (id.isEmpty() || seasonNumber <= 0)
        return;
    m_currentSeason = seasonNumber;
    m_currentEpisodes.clear();
    emit episodesChanged();
    m_catalog.fetchSeasonEpisodes(id, seasonNumber);
}

void Backend::clearDetails() {
    m_currentDetails.clear();
    m_currentEpisodes.clear();
    m_detailsLoading = false;
    emit detailsChanged();
    emit episodesChanged();
}

QVariantMap Backend::nextEpisodeFor(const QString &id, const QString &type) const {
    if (id.isEmpty() || type == "movie")
        return {};
    for (const QVariant &v : m_store.historyItems()) {
        const QVariantMap e = v.toMap();
        if (e.value("id").toString() != id)
            continue;
        const int s = e.value("season").toInt();
        const int ep = e.value("episode").toInt();
        if (s <= 0 || ep <= 0)
            continue;
        if (e.value("completed").toBool())
            return {{"season", s}, {"episode", ep + 1}, {"resume", false}};
        return {{"season", s}, {"episode", ep}, {"resume", true}, {"progress", e.value("progress").toDouble()}};
    }
    return {{"season", 1}, {"episode", 1}, {"resume", false}};
}

QVariantList Backend::libraryForBucket(const QString &bucket, const QString &sortBy) const {
    QVariantList items = m_store.libraryItems(bucket);
    if (sortBy == "title") {
        std::sort(items.begin(), items.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value("title").toString().compare(
                       b.toMap().value("title").toString(), Qt::CaseInsensitive) < 0;
        });
    } else if (sortBy == "rating") {
        std::sort(items.begin(), items.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value("rating").toString().toDouble() > b.toMap().value("rating").toString().toDouble();
        });
    } else if (sortBy == "year") {
        std::sort(items.begin(), items.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value("year").toInt() > b.toMap().value("year").toInt();
        });
    }
    return items;
}

bool Backend::isInBucket(const QString &id, const QString &type, const QString &bucket) const {
    return m_store.isInBucket(id, type, bucket);
}

void Backend::toggleBucket(const QVariantMap &item, const QString &bucket) {
    m_store.toggleBucket(item, bucket);
    const bool added = m_store.isInBucket(item.value("id").toString(), item.value("type").toString(), bucket);
    if (bucket == "watchlist")
        setStatus(added ? tr("Added to Watchlist.") : tr("Removed from Watchlist."));
    else if (bucket == "favorites")
        setStatus(added ? tr("Added to Favorites.") : tr("Removed from Favorites."));
    else if (bucket == "completed")
        setStatus(added ? tr("Marked as Completed.") : tr("Unmarked Completed."));
}

void Backend::removeLibraryItem(const QString &id, const QString &type) {
    m_store.removeLibraryItem(id, type);
    setStatus(tr("Removed from library."));
}

QVariantMap Backend::progressFor(const QString &id, const QString &type, int season, int episode) const {
    return m_store.progressFor(id, type, season, episode);
}

void Backend::toggleEpisodeWatched(const QVariantMap &item, int season, int episode) {
    m_store.toggleEpisodeWatched(item, season, episode);
}

void Backend::removeHistoryItem(const QString &id, const QString &type) {
    m_store.removeHistoryItem(id, type);
    setStatus(tr("Removed from history."));
}

QString Backend::createPlaylist(const QString &name) {
    const QString id = m_store.createPlaylist(name);
    if (!id.isEmpty())
        setStatus(tr("Created playlist %1.").arg(name.trimmed()));
    return id;
}

void Backend::renamePlaylist(const QString &playlistId, const QString &newName) {
    m_store.renamePlaylist(playlistId, newName);
    setStatus(tr("Renamed playlist."));
}

void Backend::deletePlaylist(const QString &playlistId) {
    m_store.deletePlaylist(playlistId);
    setStatus(tr("Deleted playlist."));
}

void Backend::addToPlaylist(const QString &playlistId, const QVariantMap &item) {
    m_store.addToPlaylist(playlistId, item);
    setStatus(tr("Added to playlist."));
}

void Backend::removeFromPlaylist(const QString &playlistId, const QString &id, const QString &type) {
    m_store.removeFromPlaylist(playlistId, id, type);
    setStatus(tr("Removed from playlist."));
}

bool Backend::isInPlaylist(const QString &playlistId, const QString &id, const QString &type) const {
    return m_store.isInPlaylist(playlistId, id, type);
}

void Backend::findStreams(const QVariantMap &mediaItem, int season, int episode) {
    m_resolvedStreams.clear();
    m_streamTarget = mediaItem;
    m_streamSeason = season;
    m_streamEpisode = episode;
    emit streamsChanged();

    if (!nodeAvailable()) {
        setStatus(tr("Node.js is required to run Euthopiar plugins."));
        return;
    }
    if (enabledPluginCount() == 0) {
        setStatus(tr("No plugins enabled. Sync official plugins in Settings."));
        return;
    }

    const QString rawType = mediaItem.value("type").toString();
    const QString type = rawType.isEmpty() ? QStringLiteral("movie") : rawType;
    QVariantMap args;
    args["tmdbId"] = mediaItem.value("id").toString();
    args["id"] = mediaItem.value("id").toString();
    args["mediaType"] = (type == "tv_series" || type == "series") ? "tv" : type;
    args["title"] = mediaItem.value("title").toString();
    args["originalTitle"] = mediaItem.value("originalTitle").toString();
    args["year"] = mediaItem.value("year").toInt();
    args["imdbId"] = mediaItem.value("imdbId").toString();
    args["tmdbApiKey"] = tmdbApiKey();
    if (type != "movie") {
        args["season"] = season > 0 ? season : 1;
        args["episode"] = episode > 0 ? episode : 1;
    }

    m_plugins.resolveStreams(args);
}

void Backend::cancelStreamSearch() {
    m_plugins.cancelResolution();
    emit streamsChanged();
}

void Backend::playStream(const QVariantMap &stream, bool resume) {
    double startSec = 0.0;
    if (resume && !m_streamTarget.isEmpty()) {
        const QVariantMap prev = m_store.progressFor(
            m_streamTarget.value("id").toString(),
            m_streamTarget.value("type").toString(),
            m_streamSeason,
            m_streamEpisode);
        if (!prev.value("completed").toBool())
            startSec = prev.value("positionSec").toDouble();
    }
    if (m_mpv.playStream(m_streamTarget, m_streamSeason, m_streamEpisode,
                         stream, startSec, hwdecEnabled(), mpvExtraArgs())) {
        setStatus(tr("Launching mpv…"));
    }
}

void Backend::playTrailer(const QString &youtubeKey, const QString &title) {
    if (m_mpv.playTrailer(youtubeKey, title))
        setStatus(tr("Opening trailer in mpv…"));
}

void Backend::stopPlayback() {
    m_mpv.stop();
}

void Backend::syncOfficialPlugins() {
    syncPluginRepository(officialRepoUrl());
}

void Backend::syncPluginRepository(const QString &manifestUrl) {
    m_plugins.syncRepository(manifestUrl);
}

void Backend::removePluginRepository(const QString &manifestUrl) {
    m_plugins.removeRepository(manifestUrl);
    setStatus(tr("Removed plugin repository."));
}

void Backend::togglePlugin(const QString &pluginId, bool enabled) {
    m_plugins.togglePlugin(pluginId, enabled);
}

bool Backend::removePlugin(const QString &pluginId) {
    const bool ok = m_plugins.removePlugin(pluginId);
    setStatus(ok ? tr("Removed plugin.") : tr("Could not remove plugin."));
    return ok;
}

bool Backend::installLocalPlugin(const QString &filePath) {
    const QString cleaned = filePath.startsWith("file://") ? QUrl(filePath).toLocalFile() : filePath;
    const bool ok = m_plugins.installLocalScript(cleaned);
    setStatus(ok ? tr("Installed local plugin.") : tr("Could not install plugin script."));
    return ok;
}

void Backend::signInWithGoogle() {
    m_sync.startGoogleSignIn();
}

void Backend::cancelSignIn() {
    m_sync.cancelSignIn();
}

void Backend::signOut() {
    m_sync.signOut();
}

void Backend::syncNow() {
    m_sync.syncNow();
}

QString Backend::defaultBackupPath() const {
    return m_store.dataDir() + "/backups/euthopiar-backup-"
           + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".json";
}

bool Backend::exportBackup(const QString &filePath) {
    const QString target = filePath.trimmed().isEmpty() ? defaultBackupPath() : filePath.trimmed();
    const bool ok = m_sync.exportBackup(target);
    setStatus(ok ? tr("Saved backup to %1").arg(target) : tr("Could not save backup."));
    return ok;
}

bool Backend::importBackup(const QString &filePath) {
    const bool ok = m_sync.importBackup(filePath);
    if (!ok)
        setStatus(tr("Could not import backup file."));
    return ok;
}

void Backend::setSetting(const QString &key, const QVariant &value) {
    const QString prevRegion = regionPreset();
    m_store.setSetting(key, value);
    if (key == "regionPreset" && regionPreset() != prevRegion)
        refreshCatalog(true);
    if (key == "preferredQuality" && !m_resolvedStreams.isEmpty()) {
        sortStreams();
        emit streamsChanged();
    }
}
