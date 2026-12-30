#include "catalogclient.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrlQuery>

namespace {

constexpr const char *kStaticCatalogBase = "https://thearcreactorguy.github.io/Euthopiar-Catalogs";
constexpr const char *kTmdbProxyBase = "https://euthopiar-vault.sehgalvansh716.workers.dev/3";
constexpr const char *kNuvioCatalogBase = "https://catalog.nuvio.tv";
constexpr const char *kTmdbOfficialBase = "https://api.themoviedb.org/3";
constexpr const char *kTmdbImageBase = "https://image.tmdb.org/t/p/";
constexpr const char *kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";

QString normalizeMediaType(const QString &raw, const QString &origLang = {}, const QVariantList &genreIds = {}) {
    const QString t = raw.trimmed().toLower();
    if (t == "anime")
        return "anime";
    bool isAnime = (origLang == "ja")
                   && (genreIds.contains(16) || genreIds.contains("Animation")
                       || genreIds.contains(QStringLiteral("Animation")));
    if (t == "tv_series" || t == "series" || t == "tv" || t == "show")
        return isAnime ? "anime" : "tv";
    if (t == "movie")
        return isAnime ? "anime" : "movie";
    return "movie";
}

QNetworkRequest makeRequest(const QUrl &url) {
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", kUserAgent);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(12000);
    return req;
}

QString imageUrl(const QString &path, const char *size) {
    if (path.isEmpty())
        return {};
    if (path.startsWith("http"))
        return path;
    return QString::fromLatin1(kTmdbImageBase) + QString::fromLatin1(size) + path;
}

} // namespace

CatalogClient::CatalogClient(QObject *parent)
    : QObject(parent)
    , m_cacheDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)) {
    QDir().mkpath(m_cacheDir);
}

void CatalogClient::setTmdbApiKey(const QString &apiKey) {
    m_apiKey = apiKey.trimmed();
}

void CatalogClient::setRegionPreset(const QString &region) {
    const QString r = region.trimmed().toLower();
    m_region = r.isEmpty() ? "global" : r;
}

void CatalogClient::setCacheDir(const QString &cacheDir) {
    m_cacheDir = cacheDir;
    QDir().mkpath(m_cacheDir);
}

QString CatalogClient::tmdbBaseUrl() const {
    return m_apiKey.isEmpty() ? QString::fromLatin1(kTmdbProxyBase)
                              : QString::fromLatin1(kTmdbOfficialBase);
}

QUrl CatalogClient::buildTmdbUrl(const QString &path, const QList<QPair<QString, QString>> &queryItems) const {
    QUrl url(tmdbBaseUrl() + path);
    QUrlQuery q;
    for (const auto &pair : queryItems)
        q.addQueryItem(pair.first, pair.second);
    if (!m_apiKey.isEmpty())
        q.addQueryItem("api_key", m_apiKey);
    url.setQuery(q);
    return url;
}

QByteArray CatalogClient::readCache(const QString &key, qint64 maxAgeSec) const {
    if (m_cacheDir.isEmpty())
        return {};
    const QString path = m_cacheDir + "/" + key;
    QFileInfo info(path);
    if (!info.exists())
        return {};
    if (maxAgeSec > 0 && info.lastModified().secsTo(QDateTime::currentDateTime()) > maxAgeSec)
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

void CatalogClient::writeCache(const QString &key, const QByteArray &data) const {
    if (m_cacheDir.isEmpty() || data.isEmpty())
        return;
    QDir().mkpath(m_cacheDir);
    QSaveFile file(m_cacheDir + "/" + key);
    file.setDirectWriteFallback(false);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(data);
        file.commit();
    }
}

