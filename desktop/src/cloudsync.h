#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QVariantList>
#include <QVariantMap>

class Store;

// Handles Google OAuth 2.0 PKCE sign-in via the system browser and a local
// loopback callback server, plus two-way Supabase cloud sync using Euthopiar's
// upstream schema (user_accounts, watchlist, playback_history, user_playlists,
// user_settings). Works with user-supplied Supabase URL + anon key and/or
// Google OAuth client ID.
class CloudSync : public QObject {
    Q_OBJECT

public:
    explicit CloudSync(Store *store, QObject *parent = nullptr);
    ~CloudSync() override;

    bool isSignedIn() const { return !m_accessToken.isEmpty() && !m_userId.isEmpty(); }
    bool isBusy() const { return m_busy; }
    bool isConfigured() const;
    bool hasSupabaseConfig() const;
    bool hasGoogleConfig() const;

    QString userId() const { return m_userId; }
    QString email() const { return m_email; }
    QString displayName() const { return m_displayName; }
    QString avatarUrl() const { return m_avatarUrl; }
    QString provider() const { return m_provider; } // "supabase" | "google" | ""
    QString lastSyncedText() const { return m_lastSyncedText; }
    QString lastError() const { return m_lastError; }

    void startGoogleSignIn();
    void cancelSignIn();
    void signOut();
    void syncNow();

    bool exportBackup(const QString &filePath) const;
    bool importBackup(const QString &filePath);

signals:
    void stateChanged();
    void syncMessage(const QString &message);
    void dataMerged();

private:
    static QByteArray randomUrlSafe(int bytes);
    static QString pkceChallenge(const QString &verifier);

    QString sessionFilePath() const;
    void loadSession();
    void saveSession() const;
    void clearSession();
    void handleCallbackConnection(QTcpSocket *socket);
    void exchangeSupabaseCode(const QString &code);
    void exchangeGoogleCode(const QString &code);
    void fetchGoogleUserInfo(const QString &accessToken);
    void refreshSupabaseToken(std::function<void(bool)> done);
    void performSupabaseSync();
    void pullSupabaseTables(int remainingCounter);
    void setBusy(bool busy);
    void setError(const QString &error);
    void markSyncedNow();

    Store *m_store = nullptr;
    QNetworkAccessManager m_net;
    QTcpServer *m_callbackServer = nullptr;

    QString m_codeVerifier;
    QString m_oauthState;
    QString m_redirectUri;
    QString m_pendingMode; // "supabase" | "google"

    QString m_provider;
    QString m_accessToken;
    QString m_refreshToken;
    qint64 m_expiresAtSec = 0;
    QString m_userId;
    QString m_email;
    QString m_displayName;
    QString m_avatarUrl;
    QString m_lastSyncedText;
    QString m_lastError;
    bool m_busy = false;
    int m_pullPending = 0;
    int m_pushPending = 0;
    bool m_syncHadError = false;
};
