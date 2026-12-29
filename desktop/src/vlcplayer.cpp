#include "vlcplayer.h"

#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

VlcPlayer::VlcPlayer(QObject *parent)
    : QObject(parent) {
    m_connectTimer.setInterval(300);
    connect(&m_connectTimer, &QTimer::timeout, this, &VlcPlayer::connectRc);

    m_pollTimer.setInterval(3000);
    connect(&m_pollTimer, &QTimer::timeout, this, &VlcPlayer::pollProgress);
}

VlcPlayer::~VlcPlayer() {
    stop();
}

bool VlcPlayer::isPlaying() const {
    const bool vlcRunning = m_process && m_process->state() != QProcess::NotRunning;
    const bool resolverRunning = m_resolverProcess && m_resolverProcess->state() != QProcess::NotRunning;
    return vlcRunning || resolverRunning;
}

bool VlcPlayer::isAvailable() const {
    return !QStandardPaths::findExecutable("vlc").isEmpty();
}

bool VlcPlayer::looksLikeSubtitleUrl(const QString &url) {
    const QString trimmed = url.trimmed();
    if (!trimmed.startsWith("http://", Qt::CaseInsensitive)
        && !trimmed.startsWith("https://", Qt::CaseInsensitive)) {
        return false;
    }
    const QUrl parsed(trimmed);
    if (!parsed.isValid())
        return false;

    const QString decoded = QUrl::fromPercentEncoding(trimmed.toUtf8()).toLower();
    static const QRegularExpression videoOrManifestRe(
        QStringLiteral(R"(\.(?:m3u8|mpd|mp4|mkv|avi|webm|ts)(?:$|[?#&/]))"));
    if (videoOrManifestRe.match(parsed.path().toLower()).hasMatch())
        return false;
    if (videoOrManifestRe.match(decoded).hasMatch())
        return false;
    return true;
}

bool VlcPlayer::isPresignedStorageUrl(const QString &url) {
    const QString lower = url.trimmed().toLower();
    const QString host = QUrl(lower).host();
    if (host.contains("r2.cloudflarestorage.com")
        || host.endsWith(".r2.dev")
        || host.contains("amazonaws.com")
        || host.contains("storage.googleapis.com")
        || host.contains("blob.core.windows.net")
        || host.contains("digitaloceanspaces.com")
        || host.contains("backblazeb2.com")) {
        return true;
    }
    return lower.contains("x-amz-signature") || lower.contains("signature=");
}

bool VlcPlayer::requiresDefaultUserAgent(const QString &url) {
    const QString host = QUrl(url.trimmed().toLower()).host();
    return host.contains("hakunaymatata.com")
           || host.contains("aoneroom.com")
           || host.contains("inmoviebox.com");
}

bool VlcPlayer::supportsAvcodecHw(const QString &vlcExe) {
    // Arch Linux ships vlc-plugin-ffmpeg separately; passing --avcodec-hw
    // when libavcodec_plugin is absent makes VLC exit immediately with code 1.
    static QString cachedExe;
    static bool cachedSupport = false;
    if (!vlcExe.isEmpty() && cachedExe == vlcExe)
        return cachedSupport;
    cachedExe = vlcExe;
    cachedSupport = false;
    if (vlcExe.isEmpty())
        return false;
    QProcess probe;
    probe.start(vlcExe, {"--longhelp", "--advanced", "--no-color"});
    if (probe.waitForFinished(3000)) {
        const QByteArray out = probe.readAllStandardOutput() + probe.readAllStandardError();
        cachedSupport = out.contains("--avcodec-hw");
    }
    return cachedSupport;
}

