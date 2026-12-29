#pragma once

#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Launches mpv with Euthopiar stream headers, subtitles, and resume position,
// and observes playback progress over mpv's UNIX domain IPC socket.
class MpvPlayer : public QObject {
    Q_OBJECT

public:
    explicit MpvPlayer(QObject *parent = nullptr);
    ~MpvPlayer() override;

    bool isPlaying() const { return m_process && m_process->state() != QProcess::NotRunning; }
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

signals:
    void playingChanged();
    void progressUpdated(const QVariantMap &mediaItem, int season, int episode,
                         double positionSec, double durationSec);
    void playbackFinished(const QVariantMap &mediaItem, int season, int episode,
                          double positionSec, double durationSec);
    void errorOccurred(const QString &message);

private:
    void connectIpc();
    void handleIpcData();
    void cleanupSocket();

    QProcess *m_process = nullptr;
    QLocalSocket *m_socket = nullptr;
    QTimer m_connectTimer;
    QByteArray m_ipcBuffer;
    QString m_socketPath;

    QVariantMap m_currentMedia;
    int m_season = 0;
    int m_episode = 0;
    double m_posSec = 0.0;
    double m_durSec = 0.0;
    double m_lastReportedSec = -10.0;
    bool m_isTrailer = false;
};
