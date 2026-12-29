#include "cloudsync.h"
#include "store.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>

namespace {

constexpr const char *kGoogleAuthEndpoint = "https://accounts.google.com/o/oauth2/v2/auth";
constexpr const char *kGoogleTokenEndpoint = "https://oauth2.googleapis.com/token";
constexpr const char *kGoogleUserInfoEndpoint = "https://openidconnect.googleapis.com/v1/userinfo";

QString normalizeBaseUrl(const QString &raw) {
    QString s = raw.trimmed();
    while (s.endsWith('/'))
        s.chop(1);
    if (!s.isEmpty() && !s.startsWith("http://") && !s.startsWith("https://"))
        s = "https://" + s;
    return s;
}

bool openUrlInBrowser(const QUrl &url) {
    if (QDesktopServices::openUrl(url))
        return true;
#ifdef Q_OS_UNIX
    const QString s = url.toString();
    return QProcess::startDetached("xdg-open", {s}) || QProcess::startDetached("gio", {"open", s});
#else
    return false;
#endif
}

QByteArray httpHtmlResponse(const QString &title, const QString &body) {
    const QByteArray html = QString(
        "<!doctype html><html><head><meta charset='utf-8'><title>%1</title>"
        "<style>body{background:#09090d;color:#fff;font-family:system-ui,sans-serif;"
        "display:flex;align-items:center;justify-content:center;height:100vh;margin:0;}"
        ".card{background:#15151e;border:1px solid #ffffff22;border-radius:16px;"
        "padding:32px 40px;max-width:440px;text-align:center;}"
        "h1{margin:0 0 12px;font-size:22px;}p{color:#b8b8c4;line-height:1.5;margin:0;}</style>"
        "</head><body><div class='card'><h1>%1</h1><p>%2</p></div></body></html>")
        .arg(title.toHtmlEscaped(), body.toHtmlEscaped())
        .toUtf8();
    return "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: "
           + QByteArray::number(html.size())
           + "\r\nConnection: close\r\n\r\n"
           + html;
}

QString normalizeMediaTypeToCloud(const QString &t) {
    const QString l = t.trimmed().toLower();
    if (l == "tv" || l == "tv_series" || l == "series")
        return "TV_SERIES";
    if (l == "anime")
        return "ANIME";
    return "MOVIE";
}

QString normalizeMediaTypeFromCloud(const QString &t) {
    const QString l = t.trimmed().toLower();
    if (l == "tv_series" || l == "tv" || l == "series")
        return "tv";
    if (l == "anime")
        return "anime";
    return "movie";
}

} // namespace

CloudSync::CloudSync(Store *store, QObject *parent)
    : QObject(parent)
    , m_store(store) {
    loadSession();
}

CloudSync::~CloudSync() {
    cancelSignIn();
}

bool CloudSync::hasSupabaseConfig() const {
    if (!m_store)
        return false;
    return !m_store->setting("supabaseUrl").toString().trimmed().isEmpty()
           && !m_store->setting("supabaseAnonKey").toString().trimmed().isEmpty();
}

bool CloudSync::hasGoogleConfig() const {
    if (!m_store)
        return false;
    return !m_store->setting("googleClientId").toString().trimmed().isEmpty();
}

bool CloudSync::isConfigured() const {
    return hasSupabaseConfig() || hasGoogleConfig();
}