QVariantMap CatalogClient::normalizeStaticItem(const QVariantMap &raw) {
    QVariantMap out;
    out["id"] = raw.value("id").toString().trimmed();
    out["title"] = raw.value("title").toString().trimmed();
    const QString origLang = raw.value("originalLanguage").toString();
    out["type"] = normalizeMediaType(raw.value("type").toString(), origLang, raw.value("genres").toList());
    out["year"] = raw.value("year").toInt();
    out["rating"] = raw.value("rating").toString();
    out["rtRating"] = raw.value("rottenTomatoesRating").toString();
    out["posterUrl"] = raw.value("posterUrl").toString();
    out["backdropUrl"] = raw.value("backdropUrl").toString();
    out["logoUrl"] = raw.value("logoUrl").toString();
    out["overview"] = raw.value("overview").toString();
    out["contentRating"] = raw.value("contentRating").toString();
    out["episodeCount"] = raw.value("episodeCount").toInt();
    out["originalLanguage"] = origLang;
    out["genres"] = raw.value("genres").toList();
    return out;
}

QVariantMap CatalogClient::normalizeTmdbItem(const QVariantMap &raw, const QString &forcedType) {
    const QString mediaTypeRaw = !forcedType.isEmpty()
                                     ? forcedType
                                     : raw.value("media_type").toString();
    if (mediaTypeRaw == "person")
        return {};

    const bool isTv = mediaTypeRaw == "tv" || mediaTypeRaw == "tv_series"
                      || mediaTypeRaw == "series" || (mediaTypeRaw.isEmpty() && raw.contains("first_air_date"));
    const QString origLang = raw.value("original_language").toString();
    const QString normType = normalizeMediaType(
        forcedType.isEmpty() ? (isTv ? "tv" : "movie") : forcedType,
        origLang,
        raw.value("genre_ids").toList());

    QString dateStr = isTv ? raw.value("first_air_date").toString()
                           : raw.value("release_date").toString();
    if (dateStr.isEmpty())
        dateStr = raw.value("release_date").toString();
    const int year = dateStr.size() >= 4 ? dateStr.left(4).toInt() : 0;

    QString title = isTv ? raw.value("name").toString() : raw.value("title").toString();
    if (title.isEmpty())
        title = raw.value("title").toString();
    if (title.isEmpty())
        title = raw.value("name").toString();

    const double vote = raw.value("vote_average").toDouble();
    QVariantMap out;
    out["id"] = QString::number(raw.value("id").toLongLong());
    out["title"] = title;
    out["type"] = normType;
    out["year"] = year;
    out["rating"] = vote > 0.0 ? QString::number(vote, 'f', 1) : QString();
    out["rtRating"] = QString();
    out["posterUrl"] = imageUrl(raw.value("poster_path").toString(), "w500");
    out["backdropUrl"] = imageUrl(raw.value("backdrop_path").toString(), "w1280");
    out["logoUrl"] = QString();
    out["overview"] = raw.value("overview").toString();
    out["contentRating"] = QString();
    out["originalLanguage"] = origLang;
    out["genres"] = QVariantList();
    return out;
}

QVariantMap CatalogClient::normalizeNuvioMeta(const QVariantMap &raw, const QString &forcedType) {
    QString id = raw.value("id").toString().trimmed();
    if (id.startsWith("tmdb:", Qt::CaseInsensitive) || id.startsWith("tmdb/", Qt::CaseInsensitive))
        id = id.mid(5);
    if (id.isEmpty())
        return {};

    const QString rawType = !forcedType.isEmpty() ? forcedType : raw.value("type").toString();
    const QString normType = normalizeMediaType(rawType, {}, raw.value("genres").toList());

    int year = raw.value("year").toInt();
    if (year <= 0) {
        const QString rel = raw.value("releaseInfo").toString().trimmed();
        if (rel.size() >= 4)
            year = rel.left(4).toInt();
    }

    QVariantMap out;
    out["id"] = id;
    out["title"] = raw.value("name").toString().trimmed();
    out["type"] = normType;
    out["year"] = year;
    out["rating"] = raw.value("imdbRating").toString().trimmed();
    out["rtRating"] = QString();
    out["posterUrl"] = raw.value("poster").toString().trimmed();
    out["backdropUrl"] = raw.value("background").toString().trimmed();
    out["logoUrl"] = raw.value("logo").toString().trimmed();
    out["overview"] = raw.value("description").toString();
    out["contentRating"] = QString();
    out["originalLanguage"] = QString();
    out["genres"] = raw.value("genres").toList();
    return out.value("title").toString().isEmpty() ? QVariantMap{} : out;
}

