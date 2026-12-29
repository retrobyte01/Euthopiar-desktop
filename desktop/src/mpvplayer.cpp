#include "mpvplayer.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QUuid>

MpvPlayer::MpvPlayer(QObject *parent)
    : QObject(parent) {
    m_connectTimer.setInterval(250);
    connect(&m_connectTimer, &QTimer::timeout, this, &MpvPlayer::connectIpc);
}

MpvPlayer::~MpvPlayer() {
    stop();
}

bool MpvPlayer::isAvailable() const {
    return !QStandardPaths::findExecutable("mpv").isEmpty();
}

void MpvPlayer::cleanupSocket() {
    m_connectTimer.stop();
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    if (!m_socketPath.isEmpty()) {
        QFile::remove(m_socketPath);
        m_socketPath.clear();
    }
    m_ipcBuffer.clear();
}

void MpvPlayer::stop() {
    cleanupSocket();
    if (m_process) {
        QProcess *proc = m_process;
        m_process = nullptr;
        proc->disconnect(this);
        if (proc->state() != QProcess::NotRunning) {
            proc->terminate();
            if (!proc->waitForFinished(1000))
                proc->kill();
        }
        proc->deleteLater();
        emit playingChanged();
    }
}

bool MpvPlayer::playStream(const QVariantMap &mediaItem,
                           int season,
                           int episode,
                           const QVariantMap &stream,
                           double startSec,
                           bool hwdec,
                           const QString &extraArgs) {
    const QString mpvExe = QStandardPaths::findExecutable("mpv");
    if (mpvExe.isEmpty()) {
        emit errorOccurred(tr("mpv is not installed. Install it with: sudo pacman -S mpv"));
        return false;
    }
    const QString url = stream.value("url").toString().trimmed();
    if (url.isEmpty()) {
        emit errorOccurred(tr("Selected stream has no playable URL."));
        return false;
    }

    stop();

    m_currentMedia = mediaItem;
    m_season = season;
    m_episode = episode;
    m_posSec = startSec;
    m_durSec = 0.0;
    m_lastReportedSec = -10.0;
    m_isTrailer = false;

    const QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    m_socketPath = (runtimeDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::TempLocation) : runtimeDir)
                   + "/euthopiar-mpv-" + QUuid::createUuid().toString(QUuid::Id128) + ".sock";

    QStringList args;
    args << "--force-window=yes"
         << "--keep-open=no"
         << "--input-ipc-server=" + m_socketPath;

    const QString title = mediaItem.value("title").toString();
    const QString windowTitle = (season > 0 && episode > 0)
                                    ? QString("%1 — S%2E%3").arg(title).arg(season, 2, 10, QLatin1Char('0')).arg(episode, 2, 10, QLatin1Char('0'))
                                    : title;
    args << "--title=" + (windowTitle.isEmpty() ? QString("Euthopiar") : windowTitle);
    args << "--force-media-title=" + windowTitle;

    if (hwdec)
        args << "--hwdec=auto-safe";
    if (startSec > 10.0)
        args << QString("--start=%1").arg(qRound64(startSec));

    // Forward CDN HTTP headers (Referer, Origin, User-Agent, etc.).
    // Use --http-header-fields-append so commas inside values (e.g. cookies) are preserved.
    const QVariantMap headers = stream.value("headers").toMap();
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        const QString k = it.key().trimmed().remove('\r').remove('\n');
        const QString v = it.value().toString().trimmed().remove('\r').remove('\n');
        if (k.isEmpty() || v.isEmpty())
            continue;
        if (k.compare("user-agent", Qt::CaseInsensitive) == 0)
            args << "--user-agent=" + v;
        else if (k.compare("referer", Qt::CaseInsensitive) == 0)
            args << "--referrer=" + v;
        else
            args << "--http-header-fields-append=" + k + ": " + v;
    }

    // Attach external WebVTT/SRT subtitles returned by the provider plugin
    const QVariantList subs = stream.value("subtitles").toList();
    int addedSubs = 0;
    for (const QVariant &sv : subs) {
        const QString subUrl = sv.toMap().value("url").toString().trimmed();
        if (subUrl.startsWith("http")) {
            args << "--sub-file=" + subUrl;
            if (++addedSubs >= 8)
                break;
        }
    }

    if (!extraArgs.trimmed().isEmpty())
        args.append(QProcess::splitCommand(extraArgs.trimmed()));

    args << url;

    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        const bool wasTrailer = m_isTrailer;
        const QVariantMap media = m_currentMedia;
        const int s = m_season;
        const int e = m_episode;
        const double pos = m_posSec;
        const double dur = m_durSec;
        cleanupSocket();
        if (m_process) {
            m_process->deleteLater();
            m_process = nullptr;
        }
        emit playingChanged();
        if (!wasTrailer && !media.value("id").toString().isEmpty() && pos > 5.0)
            emit playbackFinished(media, s, e, pos, dur);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        emit errorOccurred(tr("Failed to start mpv."));
        stop();
    });

    m_process->start(mpvExe, args);
    m_connectTimer.start();
    emit playingChanged();
    return true;
}