QByteArray CloudSync::randomUrlSafe(int bytes) {
    QByteArray raw(bytes, '\0');
    auto *rng = QRandomGenerator::system();
    for (int i = 0; i < bytes; ++i)
        raw[i] = static_cast<char>(rng->bounded(256));
    return raw.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QString CloudSync::pkceChallenge(const QString &verifier) {
    const QByteArray digest = QCryptographicHash::hash(verifier.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString CloudSync::sessionFilePath() const {
    return m_store ? m_store->dataDir() + "/sync_session.json" : QString();
}

void CloudSync::loadSession() {
    const QString path = sessionFilePath();
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    m_provider = obj.value("provider").toString();
    m_accessToken = obj.value("accessToken").toString();
    m_refreshToken = obj.value("refreshToken").toString();
    m_expiresAtSec = obj.value("expiresAtSec").toInteger();
    m_userId = obj.value("userId").toString();
    m_email = obj.value("email").toString();
    m_displayName = obj.value("displayName").toString();
    m_avatarUrl = obj.value("avatarUrl").toString();
    m_lastSyncedText = obj.value("lastSyncedText").toString();
}

void CloudSync::saveSession() const {
    const QString path = sessionFilePath();
    if (path.isEmpty())
        return;
    QJsonObject obj{
        {"provider", m_provider},
        {"accessToken", m_accessToken},
        {"refreshToken", m_refreshToken},
        {"expiresAtSec", m_expiresAtSec},
        {"userId", m_userId},
        {"email", m_email},
        {"displayName", m_displayName},
        {"avatarUrl", m_avatarUrl},
        {"lastSyncedText", m_lastSyncedText}
    };
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
        if (file.commit())
            QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    }
}

void CloudSync::clearSession() {
    m_provider.clear();
    m_accessToken.clear();
    m_refreshToken.clear();
    m_expiresAtSec = 0;
    m_userId.clear();
    m_email.clear();
    m_displayName.clear();
    m_avatarUrl.clear();
    m_lastSyncedText.clear();
    const QString path = sessionFilePath();
    if (!path.isEmpty())
        QFile::remove(path);
}

void CloudSync::setBusy(bool busy) {
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit stateChanged();
}

void CloudSync::setError(const QString &error) {
    m_lastError = error;
    emit stateChanged();
    if (!error.isEmpty())
        emit syncMessage(error);
}

void CloudSync::markSyncedNow() {
    m_lastSyncedText = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm");
    saveSession();
    emit stateChanged();
}

void CloudSync::cancelSignIn() {
    if (m_callbackServer) {
        m_callbackServer->close();
        m_callbackServer->deleteLater();
        m_callbackServer = nullptr;
    }
    m_codeVerifier.clear();
    m_oauthState.clear();
    m_redirectUri.clear();
    m_pendingMode.clear();
    if (m_busy)
        setBusy(false);
}

void CloudSync::startGoogleSignIn() {
    if (!isConfigured()) {
        setError(tr("Add your Supabase URL & Anon Key (or Google OAuth Client ID) in Settings first."));
        return;
    }

    cancelSignIn();
    m_lastError.clear();

    m_callbackServer = new QTcpServer(this);
    if (!m_callbackServer->listen(QHostAddress::LocalHost, 0)) {
        setError(tr("Could not start local sign-in callback server."));
        cancelSignIn();
        return;
    }

    const quint16 port = m_callbackServer->serverPort();
    m_redirectUri = QString("http://127.0.0.1:%1/callback").arg(port);
    m_codeVerifier = QString::fromLatin1(randomUrlSafe(48));
    m_oauthState = QString::fromLatin1(randomUrlSafe(18));
    const QString challenge = pkceChallenge(m_codeVerifier);

    connect(m_callbackServer, &QTcpServer::newConnection, this, [this] {
        while (m_callbackServer && m_callbackServer->hasPendingConnections())
            handleCallbackConnection(m_callbackServer->nextPendingConnection());
    });

    QUrl authUrl;
    QUrlQuery q;
    if (hasSupabaseConfig()) {
        m_pendingMode = "supabase";
        const QString base = normalizeBaseUrl(m_store->setting("supabaseUrl").toString());
        authUrl = QUrl(base + "/auth/v1/authorize");
        q.addQueryItem("provider", "google");
        q.addQueryItem("redirect_to", m_redirectUri);
        q.addQueryItem("code_challenge", challenge);
        q.addQueryItem("code_challenge_method", "s256");
    } else {
        m_pendingMode = "google";
        authUrl = QUrl(QString::fromLatin1(kGoogleAuthEndpoint));
        q.addQueryItem("client_id", m_store->setting("googleClientId").toString().trimmed());
        q.addQueryItem("redirect_uri", m_redirectUri);
        q.addQueryItem("response_type", "code");
        q.addQueryItem("scope", "openid email profile");
        q.addQueryItem("code_challenge", challenge);
        q.addQueryItem("code_challenge_method", "S256");
        q.addQueryItem("state", m_oauthState);
        q.addQueryItem("access_type", "offline");
        q.addQueryItem("prompt", "select_account");
    }
    authUrl.setQuery(q);

    setBusy(true);
    emit syncMessage(tr("Opening browser for Google Sign-In…"));
    if (!openUrlInBrowser(authUrl)) {
        setError(tr("Could not open system browser for Google Sign-In."));
        cancelSignIn();
    }
}

void CloudSync::handleCallbackConnection(QTcpSocket *socket) {
    connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
        const QByteArray raw = socket->readAll();
        const QList<QByteArray> lines = raw.split('\n');
        if (lines.isEmpty())
            return;
        const QList<QByteArray> parts = lines.first().trimmed().split(' ');
        if (parts.size() < 2)
            return;
        const QUrl reqUrl("http://127.0.0.1" + QString::fromUtf8(parts[1]));
        if (reqUrl.path() != "/callback") {
            socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
            socket->flush();
            socket->disconnectFromHost();
            return;
        }

        const QUrlQuery q(reqUrl);
        const QString err = q.queryItemValue("error");
        const QString code = q.queryItemValue("code");
        const QString state = q.queryItemValue("state");

        if (!err.isEmpty() || code.isEmpty()) {
            socket->write(httpHtmlResponse(tr("Sign-In Failed"), tr("Google Sign-In was cancelled or denied. You can close this tab.")));
            socket->flush();
            socket->disconnectFromHost();
            setError(err.isEmpty() ? tr("Google Sign-In did not return a code.") : tr("Sign-in error: %1").arg(err));
            cancelSignIn();
            return;
        }

        if (m_pendingMode == "google" && state != m_oauthState) {
            socket->write(httpHtmlResponse(tr("Sign-In Failed"), tr("OAuth state mismatch. Please try again.")));
            socket->flush();
            socket->disconnectFromHost();
            setError(tr("OAuth state verification failed."));
            cancelSignIn();
            return;
        }

        socket->write(httpHtmlResponse(tr("Signed in to Euthopiar"), tr("Google Sign-In succeeded. You can close this browser tab and return to Euthopiar.")));
        socket->flush();
        socket->disconnectFromHost();

        const QString mode = m_pendingMode;
        if (m_callbackServer) {
            m_callbackServer->close();
            m_callbackServer->deleteLater();
            m_callbackServer = nullptr;
        }

        if (mode == "supabase")
            exchangeSupabaseCode(code);
        else
            exchangeGoogleCode(code);
    });
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
}