void CatalogClient::parseAndEmitHome(const QByteArray &data) {
    const QJsonObject root = QJsonDocument::fromJson(data).object();
    const QJsonArray rawRows = root.value("rows").toArray();
    QVariantList rows;
    QVariantList heroItems;

    for (const QJsonValue &rv : rawRows) {
        const QJsonObject ro = rv.toObject();
        const QString rowTitle = ro.value("title").toString();
        const QString eyebrow = ro.value("eyebrow").toString();
        QVariantList items;
        for (const QJsonValue &iv : ro.value("items").toArray()) {
            const QVariantMap item = normalizeStaticItem(iv.toObject().toVariantMap());
            if (!item.value("id").toString().isEmpty() && !item.value("title").toString().isEmpty())
                items.append(item);
        }
        if (items.isEmpty())
            continue;
        QVariantMap row;
        row["title"] = rowTitle;
        row["eyebrow"] = eyebrow;
        row["items"] = items;
        rows.append(row);

        if (heroItems.isEmpty()) {
            for (const QVariant &v : items) {
                const QVariantMap m = v.toMap();
                if (!m.value("backdropUrl").toString().isEmpty())
                    heroItems.append(m);
                if (heroItems.size() >= 8)
                    break;
            }
        }
    }

    if (!rows.isEmpty())
        emit homeCatalogReady(rows, heroItems);
}

void CatalogClient::fetchHomeCatalog(bool forceRefresh) {
    const QString file = (m_region == "global" || m_region.isEmpty())
                             ? "home_global.json"
                             : QString("home_%1.json").arg(m_region);
    if (!forceRefresh) {
        if (const QByteArray cached = readCache(file, 6 * 3600); !cached.isEmpty())
            parseAndEmitHome(cached);
    }

    const QUrl url(QString::fromLatin1(kStaticCatalogBase) + "/" + file);
    QNetworkReply *reply = m_net.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, file] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray data = reply->readAll();
            if (!data.isEmpty() && data.contains("\"rows\"")) {
                writeCache(file, data);
                parseAndEmitHome(data);
                return;
            }
        }
        // Fallback to global catalog when a regional snapshot doesn't exist.
        if (file != "home_global.json") {
            const QUrl fallbackUrl(QString::fromLatin1(kStaticCatalogBase) + "/home_global.json");
            QNetworkReply *fb = m_net.get(makeRequest(fallbackUrl));
            connect(fb, &QNetworkReply::finished, this, [this, fb] {
                fb->deleteLater();
                if (fb->error() == QNetworkReply::NoError) {
                    const QByteArray data = fb->readAll();
                    if (!data.isEmpty()) {
                        writeCache("home_global.json", data);
                        parseAndEmitHome(data);
                        return;
                    }
                }
                emit errorOccurred(tr("Could not load catalog from Euthopiar CDN."));
            });
            return;
        }
        if (const QByteArray stale = readCache(file, 0); !stale.isEmpty()) {
            parseAndEmitHome(stale);
            return;
        }
        emit errorOccurred(tr("Could not load catalog: %1").arg(reply->errorString()));
    });
}

void CatalogClient::fetchAnimeCatalog() {
    auto parseEmit = [this](const QByteArray &data) {
        const QJsonObject root = QJsonDocument::fromJson(data).object();
        QVariantList rows;
        for (const QJsonValue &rv : root.value("rows").toArray()) {
            const QJsonObject ro = rv.toObject();
            QVariantList items;
            for (const QJsonValue &iv : ro.value("items").toArray()) {
                QVariantMap item = normalizeStaticItem(iv.toObject().toVariantMap());
                item["type"] = "anime";
                if (!item.value("id").toString().isEmpty())
                    items.append(item);
            }
            if (!items.isEmpty()) {
                rows.append(QVariantMap{
                    {"title", ro.value("title").toString()},
                    {"eyebrow", ro.value("eyebrow").toString("ANIME")},
                    {"items", items}
                });
            }
        }
        if (!rows.isEmpty())
            emit animeCatalogReady(rows);
    };

    if (const QByteArray cached = readCache("anime.json", 6 * 3600); !cached.isEmpty())
        parseEmit(cached);

    const QUrl url(QString::fromLatin1(kStaticCatalogBase) + "/anime.json");
    QNetworkReply *reply = m_net.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, parseEmit] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray data = reply->readAll();
            if (!data.isEmpty() && data.contains("\"rows\"")) {
                writeCache("anime.json", data);
                parseEmit(data);
            }
        }
    });
}