QStringList VlcPlayer::buildStreamArgs(const QVariantMap &mediaItem,
                                       int season,
                                       int episode,
                                       const QVariantMap &stream,
                                       double startSec,
                                       bool hwdec,
                                       const QString &extraArgs,
                                       const QString &socketPath,
                                       bool includeAvcodecHw) {
    QStringList args;
    args << "--play-and-exit";
    if (!socketPath.isEmpty()) {
        // VLC 3.x Lua 'rc'/'cli' ignores --rc-unix; 'oldrc' with --rc-fake-tty
        // cleanly binds the UNIX domain socket alongside the Qt GUI.
        args << "--extraintf=oldrc"
             << "--rc-fake-tty"
             << "--rc-unix=" + socketPath;
    }

    const QString title = mediaItem.value("title").toString();
    const QString windowTitle = (season > 0 && episode > 0)
                                    ? QString("%1 — S%2E%3")
                                          .arg(title)
                                          .arg(season, 2, 10, QLatin1Char('0'))
                                          .arg(episode, 2, 10, QLatin1Char('0'))
                                    : title;
    args << "--meta-title=" + (windowTitle.isEmpty() ? QString("Euthopiar") : windowTitle);
    if (includeAvcodecHw)
        args << (hwdec ? "--avcodec-hw=any" : "--avcodec-hw=none");

    if (startSec > 10.0)
        args << QString("--start-time=%1").arg(qRound64(startSec));

    if (!extraArgs.trimmed().isEmpty())
        args.append(QProcess::splitCommand(extraArgs.trimmed()));

    const QString url = stream.value("url").toString().trimmed();
    args << url;

    // Per-input HTTP options MUST follow the MRL and use the ':' prefix.
    // Stock VLC 3.x CLI supports User-Agent and Referer per input, not arbitrary headers.
    const bool neutralUa = requiresDefaultUserAgent(url);
    const bool skipReferer = neutralUa || isPresignedStorageUrl(url);
    const QVariantMap headers = stream.value("headers").toMap();
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        const QString k = it.key().trimmed().remove('\r').remove('\n');
        const QString v = it.value().toString().trimmed().remove('\r').remove('\n');
        if (k.isEmpty() || v.isEmpty())
            continue;
        if (k.compare("user-agent", Qt::CaseInsensitive) == 0 && !neutralUa)
            args << ":http-user-agent=" + v;
        else if (k.compare("referer", Qt::CaseInsensitive) == 0 && !skipReferer)
            args << ":http-referrer=" + v;
    }

    // Attach external WebVTT/SRT subtitles using :input-slave= (cap at 4).
    const QVariantList subs = stream.value("subtitles").toList();
    QStringList subUrls;
    for (const QVariant &sv : subs) {
        QString subUrl = sv.toMap().value("url").toString().trimmed();
        if (!looksLikeSubtitleUrl(subUrl))
            continue;
        subUrl.replace('#', "%23");
        subUrls << subUrl;
        if (subUrls.size() >= 4)
            break;
    }
    if (!subUrls.isEmpty())
        args << ":input-slave=" + subUrls.join('#');

    return args;
}

void VlcPlayer::cleanupSocket() {
    m_connectTimer.stop();
    m_pollTimer.stop();
    m_pendingCmd = PendingCmd::None;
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
    m_rcBuffer.clear();
}

void VlcPlayer::stopResolver() {
    if (m_resolverProcess) {
        QProcess *proc = m_resolverProcess;
        m_resolverProcess = nullptr;
        proc->disconnect(this);
        if (proc->state() != QProcess::NotRunning) {
            proc->terminate();
            if (!proc->waitForFinished(800))
                proc->kill();
        }
        proc->deleteLater();
    }
}

void VlcPlayer::stop() {
    cleanupSocket();
    const bool wasPlaying = isPlaying();
    stopResolver();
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
    }
    if (wasPlaying)
        emit playingChanged();
}