void CloudSync::exchangeSupabaseCode(const QString &code) {
    const QString base = normalizeBaseUrl(m_store->setting("supabaseUrl").toString());
    const QString url = base + "/auth/v1/token?grant_type=pkce";
    const QString anon = m_store->setting("supabaseAnonKey").toString().trimmed();

    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("apikey", anon.toUtf8());
    req.setTransferTimeout(15000);

    const QJsonObject payload{
        {"auth_code", code},
        {"code_verifier", m_codeVerifier}
    };
    QNetworkReply *reply = m_net.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_codeVerifier.clear();
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Supabase sign-in failed: %1").arg(reply->errorString()));
            setBusy(false);
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonObject user = obj.value("user").toObject();
        const QJsonObject meta = user.value("user_metadata").toObject();
        m_provider = "supabase";
        m_accessToken = obj.value("access_token").toString();
        m_refreshToken = obj.value("refresh_token").toString();
        m_expiresAtSec = QDateTime::currentSecsSinceEpoch() + obj.value("expires_in").toInteger(3600);
        m_userId = user.value("id").toString();
        m_email = user.value("email").toString();
        m_displayName = meta.value("full_name").toString(meta.value("name").toString(m_email.section('@', 0, 0)));
        m_avatarUrl = meta.value("avatar_url").toString(meta.value("picture").toString());
        m_lastError.clear();
        saveSession();
        emit stateChanged();
        emit syncMessage(tr("Signed in as %1.").arg(m_displayName.isEmpty() ? m_email : m_displayName));
        performSupabaseSync();
    });
}