void CatalogClient::fetchTopTen() {
    auto parseList = [](const QJsonArray &arr, const QString &forcedType) {
        QVariantList out;
        for (const QJsonValue &v : arr) {
            QVariantMap m = normalizeStaticItem(v.toObject().toVariantMap());
            if (!forcedType.isEmpty())
                m["type"] = forcedType;
            if (!m.value("id").toString().isEmpty())
                out.append(m);
            if (out.size() >= 10)
                break;
        }
        return out;
    };

    auto parseEmit = [this, parseList](const QByteArray &data) {
        const QJsonObject root = QJsonDocument::fromJson(data).object();
        const QJsonObject movieByPreset = root.value("movieByPreset").toObject();
        QJsonArray movieArr = movieByPreset.value(m_region).toArray();
        if (movieArr.isEmpty())
            movieArr = movieByPreset.value("global").toArray();
        if (movieArr.isEmpty())
            movieArr = root.value("trendingAllDay").toArray();

        const QJsonObject tvByPreset = root.value("tvByPreset").toObject();
        QJsonArray tvArr = tvByPreset.value(m_region).toArray();
        if (tvArr.isEmpty())
            tvArr = tvByPreset.value("global").toArray();

        const QJsonArray animeArr = root.value("anime").toArray();

        const QVariantList movies = parseList(movieArr, {});
        const QVariantList tv = parseList(tvArr, QStringLiteral("tv"));
        const QVariantList anime = parseList(animeArr, QStringLiteral("anime"));
        if (!movies.isEmpty() || !tv.isEmpty() || !anime.isEmpty())
            emit topTenReady(movies, tv, anime);
    };

    if (const QByteArray cached = readCache("topten.json", 6 * 3600); !cached.isEmpty())
        parseEmit(cached);

    const QUrl url(QString::fromLatin1(kStaticCatalogBase) + "/topten.json");
    QNetworkReply *reply = m_net.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, parseEmit] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray data = reply->readAll();
            if (!data.isEmpty() && data.contains("movieByPreset")) {
                writeCache("topten.json", data);
                parseEmit(data);
            }
        }
    });
}

void CatalogClient::searchMulti(const QString &query, const QString &typeFilter, int year) {
    const QString trimmed = query.trimmed();
    const qint64 serial = ++m_searchSerial;
    if (m_activeSearchReply) {
        m_activeSearchReply->abort();
        m_activeSearchReply.clear();
    }
    if (trimmed.isEmpty()) {
        emit searchReady(trimmed, {});
        return;
    }

    QList<QPair<QString, QString>> params{{"query", trimmed}, {"include_adult", "false"}};
    QString endpoint = "/search/multi";
    if (typeFilter == "movie") {
        endpoint = "/search/movie";
        if (year > 1900)
            params.append({"year", QString::number(year)});
    } else if (typeFilter == "tv" || typeFilter == "anime") {
        endpoint = "/search/tv";
        if (year > 1900)
            params.append({"first_air_date_year", QString::number(year)});
    }

    QNetworkReply *reply = m_net.get(makeRequest(buildTmdbUrl(endpoint, params)));
    m_activeSearchReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, trimmed, typeFilter, year, serial] {
        if (m_activeSearchReply == reply)
            m_activeSearchReply.clear();
        reply->deleteLater();
        if (serial != m_searchSerial)
            return;
        if (reply->error() != QNetworkReply::NoError) {
            // Fall back to catalog.nuvio.tv search when using the shared proxy.
            if (m_apiKey.isEmpty() && reply->error() != QNetworkReply::OperationCanceledError) {
                searchNuvioFallback(trimmed, typeFilter, year, serial);
                return;
            }
            emit errorOccurred(tr("Search failed: %1").arg(reply->errorString()));
            emit searchReady(trimmed, {});
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        QVariantList items;
        const QString forced = (typeFilter == "movie" || typeFilter == "tv" || typeFilter == "anime")
                                   ? (typeFilter == "anime" ? "tv" : typeFilter)
                                   : QString();
        for (const QJsonValue &v : root.value("results").toArray()) {
            const QVariantMap item = normalizeTmdbItem(v.toObject().toVariantMap(), forced);
            if (item.isEmpty())
                continue;
            if (typeFilter == "anime" && item.value("type").toString() != "anime")
                continue;
            if (year > 1900 && item.value("year").toInt() != year)
                continue;
            items.append(item);
        }
        emit searchReady(trimmed, items);
    });
}