void VlcPlayer::startVlcProcess(const QString &vlcExe, const QStringList &args) {
    m_stderrBuffer.clear();
    m_process = new QProcess(this);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] {
        if (!m_process)
            return;
        m_stderrBuffer.append(m_process->readAllStandardError());
        if (m_stderrBuffer.size() > 4096)
            m_stderrBuffer = m_stderrBuffer.right(4096);
    });
    connect(m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_process) {
            m_stderrBuffer.append(m_process->readAllStandardError());
            if (m_stderrBuffer.size() > 4096)
                m_stderrBuffer = m_stderrBuffer.right(4096);
        }
        const bool wasTrailer = m_isTrailer;
        const bool hadProgress = m_hasProgress;
        const QVariantMap media = m_currentMedia;
        const int s = m_season;
        const int e = m_episode;
        const double pos = m_posSec;
        const double dur = m_durSec;
        const QByteArray errCopy = m_stderrBuffer;
        cleanupSocket();
        if (m_process) {
            m_process->deleteLater();
            m_process = nullptr;
        }
        emit playingChanged();

        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            const QStringList errLines = QString::fromUtf8(errCopy).split('\n', Qt::SkipEmptyParts);
            QString detail;
            for (int i = errLines.size() - 1; i >= 0; --i) {
                const QString line = errLines.at(i).trimmed();
                if (!line.isEmpty() && !line.startsWith("Try `vlc --help'", Qt::CaseInsensitive)) {
                    detail = line;
                    break;
                }
            }
            if (detail.isEmpty())
                emit errorOccurred(tr("VLC exited with an error (%1).").arg(exitCode));
            else
                emit errorOccurred(tr("VLC exited with an error (%1): %2").arg(exitCode).arg(detail));
            return;
        }

        if (!wasTrailer && !media.value("id").toString().isEmpty() && hadProgress && pos > 5.0)
            emit playbackFinished(media, s, e, pos, dur);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        emit errorOccurred(tr("Failed to start VLC."));
        stop();
    });

    m_process->start(vlcExe, args);
    emit playingChanged();
}

bool VlcPlayer::playStream(const QVariantMap &mediaItem,
                           int season,
                           int episode,
                           const QVariantMap &stream,
                           double startSec,
                           bool hwdec,
                           const QString &extraArgs) {
    const QString vlcExe = QStandardPaths::findExecutable("vlc");
    if (vlcExe.isEmpty()) {
        emit errorOccurred(tr("VLC is not installed. Install it with: sudo pacman -S vlc"));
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
    m_posSec = 0.0;
    m_durSec = 0.0;
    m_lastReportedSec = -10.0;
    m_isTrailer = false;
    m_hasProgress = false;

    const QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    m_socketPath = (runtimeDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::TempLocation) : runtimeDir)
                   + "/euthopiar-vlc-" + QUuid::createUuid().toString(QUuid::Id128) + ".sock";

    const QStringList args = buildStreamArgs(
        mediaItem, season, episode, stream, startSec, hwdec, extraArgs,
        m_socketPath, supportsAvcodecHw(vlcExe));

    startVlcProcess(vlcExe, args);
    m_connectTimer.start();
    return true;
}

