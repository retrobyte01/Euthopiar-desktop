#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// Asynchronous client for Euthopiar's static curated catalogs and TMDB
// metadata proxy (euthopiar-vault worker, with catalog.nuvio.tv search fallback,
// or api.themoviedb.org/3 with user key).
class CatalogClient : public QObject {
    Q_OBJECT

public:
    explicit CatalogClient(QObject *parent = nullptr);

    void setTmdbApiKey(const QString &apiKey);
    void setRegionPreset(const QString &region);
    void setCacheDir(const QString &cacheDir);

    void fetchHomeCatalog(bool forceRefresh = false);
    void fetchAnimeCatalog();
    void fetchTopTen();
    void searchMulti(const QString &query, const QString &typeFilter = "all", int year = 0);
    void fetchDetails(const QString &id, const QString &type);
    void fetchSeasonEpisodes(const QString &id, int seasonNumber);
    void discover(const QString &mediaType, int genreId, int year, const QString &sortBy);

    static QVariantMap normalizeStaticItem(const QVariantMap &raw);
    static QVariantMap normalizeTmdbItem(const QVariantMap &raw, const QString &forcedType = {});
    static QVariantMap normalizeNuvioMeta(const QVariantMap &raw, const QString &forcedType = {});

signals:
    void homeCatalogReady(const QVariantList &rows, const QVariantList &heroItems);
    void animeCatalogReady(const QVariantList &rows);
    void topTenReady(const QVariantList &movies, const QVariantList &tv, const QVariantList &anime);
    void searchReady(const QString &query, const QVariantList &items);
    void detailsReady(const QVariantMap &details);
    void seasonReady(const QString &id, int seasonNumber, const QVariantList &episodes);
    void discoverReady(const QVariantList &items);
    void errorOccurred(const QString &message);

private:
    QString tmdbBaseUrl() const;
    QUrl buildTmdbUrl(const QString &path, const QList<QPair<QString, QString>> &queryItems = {}) const;
    QByteArray readCache(const QString &key, qint64 maxAgeSec) const;
    void writeCache(const QString &key, const QByteArray &data) const;
    void parseAndEmitHome(const QByteArray &data);

    void searchNuvioFallback(const QString &query, const QString &typeFilter, int year, qint64 serial);

    QNetworkAccessManager m_net;
    QPointer<QNetworkReply> m_activeSearchReply;
    QString m_apiKey;
    QString m_region = "global";
    QString m_cacheDir;
    qint64 m_searchSerial = 0;
};