void CatalogClient::searchNuvioFallback(const QString &query, const QString &typeFilter, int year, qint64 serial) {
    const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(query));
    QStringList targets;
    if (typeFilter == "movie")
        targets << "movie";
    else if (typeFilter == "tv" || typeFilter == "anime")
        targets << "series";
    else
        targets << "movie" << "series";

    auto pending = std::make_shared<int>(targets.size());
    auto merged = std::make_shared<QVariantList>();
    auto anySuccess = std::make_shared<bool>(false);
    auto lastError = std::make_shared<QString>();

    for (const QString &kind : targets) {
        const QString catId = (kind == "movie") ? "popular-movies" : "popular-series";
        const QUrl url(QString::fromLatin1(kNuvioCatalogBase) + "/catalog/" + kind + "/" + catId + "/search=" + encoded + ".json");
        QNetworkReply *reply = m_net.get(makeRequest(url));
        connect(reply, &QNetworkReply::finished, this,
                [this, reply, query, typeFilter, year, serial, kind, pending, merged, anySuccess, lastError] {
                    reply->deleteLater();
                    if (serial != m_searchSerial)
                        return;
                    if (reply->error() == QNetworkReply::NoError) {
                        *anySuccess = true;
                        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
                        const QString forced = (kind == "movie") ? "movie" : "tv";
                        for (const QJsonValue &v : root.value("metas").toArray()) {
                            const QVariantMap item = normalizeNuvioMeta(v.toObject().toVariantMap(), forced);
                            if (item.isEmpty())
                                continue;
                            if (year > 1900 && item.value("year").toInt() != year)
                                continue;
                            merged->append(item);
                        }
                    } else {
                        *lastError = reply->errorString();
                    }
                    if (--(*pending) == 0) {
                        if (!*anySuccess && !lastError->isEmpty())
                            emit errorOccurred(tr("Search failed: %1").arg(*lastError));
                        emit searchReady(query, *merged);
                    }
                });
    }
}