void CloudSync::exchangeGoogleCode(const QString &code) {
    QNetworkRequest req{QUrl(QString::fromLatin1(kGoogleTokenEndpoint))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    req.setTransferTimeout(15000);

    QUrlQuery form;
    form.addQueryItem("client_id", m_store->setting("googleClientId").toString().trimmed());
    const QString secret = m_store->setting("googleClientSecret").toString().trimmed();
    if (!secret.isEmpty())
        form.addQueryItem("client_secret", secret);
    form.addQueryItem("code", code);
    form.addQueryItem("code_verifier", m_codeVerifier);
    form.addQueryItem("grant_type", "authorization_code");
    form.addQueryItem("redirect_uri", m_redirectUri);

    QNetworkReply *reply = m_net.post(req, form.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_codeVerifier.clear();
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Google token exchange failed: %1").arg(reply->errorString()));
            setBusy(false);
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        m_provider = "google";
        m_accessToken = obj.value("access_token").toString();
        m_refreshToken = obj.value("refresh_token").toString();
        m_expiresAtSec = QDateTime::currentSecsSinceEpoch() + obj.value("expires_in").toInteger(3600);
        fetchGoogleUserInfo(m_accessToken);
    });
}

void CloudSync::fetchGoogleUserInfo(const QString &accessToken) {
    QNetworkRequest req{QUrl(QString::fromLatin1(kGoogleUserInfoEndpoint))};
    req.setRawHeader("Authorization", "Bearer " + accessToken.toUtf8());
    req.setTransferTimeout(12000);

    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Could not read Google profile: %1").arg(reply->errorString()));
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        m_userId = obj.value("sub").toString();
        m_email = obj.value("email").toString();
        m_displayName = obj.value("name").toString(m_email.section('@', 0, 0));
        m_avatarUrl = obj.value("picture").toString();
        m_lastError.clear();
        saveSession();
        emit stateChanged();
        emit syncMessage(tr("Signed in with Google as %1.").arg(m_displayName.isEmpty() ? m_email : m_displayName));
    });
}

void CloudSync::refreshSupabaseToken(std::function<void(bool)> done) {
    if (m_refreshToken.isEmpty() || !hasSupabaseConfig()) {
        done(false);
        return;
    }
    const QString base = normalizeBaseUrl(m_store->setting("supabaseUrl").toString());
    const QString url = base + "/auth/v1/token?grant_type=refresh_token";
    const QString anon = m_store->setting("supabaseAnonKey").toString().trimmed();

    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("apikey", anon.toUtf8());
    req.setTransferTimeout(15000);

    const QJsonObject payload{{"refresh_token", m_refreshToken}};
    QNetworkReply *reply = m_net.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            done(false);
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        m_accessToken = obj.value("access_token").toString();
        if (!obj.value("refresh_token").toString().isEmpty())
            m_refreshToken = obj.value("refresh_token").toString();
        m_expiresAtSec = QDateTime::currentSecsSinceEpoch() + obj.value("expires_in").toInteger(3600);
        saveSession();
        done(!m_accessToken.isEmpty());
    });
}

void CloudSync::signOut() {
    cancelSignIn();
    if (m_provider == "supabase" && hasSupabaseConfig() && !m_accessToken.isEmpty()) {
        const QString base = normalizeBaseUrl(m_store->setting("supabaseUrl").toString());
        const QString url = base + "/auth/v1/logout";
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setRawHeader("apikey", m_store->setting("supabaseAnonKey").toString().trimmed().toUtf8());
        req.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        QNetworkReply *reply = m_net.post(req, "{}");
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    }
    clearSession();
    m_lastError.clear();
    emit stateChanged();
    emit syncMessage(tr("Signed out."));
}

void CloudSync::syncNow() {
    if (!isSignedIn()) {
        setError(tr("Sign in with Google first to sync."));
        return;
    }
    if (m_provider != "supabase" || !hasSupabaseConfig()) {
        emit syncMessage(tr("Google account signed in. Add Supabase URL & Anon Key to enable cloud library sync."));
        return;
    }
    if (m_busy)
        return;
    setBusy(true);
    m_lastError.clear();

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (m_expiresAtSec > 0 && now + 60 >= m_expiresAtSec) {
        refreshSupabaseToken([this](bool ok) {
            if (!ok) {
                setBusy(false);
                setError(tr("Session expired. Please sign in with Google again."));
                return;
            }
            performSupabaseSync();
        });
        return;
    }
    performSupabaseSync();
}

