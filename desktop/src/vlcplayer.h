#pragma once

#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Launches VLC media player with Euthopiar stream headers, subtitles, and resume
// position, and polls playback progress over VLC's UNIX domain RC socket.
class VlcPlayer : public QObject {
    Q_OBJECT

public:
    explicit VlcPlayer(QObject *parent = nullptr);
    ~VlcPlayer() override;

    bool isPlaying() const;
    bool isAvailable() const;

    bool playStream(const QVariantMap &mediaItem,
                    int season,
                    int episode,
                    const QVariantMap &stream,
                    double startSec = 0.0,
                    bool hwdec = true,
                    const QString &extraArgs = {});

    bool playTrailer(const QString &youtubeKey, const QString &title);
    void stop();

    static bool looksLikeSubtitleUrl(const QString &url);
    static bool isPresignedStorageUrl(const QString &url);
    static bool requiresDefaultUserAgent(const QString &url);
    static bool supportsAvcodecHw(const QString &vlcExe);
    static QStringList buildStreamArgs(const QVariantMap &mediaItem,
                                       int season,
                                       int episode,
                                       const QVariantMap &stream,
                                       double startSec,
                                       bool hwdec,
                                       const QString &extraArgs,
                                       const QString &socketPath,
                                       bool includeAvcodecHw = false);

signals:
    void playingChanged();
    void progressUpdated(const QVariantMap &mediaItem, int season, int episode,
                         double positionSec, double durationSec);
    void playbackFinished(const QVariantMap &mediaItem, int season, int episode,
                          double positionSec, double durationSec);
    void errorOccurred(const QString &message);

private:
    enum class PendingCmd {
        None,
        GetTime,
        GetLength
    };

    void connectRc();
    void pollProgress();
    void handleRcData();
    void cleanupSocket();
    void stopResolver();
    void startVlcProcess(const QString &vlcExe, const QStringList &args);

    QProcess *m_process = nullptr;
    QProcess *m_resolverProcess = nullptr;
    QLocalSocket *m_socket = nullptr;
    QTimer m_connectTimer;
    QTimer m_pollTimer;
    QByteArray m_rcBuffer;
    QByteArray m_stderrBuffer;
    QString m_socketPath;
    PendingCmd m_pendingCmd = PendingCmd::None;

    QVariantMap m_currentMedia;
    int m_season = 0;
    int m_episode = 0;
    double m_posSec = 0.0;
    double m_durSec = 0.0;
    double m_lastReportedSec = -10.0;
    bool m_isTrailer = false;
    bool m_hasProgress = false;
};