void CatalogClient::fetchDetails(const QString &id, const QString &type) {
    const QString cleanId = id.trimmed();
    const bool isTv = (type == "tv" || type == "anime" || type == "tv_series" || type == "series");
    const QString endpoint = QString("/%1/%2").arg(isTv ? "tv" : "movie", cleanId);
    const QString append = isTv
                               ? "credits,images,videos,recommendations,external_ids,content_ratings"
                               : "credits,images,videos,recommendations,external_ids,release_dates";
    const QUrl url = buildTmdbUrl(endpoint, {{"append_to_response", append}, {"include_image_language", "en,null"}});

    QNetworkReply *reply = m_net.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, cleanId, type, isTv] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(tr("Could not load details: %1").arg(reply->errorString()));
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        QVariantMap d;
        d["id"] = cleanId;
        d["title"] = isTv ? obj.value("name").toString() : obj.value("title").toString();
        d["originalTitle"] = isTv ? obj.value("original_name").toString() : obj.value("original_title").toString();
        d["type"] = (type == "anime") ? "anime" : (isTv ? "tv" : "movie");
        d["overview"] = obj.value("overview").toString();
        d["tagline"] = obj.value("tagline").toString();
        const QString dateStr = isTv ? obj.value("first_air_date").toString() : obj.value("release_date").toString();
        d["year"] = dateStr.size() >= 4 ? dateStr.left(4).toInt() : 0;
        d["releaseDate"] = dateStr;
        const double vote = obj.value("vote_average").toDouble();
        d["rating"] = vote > 0.0 ? QString::number(vote, 'f', 1) : QString();
        d["posterUrl"] = imageUrl(obj.value("poster_path").toString(), "w500");
        d["backdropUrl"] = imageUrl(obj.value("backdrop_path").toString(), "w1280");
        d["originalLanguage"] = obj.value("original_language").toString();
        d["status"] = obj.value("status").toString();
        d["runtime"] = obj.value("runtime").toInt();
        d["seasonCount"] = obj.value("number_of_seasons").toInt();
        d["episodeCount"] = obj.value("number_of_episodes").toInt();

        const QJsonObject extIds = obj.value("external_ids").toObject();
        QString imdbId = obj.value("imdb_id").toString();
        if (imdbId.isEmpty())
            imdbId = extIds.value("imdb_id").toString();
        d["imdbId"] = imdbId;

        QStringList genres;
        for (const QJsonValue &g : obj.value("genres").toArray())
            genres << g.toObject().value("name").toString();
        d["genres"] = genres;

        // Best English transparent logo
        QString logoUrl;
        for (const QJsonValue &lv : obj.value("images").toObject().value("logos").toArray()) {
            const QJsonObject lo = lv.toObject();
            const QString lang = lo.value("iso_639_1").toString();
            const QString path = lo.value("file_path").toString();
            if (!path.isEmpty() && (lang == "en" || logoUrl.isEmpty())) {
                logoUrl = imageUrl(path, "w500");
                if (lang == "en")
                    break;
            }
        }
        d["logoUrl"] = logoUrl;

        // Content rating (US fallback first available)
        QString cert;
        if (isTv) {
            for (const QJsonValue &rv : obj.value("content_ratings").toObject().value("results").toArray()) {
                const QJsonObject ro = rv.toObject();
                const QString r = ro.value("rating").toString();
                if (!r.isEmpty() && (ro.value("iso_3166_1").toString() == "US" || cert.isEmpty())) {
                    cert = r;
                    if (ro.value("iso_3166_1").toString() == "US")
                        break;
                }
            }
        } else {
            for (const QJsonValue &rv : obj.value("release_dates").toObject().value("results").toArray()) {
                const QJsonObject ro = rv.toObject();
                const QString iso = ro.value("iso_3166_1").toString();
                for (const QJsonValue &rd : ro.value("release_dates").toArray()) {
                    const QString c = rd.toObject().value("certification").toString();
                    if (!c.isEmpty() && (iso == "US" || cert.isEmpty())) {
                        cert = c;
                        break;
                    }
                }
                if (!cert.isEmpty() && iso == "US")
                    break;
            }
        }
        d["contentRating"] = cert;

        // Cast
        QVariantList cast;
        for (const QJsonValue &cv : obj.value("credits").toObject().value("cast").toArray()) {
            const QJsonObject co = cv.toObject();
            cast.append(QVariantMap{
                {"name", co.value("name").toString()},
                {"character", co.value("character").toString()},
                {"profileUrl", imageUrl(co.value("profile_path").toString(), "w185")}
            });
            if (cast.size() >= 18)
                break;
        }
        d["cast"] = cast;

        // Trailer key (prefer official YouTube trailer)
        QString trailerKey;
        for (const QJsonValue &vv : obj.value("videos").toObject().value("results").toArray()) {
            const QJsonObject vo = vv.toObject();
            if (vo.value("site").toString() != "YouTube")
                continue;
            const QString key = vo.value("key").toString();
            const QString vType = vo.value("type").toString();
            if (!key.isEmpty() && (vType == "Trailer" || trailerKey.isEmpty())) {
                trailerKey = key;
                if (vType == "Trailer" && vo.value("official").toBool())
                    break;
            }
        }
        d["trailerKey"] = trailerKey;

        // Seasons
        QVariantList seasons;
        for (const QJsonValue &sv : obj.value("seasons").toArray()) {
            const QJsonObject so = sv.toObject();
            const int sNum = so.value("season_number").toInt();
            if (sNum <= 0)
                continue;
            seasons.append(QVariantMap{
                {"seasonNumber", sNum},
                {"name", so.value("name").toString()},
                {"episodeCount", so.value("episode_count").toInt()},
                {"airDate", so.value("air_date").toString()}
            });
        }
        d["seasons"] = seasons;

        // Recommendations
        QVariantList recs;
        for (const QJsonValue &rv : obj.value("recommendations").toObject().value("results").toArray()) {
            const QVariantMap item = normalizeTmdbItem(rv.toObject().toVariantMap(), isTv ? "tv" : "movie");
            if (!item.isEmpty())
                recs.append(item);
            if (recs.size() >= 16)
                break;
        }
        d["recommendations"] = recs;

        emit detailsReady(d);
    });
}