void CloudSync::performSupabaseSync() {
    const QString base = normalizeBaseUrl(m_store->setting("supabaseUrl").toString());
    const QString anon = m_store->setting("supabaseAnonKey").toString().trimmed();

    auto authReq = [this, &anon](const QUrl &url, const QByteArray &prefer = {}) {
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setRawHeader("apikey", anon.toUtf8());
        req.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        if (!prefer.isEmpty())
            req.setRawHeader("Prefer", prefer);
        req.setTransferTimeout(15000);
        return req;
    };

    m_syncHadError = false;
    m_pushPending = 0;

    // 1. Upsert account record
    {
        QJsonObject acc{
            {"user_id", m_userId},
            {"email", m_email},
            {"display_name", m_displayName},
            {"avatar_url", m_avatarUrl},
            {"active_profile_id", "default_user"},
            {"client_updated_at_ms", QDateTime::currentMSecsSinceEpoch()}
        };
        ++m_pushPending;
        QNetworkReply *r = m_net.post(
            authReq(QUrl(base + "/rest/v1/user_accounts?on_conflict=user_id"), "resolution=merge-duplicates"),
            QJsonDocument(acc).toJson(QJsonDocument::Compact));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            if (r->error() != QNetworkReply::NoError)
                m_syncHadError = true;
            if (--m_pushPending == 0)
                pullSupabaseTables(3);
        });
    }

    // 2. Push watchlist / library
    const QVariantList lib = m_store->libraryItems("all");
    if (!lib.isEmpty()) {
        QJsonArray arr;
        for (const QVariant &v : lib) {
            const QVariantMap m = v.toMap();
            const QString status = m.value("completed").toBool()
                                       ? "COMPLETED"
                                       : (m.value("favorites").toBool() ? "FAVORITE" : "TO_BE_WATCHED");
            arr.append(QJsonObject{
                {"user_id", m_userId},
                {"profile_id", "default_user"},
                {"media_id", m.value("id").toString()},
                {"title", m.value("title").toString()},
                {"poster_url", m.value("posterUrl").toString()},
                {"backdrop_url", m.value("backdropUrl").toString()},
                {"media_type", normalizeMediaTypeToCloud(m.value("type").toString())},
                {"rating", m.value("rating").toString().toDouble()},
                {"release_year", m.value("year").toInt()},
                {"status", status},
                {"is_deleted", false},
                {"added_timestamp", m.value("addedAt").toLongLong() * 1000},
                {"client_updated_at_ms", m.value("updatedAt").toLongLong() * 1000}
            });
        }
        ++m_pushPending;
        QNetworkReply *r = m_net.post(
            authReq(QUrl(base + "/rest/v1/watchlist?on_conflict=user_id,profile_id,media_id"), "resolution=merge-duplicates"),
            QJsonDocument(arr).toJson(QJsonDocument::Compact));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            if (r->error() != QNetworkReply::NoError)
                m_syncHadError = true;
            if (--m_pushPending == 0)
                pullSupabaseTables(3);
        });
    }

    // 3. Push playback history
    const QVariantList hist = m_store->historyItems();
    if (!hist.isEmpty()) {
        QJsonArray arr;
        for (int i = 0; i < hist.size() && i < 100; ++i) {
            const QVariantMap m = hist[i].toMap();
            arr.append(QJsonObject{
                {"user_id", m_userId},
                {"profile_id", "default_user"},
                {"provider", "tmdb"},
                {"media_id", m.value("id").toString()},
                {"title", m.value("title").toString()},
                {"season_number", m.value("season").toInt()},
                {"episode_number", m.value("episode").toInt()},
                {"poster_url", m.value("posterUrl").toString()},
                {"backdrop_url", m.value("backdropUrl").toString()},
                {"current_position_ms", static_cast<qint64>(m.value("positionSec").toDouble() * 1000.0)},
                {"duration_ms", static_cast<qint64>(m.value("durationSec").toDouble() * 1000.0)},
                {"is_completed", m.value("completed").toBool()},
                {"is_dismissed", false},
                {"is_deleted", false},
                {"media_type", normalizeMediaTypeToCloud(m.value("type").toString())},
                {"last_watched_timestamp", m.value("updatedAt").toLongLong() * 1000}
            });
        }
        ++m_pushPending;
        QNetworkReply *r = m_net.post(
            authReq(QUrl(base + "/rest/v1/playback_history?on_conflict=user_id,profile_id,media_id,season_number,episode_number"),
                    "resolution=merge-duplicates"),
            QJsonDocument(arr).toJson(QJsonDocument::Compact));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            if (r->error() != QNetworkReply::NoError)
                m_syncHadError = true;
            if (--m_pushPending == 0)
                pullSupabaseTables(3);
        });
    }
}