bool MpvPlayer::playTrailer(const QString &youtubeKey, const QString &title) {
    const QString mpvExe = QStandardPaths::findExecutable("mpv");
    if (mpvExe.isEmpty()) {
        emit errorOccurred(tr("mpv is not installed. Install it with: sudo pacman -S mpv"));
        return false;
    }
    if (youtubeKey.trimmed().isEmpty()) {
        emit errorOccurred(tr("No trailer available for this title."));
        return false;
    }
    stop();
    m_isTrailer = true;
    m_currentMedia.clear();
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        if (m_process) {
            m_process->deleteLater();
            m_process = nullptr;
        }
        emit playingChanged();
    });
    const QString url = "https://www.youtube.com/watch?v=" + youtubeKey.trimmed();
    if (QStandardPaths::findExecutable("yt-dlp").isEmpty()
        && QStandardPaths::findExecutable("youtube-dl").isEmpty()) {
        emit errorOccurred(tr("Install yt-dlp to play YouTube trailers in mpv: sudo pacman -S yt-dlp"));
        return false;
    }
    m_process->start(mpvExe, {"--force-window=yes", "--title=" + title + " — Trailer", url});
    emit playingChanged();
    return true;
}

void MpvPlayer::connectIpc() {
    if (!m_process || m_socketPath.isEmpty()) {
        m_connectTimer.stop();
        return;
    }
    if (!m_socket) {
        m_socket = new QLocalSocket(this);
        connect(m_socket, &QLocalSocket::connected, this, [this] {
            m_connectTimer.stop();
            auto observe = [this](int id, const char *prop) {
                QJsonObject cmd{{"command", QJsonArray{"observe_property", id, QString::fromLatin1(prop)}}};
                m_socket->write(QJsonDocument(cmd).toJson(QJsonDocument::Compact) + "\n");
            };
            observe(1, "time-pos");
            observe(2, "duration");
            m_socket->flush();
        });
        connect(m_socket, &QLocalSocket::readyRead, this, &MpvPlayer::handleIpcData);
    }
    if (m_socket->state() == QLocalSocket::UnconnectedState)
        m_socket->connectToServer(m_socketPath);
}

void MpvPlayer::handleIpcData() {
    if (!m_socket)
        return;
    m_ipcBuffer.append(m_socket->readAll());
    int nl = -1;
    while ((nl = m_ipcBuffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_ipcBuffer.left(nl).trimmed();
        m_ipcBuffer.remove(0, nl + 1);
        if (line.isEmpty())
            continue;
        const QJsonObject obj = QJsonDocument::fromJson(line).object();
        if (obj.value("event").toString() != "property-change")
            continue;
        const QString name = obj.value("name").toString();
        const QJsonValue data = obj.value("data");
        if (name == "time-pos" && data.isDouble()) {
            m_posSec = data.toDouble();
            if (!m_isTrailer && qAbs(m_posSec - m_lastReportedSec) >= 15.0) {
                m_lastReportedSec = m_posSec;
                emit progressUpdated(m_currentMedia, m_season, m_episode, m_posSec, m_durSec);
            }
        } else if (name == "duration" && data.isDouble()) {
            m_durSec = data.toDouble();
        }
    }
}