bool VlcPlayer::playTrailer(const QString &youtubeKey, const QString &title) {
    const QString vlcExe = QStandardPaths::findExecutable("vlc");
    if (vlcExe.isEmpty()) {
        emit errorOccurred(tr("VLC is not installed. Install it with: sudo pacman -S vlc"));
        return false;
    }
    if (youtubeKey.trimmed().isEmpty()) {
        emit errorOccurred(tr("No trailer available for this title."));
        return false;
    }
    QString resolverExe = QStandardPaths::findExecutable("yt-dlp");
    if (resolverExe.isEmpty())
        resolverExe = QStandardPaths::findExecutable("youtube-dl");
    if (resolverExe.isEmpty()) {
        emit errorOccurred(tr("Install yt-dlp to play YouTube trailers in VLC: sudo pacman -S yt-dlp"));
        return false;
    }

    stop();
    m_isTrailer = true;
    m_currentMedia.clear();

    const QString youtubeUrl = "https://www.youtube.com/watch?v=" + youtubeKey.trimmed();
    m_resolverProcess = new QProcess(this);
    connect(m_resolverProcess, &QProcess::finished, this,
            [this, vlcExe, title](int exitCode, QProcess::ExitStatus exitStatus) {
                if (!m_resolverProcess)
                    return;
                const QString out = QString::fromUtf8(m_resolverProcess->readAllStandardOutput()).trimmed();
                QProcess *proc = m_resolverProcess;
                m_resolverProcess = nullptr;
                proc->deleteLater();

                QString directUrl;
                const QStringList lines = out.split('\n', Qt::SkipEmptyParts);
                for (const QString &line : lines) {
                    const QString candidate = line.trimmed();
                    if (candidate.startsWith("http://", Qt::CaseInsensitive)
                        || candidate.startsWith("https://", Qt::CaseInsensitive)) {
                        directUrl = candidate;
                        break;
                    }
                }
                if (exitStatus != QProcess::NormalExit || exitCode != 0 || directUrl.isEmpty()) {
                    emit playingChanged();
                    emit errorOccurred(tr("Failed to resolve YouTube trailer URL."));
                    return;
                }
                const QStringList args{
                    "--play-and-exit",
                    "--meta-title=" + title + " — Trailer",
                    directUrl
                };
                startVlcProcess(vlcExe, args);
            });
    connect(m_resolverProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        stopResolver();
        emit playingChanged();
        emit errorOccurred(tr("Failed to resolve YouTube trailer URL."));
    });

    m_resolverProcess->start(resolverExe, {"-g", "--no-playlist", "-f", "best[ext=mp4]/best", youtubeUrl});
    emit playingChanged();
    return true;
}

void VlcPlayer::connectRc() {
    if (!m_process || m_socketPath.isEmpty()) {
        m_connectTimer.stop();
        return;
    }
    if (!m_socket) {
        m_socket = new QLocalSocket(this);
        connect(m_socket, &QLocalSocket::connected, this, [this] {
            m_connectTimer.stop();
            m_pendingCmd = PendingCmd::None;
            m_pollTimer.start();
            pollProgress();
        });
        connect(m_socket, &QLocalSocket::readyRead, this, &VlcPlayer::handleRcData);
        connect(m_socket, &QLocalSocket::disconnected, this, [this] {
            m_pollTimer.stop();
            m_pendingCmd = PendingCmd::None;
        });
    }
    if (m_socket->state() == QLocalSocket::UnconnectedState)
        m_socket->connectToServer(m_socketPath);
}

void VlcPlayer::pollProgress() {
    if (!m_socket || m_socket->state() != QLocalSocket::ConnectedState)
        return;
    m_pendingCmd = PendingCmd::GetTime;
    m_socket->write("get_time\n");
    m_socket->flush();
}

void VlcPlayer::handleRcData() {
    if (!m_socket)
        return;
    m_rcBuffer.append(m_socket->readAll());

    static const QRegularExpression intLineRe(QStringLiteral(R"(^\s*(?:>\s*)*(-?\d+)\s*$)"));
    int nl = -1;
    while ((nl = m_rcBuffer.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(m_rcBuffer.left(nl)).trimmed();
        m_rcBuffer.remove(0, nl + 1);
        if (line.isEmpty())
            continue;
        const QRegularExpressionMatch match = intLineRe.match(line);
        if (!match.hasMatch())
            continue;

        bool ok = false;
        const qint64 value = match.captured(1).toLongLong(&ok);
        if (!ok)
            continue;

        if (m_pendingCmd == PendingCmd::GetTime) {
            if (value >= 0) {
                m_posSec = static_cast<double>(value);
                if (m_posSec > 5.0)
                    m_hasProgress = true;
                if (!m_isTrailer && m_hasProgress && qAbs(m_posSec - m_lastReportedSec) >= 15.0) {
                    m_lastReportedSec = m_posSec;
                    emit progressUpdated(m_currentMedia, m_season, m_episode, m_posSec, m_durSec);
                }
            }
            m_pendingCmd = PendingCmd::GetLength;
            m_socket->write("get_length\n");
            m_socket->flush();
        } else if (m_pendingCmd == PendingCmd::GetLength) {
            if (value > 0)
                m_durSec = static_cast<double>(value);
            m_pendingCmd = PendingCmd::None;
        }
    }
}