void CloudSync::pullSupabaseTables(int remainingCounter) {
    const QString base = normalizeBaseUrl(m_store->setting("supabaseUrl").toString());
    const QString anon = m_store->setting("supabaseAnonKey").toString().trimmed();

    auto authGet = [this, &anon](const QUrl &url) {
        QNetworkRequest req(url);
        req.setRawHeader("apikey", anon.toUtf8());
        req.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        req.setTransferTimeout(15000);
        return m_net.get(req);
    };

    m_pullPending = remainingCounter;
    auto finishOne = [this] {
        if (--m_pullPending <= 0) {
            setBusy(false);
            if (m_syncHadError) {
                setError(tr("Sync completed with some server errors. Check your Supabase schema & URL."));
            } else {
                markSyncedNow();
                emit dataMerged();
                emit syncMessage(tr("Cloud sync complete."));
            }
        }
    };

    const QString encUser = QString::fromLatin1(QUrl::toPercentEncoding(m_userId));

    // Pull watchlist
    QNetworkReply *wl = authGet(QUrl(base + "/rest/v1/watchlist?user_id=eq." + encUser + "&is_deleted=eq.false"));
    connect(wl, &QNetworkReply::finished, this, [this, wl, finishOne] {
        wl->deleteLater();
        if (wl->error() == QNetworkReply::NoError) {
            const QJsonArray arr = QJsonDocument::fromJson(wl->readAll()).array();
            for (const QJsonValue &v : arr) {
                const QJsonObject o = v.toObject();
                const QString id = o.value("media_id").toString();
                const QString type = normalizeMediaTypeFromCloud(o.value("media_type").toString());
                if (id.isEmpty())
                    continue;
                const QVariantMap item{
                    {"id", id},
                    {"title", o.value("title").toString()},
                    {"type", type},
                    {"year", o.value("release_year").toInt()},
                    {"rating", o.value("rating").toDouble() > 0.0 ? QString::number(o.value("rating").toDouble(), 'f', 1) : QString()},
                    {"posterUrl", o.value("poster_url").toString()},
                    {"backdropUrl", o.value("backdrop_url").toString()}
                };
                const QString status = o.value("status").toString().toUpper();
                if (status == "COMPLETED" && !m_store->isInBucket(id, type, "completed"))
                    m_store->toggleBucket(item, "completed");
                else if (status == "FAVORITE" && !m_store->isInBucket(id, type, "favorites"))
                    m_store->toggleBucket(item, "favorites");
                else if (!m_store->isInBucket(id, type, "watchlist"))
                    m_store->toggleBucket(item, "watchlist");
            }
        } else {
            m_syncHadError = true;
        }
        finishOne();
    });

    // Pull playback history
    QNetworkReply *ph = authGet(QUrl(base + "/rest/v1/playback_history?user_id=eq." + encUser + "&is_deleted=eq.false"));
    connect(ph, &QNetworkReply::finished, this, [this, ph, finishOne] {
        ph->deleteLater();
        if (ph->error() == QNetworkReply::NoError) {
            const QJsonArray arr = QJsonDocument::fromJson(ph->readAll()).array();
            for (const QJsonValue &v : arr) {
                const QJsonObject o = v.toObject();
                const QString id = o.value("media_id").toString();
                const QString type = normalizeMediaTypeFromCloud(o.value("media_type").toString());
                const int s = o.value("season_number").toInt();
                const int e = o.value("episode_number").toInt();
                const double posSec = o.value("current_position_ms").toDouble() / 1000.0;
                const double durSec = o.value("duration_ms").toDouble() / 1000.0;
                const qint64 remoteTs = o.value("last_watched_timestamp").toInteger() / 1000;
                const QVariantMap local = m_store->progressFor(id, type, s, e);
                if (local.isEmpty() || remoteTs > local.value("updatedAt").toLongLong()) {
                    const QVariantMap item{
                        {"id", id},
                        {"title", o.value("title").toString()},
                        {"type", type},
                        {"posterUrl", o.value("poster_url").toString()},
                        {"backdropUrl", o.value("backdrop_url").toString()}
                    };
                    m_store->recordProgress(item, s, e, posSec, durSec, o.value("is_completed").toBool());
                }
            }
        } else {
            m_syncHadError = true;
        }
        finishOne();
    });

    // Pull playlists
    QNetworkReply *pl = authGet(QUrl(base + "/rest/v1/user_playlists?user_id=eq." + encUser + "&is_deleted=eq.false"));
    connect(pl, &QNetworkReply::finished, this, [this, pl, finishOne] {
        pl->deleteLater();
        if (pl->error() == QNetworkReply::NoError) {
            const QJsonArray arr = QJsonDocument::fromJson(pl->readAll()).array();
            const QVariantList existing = m_store->playlists();
            for (const QJsonValue &v : arr) {
                const QJsonObject o = v.toObject();
                const QString title = o.value("title").toString().trimmed();
                if (title.isEmpty())
                    continue;
                bool exists = false;
                for (const QVariant &ev : existing) {
                    if (ev.toMap().value("name").toString().compare(title, Qt::CaseInsensitive) == 0) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    const QString newId = m_store->createPlaylist(title);
                    const QJsonValue itemsVal = o.value("items_json");
                    const QJsonArray itemsArr = itemsVal.isArray()
                                                    ? itemsVal.toArray()
                                                    : QJsonDocument::fromJson(itemsVal.toString().toUtf8()).array();
                    for (const QJsonValue &iv : itemsArr) {
                        if (iv.isObject())
                            m_store->addToPlaylist(newId, iv.toObject().toVariantMap());
                    }
                }
            }
        } else {
            m_syncHadError = true;
        }
        finishOne();
    });
}