void CatalogClient::fetchSeasonEpisodes(const QString &id, int seasonNumber) {
    const QString cleanId = id.trimmed();
    const QUrl url = buildTmdbUrl(QString("/tv/%1/season/%2").arg(cleanId).arg(seasonNumber));
    QNetworkReply *reply = m_net.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, cleanId, seasonNumber] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit seasonReady(cleanId, seasonNumber, {});
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        QVariantList eps;
        for (const QJsonValue &ev : obj.value("episodes").toArray()) {
            const QJsonObject eo = ev.toObject();
            eps.append(QVariantMap{
                {"season", eo.value("season_number").toInt(seasonNumber)},
                {"episode", eo.value("episode_number").toInt()},
                {"name", eo.value("name").toString()},
                {"overview", eo.value("overview").toString()},
                {"airDate", eo.value("air_date").toString()},
                {"runtime", eo.value("runtime").toInt()},
                {"stillUrl", imageUrl(eo.value("still_path").toString(), "w300")},
                {"rating", eo.value("vote_average").toDouble() > 0.0
                               ? QString::number(eo.value("vote_average").toDouble(), 'f', 1)
                               : QString()}
            });
        }
        emit seasonReady(cleanId, seasonNumber, eps);
    });
}

void CatalogClient::discover(const QString &mediaType, int genreId, int year, const QString &sortBy) {
    const bool isTv = (mediaType == "tv" || mediaType == "anime");
    const QString endpoint = isTv ? "/discover/tv" : "/discover/movie";
    QString effectiveSort = sortBy.isEmpty() ? QStringLiteral("popularity.desc") : sortBy;
    // TMDB /discover/tv ignores primary_release_date.desc and expects first_air_date.desc.
    if (isTv && effectiveSort == "primary_release_date.desc")
        effectiveSort = QStringLiteral("first_air_date.desc");
    QList<QPair<QString, QString>> params{
        {"sort_by", effectiveSort},
        {"include_adult", "false"},
        {"page", "1"}
    };
    if (mediaType == "anime") {
        params.append(qMakePair(QStringLiteral("with_genres"), genreId > 0 ? QString("16,%1").arg(genreId) : QStringLiteral("16")));
        params.append(qMakePair(QStringLiteral("with_original_language"), QStringLiteral("ja")));
    } else if (genreId > 0) {
        params.append(qMakePair(QStringLiteral("with_genres"), QString::number(genreId)));
    }
    if (year > 1900) {
        params.append(qMakePair(isTv ? QStringLiteral("first_air_date_year") : QStringLiteral("primary_release_year"), QString::number(year)));
    }

    QNetworkReply *reply = m_net.get(makeRequest(buildTmdbUrl(endpoint, params)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, mediaType] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit discoverReady({});
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        QVariantList items;
        for (const QJsonValue &v : root.value("results").toArray()) {
            const QVariantMap item = normalizeTmdbItem(v.toObject().toVariantMap(), mediaType);
            if (!item.isEmpty())
                items.append(item);
        }
        emit discoverReady(items);
    });
}