bool CloudSync::exportBackup(const QString &filePath) const {
    if (!m_store || filePath.trimmed().isEmpty())
        return false;
    QString target = filePath.trimmed();
    if (target.startsWith("file://"))
        target = QUrl(target).toLocalFile();
    QDir().mkpath(QFileInfo(target).absolutePath());

    QJsonObject backup{
        {"version", 1},
        {"exportedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"library", QJsonArray::fromVariantList(m_store->libraryItems("all"))},
        {"history", QJsonArray::fromVariantList(m_store->historyItems())},
        {"playlists", QJsonArray::fromVariantList(m_store->playlists())},
        {"settings", QJsonObject::fromVariantMap(m_store->settings())}
    };
    QSaveFile file(target);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray bytes = QJsonDocument(backup).toJson(QJsonDocument::Indented);
    return file.write(bytes) == bytes.size() && file.commit();
}

bool CloudSync::importBackup(const QString &filePath) {
    if (!m_store || filePath.trimmed().isEmpty())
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
        if (m.value("watchlist").toBool() && !m_store->isInBucket(id, type, "watchlist"))
            m_store->toggleBucket(m, "watchlist");
        if (m.value("favorites").toBool() && !m_store->isInBucket(id, type, "favorites"))
            m_store->toggleBucket(m, "favorites");
        if (m.value("completed").toBool() && !m_store->isInBucket(id, type, "completed"))
            m_store->toggleBucket(m, "completed");
    }
    for (const QJsonValue &v : backup.value("history").toArray()) {
        const QVariantMap m = v.toObject().toVariantMap();
        m_store->recordProgress(m, m.value("season").toInt(), m.value("episode").toInt(),
                                m.value("positionSec").toDouble(), m.value("durationSec").toDouble(),
                                m.value("completed").toBool());
    }
    for (const QJsonValue &v : backup.value("playlists").toArray()) {
        const QJsonObject pl = v.toObject();
        const QString name = pl.value("name").toString().trimmed();
        if (name.isEmpty())
            continue;
        const QString pid = m_store->createPlaylist(name);
        for (const QJsonValue &iv : pl.value("items").toArray())
            m_store->addToPlaylist(pid, iv.toObject().toVariantMap());
    }
    emit dataMerged();
    emit syncMessage(tr("Backup imported."));
    return true;
}
