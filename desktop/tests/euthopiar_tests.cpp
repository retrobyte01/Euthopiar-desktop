#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>

#include "backend.h"
#include "catalogclient.h"
#include "store.h"
#include "theme.h"
#include "translator.h"
#include "vlcplayer.h"
#include "wheelbooster.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

#ifndef Q_OS_WIN
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}
#endif

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class EuthopiarTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void storePersistsLibraryHistoryAndPlaylists() {
        QTemporaryDir dir;
        const QVariantMap movie{
            {"id", "550"},
            {"title", "Fight Club"},
            {"type", "movie"},
            {"year", 1999},
            {"rating", "8.4"}
        };

        {
            Store store(dir.path());
            store.toggleBucket(movie, "watchlist");
            QVERIFY(store.isInBucket("550", "movie", "watchlist"));
            store.recordProgress(movie, 0, 0, 1200.0, 8340.0);
            QCOMPARE(store.continueWatchingItems().size(), 1);
            const QString plId = store.createPlaylist("Classics");
            QVERIFY(!plId.isEmpty());
            store.addToPlaylist(plId, movie);
            QVERIFY(store.isInPlaylist(plId, "550", "movie"));
            store.setSetting("appearanceMode", "system");
        }

        Store reloaded(dir.path());
        QVERIFY(reloaded.isInBucket("550", "movie", "watchlist"));
        QCOMPARE(reloaded.historyItems().size(), 1);
        QCOMPARE(reloaded.setting("appearanceMode").toString(), QString("system"));
        QCOMPARE(reloaded.playlists().size(), 1);
        QVERIFY(reloaded.isInPlaylist(reloaded.playlists().first().toMap().value("id").toString(), "550", "movie"));

        reloaded.recordProgress(movie, 0, 0, 8000.0, 8340.0);
        QVERIFY(reloaded.progressFor("550", "movie").value("completed").toBool());
    }

    void catalogNormalizesStaticAndTmdbItems() {
        const QVariantMap s = CatalogClient::normalizeStaticItem({
            {"id", "224377"},
            {"title", "Harry Potter"},
            {"type", "TV_SERIES"},
            {"year", 2026},
            {"rating", "7.8"},
            {"rottenTomatoesRating", "82%"},
            {"originalLanguage", "en"}
        });
        QCOMPARE(s.value("type").toString(), QString("tv"));
        QCOMPARE(s.value("rtRating").toString(), QString("82%"));

        const QVariantMap anime = CatalogClient::normalizeTmdbItem({
            {"id", 1429},
            {"name", "Attack on Titan"},
            {"media_type", "tv"},
            {"original_language", "ja"},
            {"genre_ids", QVariantList{16, 10759}},
            {"first_air_date", "2013-04-07"},
            {"vote_average", 8.7}
        });
        QCOMPARE(anime.value("type").toString(), QString("anime"));
        QCOMPARE(anime.value("year").toInt(), 2013);
        QCOMPARE(anime.value("rating").toString(), QString("8.7"));

        const QVariantMap nuvio = CatalogClient::normalizeNuvioMeta({
            {"id", "tmdb:157336"},
            {"name", "Interstellar"},
            {"type", "movie"},
            {"releaseInfo", "2014"},
            {"imdbRating", "8.7"},
            {"poster", "https://image.tmdb.org/t/p/w500/p.jpg"},
            {"background", "https://image.tmdb.org/t/p/w1280/b.jpg"}
        });
        QCOMPARE(nuvio.value("id").toString(), QString("157336"));
        QCOMPARE(nuvio.value("title").toString(), QString("Interstellar"));
        QCOMPARE(nuvio.value("year").toInt(), 2014);
        QCOMPARE(nuvio.value("rating").toString(), QString("8.7"));
        QCOMPARE(nuvio.value("posterUrl").toString(), QString("https://image.tmdb.org/t/p/w500/p.jpg"));
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QVERIFY(theme.light());
    }

#ifndef Q_OS_WIN
    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        hyprland->write("configreloaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }
#endif

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Home").isNull());
    }

    void englishCatalogListsEveryString() {
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.path() + "/data", false);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void wheelBoosterDoublesFlickableScroll() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.path() + "/data", false);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1280, 720);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *homeScroll = window->findChild<QQuickItem *>("homeScroll");
        QVERIFY(homeScroll);
        // Ensure scrollable content exceeds viewport height
        homeScroll->setProperty("contentHeight", 2400.0);
        homeScroll->setProperty("contentY", 0.0);

        // Baseline 1x scroll delta
        const QPointF center(640.0, 360.0);
        QWheelEvent baseWheel(center, window->mapToGlobal(center), QPoint(0, -60), QPoint(0, -120),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &baseWheel);
        QTest::qWait(80);
        const qreal moved1x = homeScroll->property("contentY").toReal();
        QVERIFY2(moved1x > 0.0, qPrintable(QString("Expected 1x wheel scroll > 0, got %1").arg(moved1x)));

        // Boosted 2x scroll via WheelBooster
        homeScroll->setProperty("contentY", 0.0);
        QTest::qWait(80);
        WheelBooster booster(2.0);
        window->installEventFilter(&booster);
        QWheelEvent boostedWheel(center, window->mapToGlobal(center), QPoint(0, -60), QPoint(0, -120),
                                 Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        boostedWheel.setTimestamp(baseWheel.timestamp() + 100);
        QCoreApplication::sendEvent(window, &boostedWheel);
        QTest::qWait(80);
        const qreal moved2x = homeScroll->property("contentY").toReal();
        qDebug() << "wheelBooster test: moved1x=" << moved1x << "moved2x=" << moved2x
                 << "baseAccepted=" << baseWheel.isAccepted()
                 << "boostAccepted=" << boostedWheel.isAccepted();
        QVERIFY2(moved2x > moved1x * 1.5,
                 qPrintable(QString("Expected 2x wheel scroll (%1) > 1.5 * 1x (%2)").arg(moved2x).arg(moved1x)));

        window->removeEventFilter(&booster);
        QCoreApplication::removeTranslator(&translator);
    }

    void vlcUrlHelpersFilterSubtitlesAndHeaders() {
        QVERIFY(VlcPlayer::looksLikeSubtitleUrl("https://cdn.example.com/subs/en.vtt"));
        QVERIFY(VlcPlayer::looksLikeSubtitleUrl("https://cdn.example.com/subs/en.srt?token=abc"));
        QVERIFY(VlcPlayer::looksLikeSubtitleUrl("https://sub.example.com/download/12345"));
        QVERIFY(!VlcPlayer::looksLikeSubtitleUrl("https://proxy.example.com/stream.m3u8?sub=1"));
        QVERIFY(!VlcPlayer::looksLikeSubtitleUrl("https://proxy.example.com/proxy?url=https%3A%2F%2Fcdn.example.com%2Fvideo.m3u8"));
        QVERIFY(!VlcPlayer::looksLikeSubtitleUrl("https://cdn.example.com/video.mp4"));
        QVERIFY(!VlcPlayer::looksLikeSubtitleUrl("https://cdn.example.com/video.mkv"));
        QVERIFY(!VlcPlayer::looksLikeSubtitleUrl("https://cdn.example.com/manifest.mpd"));
        QVERIFY(!VlcPlayer::looksLikeSubtitleUrl("file:///local/sub.srt"));

        QVERIFY(VlcPlayer::isPresignedStorageUrl("https://abc.r2.cloudflarestorage.com/video.mp4"));
        QVERIFY(VlcPlayer::isPresignedStorageUrl("https://pub-123.r2.dev/video.mp4"));
        QVERIFY(VlcPlayer::isPresignedStorageUrl("https://cdn.example.com/video.mp4?X-Amz-Signature=deadbeef"));
        QVERIFY(!VlcPlayer::isPresignedStorageUrl("https://cdn.example.com/video.m3u8"));

        QVERIFY(VlcPlayer::requiresDefaultUserAgent("https://stream.hakunaymatata.com/index.m3u8"));
        QVERIFY(VlcPlayer::requiresDefaultUserAgent("https://cdn.aoneroom.com/movie.mp4"));
        QVERIFY(VlcPlayer::requiresDefaultUserAgent("https://media.inmoviebox.com/movie.mp4"));
        QVERIFY(!VlcPlayer::requiresDefaultUserAgent("https://cdn.example.com/movie.mp4"));

        // Standard CDN stream: forwards UA + Referer, drops arbitrary custom headers,
        // filters fake subtitle URLs, and caps :input-slave= at 4 entries.
        const QVariantMap stream{
            {"url", "https://cdn.example.com/master.m3u8"},
            {"headers", QVariantMap{
                {"User-Agent", "TestAgent/1.0"},
                {"Referer", "https://site.example.com/"},
                {"Origin", "https://site.example.com"},
                {"X-Api-Key", "secret"}
            }},
            {"subtitles", QVariantList{
                QVariantMap{{"url", "https://subs.example.com/1.vtt"}},
                QVariantMap{{"url", "https://proxy.example.com/fake.m3u8"}},
                QVariantMap{{"url", "https://subs.example.com/2.srt"}},
                QVariantMap{{"url", "https://subs.example.com/3.vtt"}},
                QVariantMap{{"url", "https://subs.example.com/4.vtt"}},
                QVariantMap{{"url", "https://subs.example.com/5.vtt"}}
            }}
        };
        const QStringList args = VlcPlayer::buildStreamArgs(
            {{"title", "Test Show"}}, 1, 2, stream, 42.0, true, "--fullscreen", "/tmp/vlc.sock", true);
        QVERIFY(args.contains("--play-and-exit"));
        QVERIFY(args.contains("--extraintf=oldrc"));
        QVERIFY(args.contains("--rc-fake-tty"));
        QVERIFY(args.contains("--rc-unix=/tmp/vlc.sock"));
        QVERIFY(args.contains("--meta-title=Test Show — S01E02"));
        QVERIFY(args.contains("--avcodec-hw=any"));
        QVERIFY(args.contains("--start-time=42"));
        QVERIFY(args.contains("--fullscreen"));
        const int urlIdx = args.indexOf("https://cdn.example.com/master.m3u8");
        QVERIFY(urlIdx > 0);
        QVERIFY(args.indexOf(":http-user-agent=TestAgent/1.0") > urlIdx);
        QVERIFY(args.indexOf(":http-referrer=https://site.example.com/") > urlIdx);
        QVERIFY(!args.join(' ').contains("X-Api-Key"));
        QVERIFY(!args.join(' ').contains("Origin"));
        const QString expectedSlave = ":input-slave=https://subs.example.com/1.vtt#https://subs.example.com/2.srt#https://subs.example.com/3.vtt#https://subs.example.com/4.vtt";
        QVERIFY(args.contains(expectedSlave));

        // Spaces and non-ASCII UTF-8 in subtitle URLs must be percent-encoded for VLC 3.x,
        // already-encoded URLs stay unchanged, and English tracks are prioritized first.
        QCOMPARE(VlcPlayer::encodeMrlUrl("https://cache.vdrk.site/v3/tv/4604/1/8/Czech - Čeština.vtt"),
                 QString("https://cache.vdrk.site/v3/tv/4604/1/8/Czech%20-%20%C4%8Ce%C5%A1tina.vtt"));
        QCOMPARE(VlcPlayer::encodeMrlUrl("https://cdn.example.com/a%20b.vtt?sig=1+2%2F3"),
                 QString("https://cdn.example.com/a%20b.vtt?sig=1+2%2F3"));

        const QStringList utf8SubArgs = VlcPlayer::buildStreamArgs(
            {{"title", "Show"}}, 1, 8,
            {{"url", "https://cdn.example.com/ep.m3u8"},
             {"subtitles", QVariantList{
                 QVariantMap{{"url", "https://cache.vdrk.site/v3/tv/4604/1/8/Czech - Čeština.vtt"}},
                 QVariantMap{{"url", "https://cache.vdrk.site/v3/tv/4604/1/8/Danish - Dansk.vtt"}},
                 QVariantMap{{"url", "https://cache.vdrk.site/v3/tv/4604/1/8/Dutch - Nederlands.vtt"}},
                 QVariantMap{{"url", "https://cache.vdrk.site/v3/tv/4604/1/8/French - Français.vtt"}},
                 QVariantMap{{"url", "https://cache.vdrk.site/v3/tv/4604/1/8/English - English.vtt"}}
             }}},
            0.0, false, {}, "", false, false);
        const QString expectedUtf8Slave =
            ":input-slave=https://cache.vdrk.site/v3/tv/4604/1/8/English%20-%20English.vtt"
            "#https://cache.vdrk.site/v3/tv/4604/1/8/Czech%20-%20%C4%8Ce%C5%A1tina.vtt"
            "#https://cache.vdrk.site/v3/tv/4604/1/8/Danish%20-%20Dansk.vtt"
            "#https://cache.vdrk.site/v3/tv/4604/1/8/Dutch%20-%20Nederlands.vtt";
        QVERIFY2(utf8SubArgs.contains(expectedUtf8Slave), qPrintable(utf8SubArgs.join(' ')));

        // Presigned storage URL skips Referer; hakunaymatata skips UA and Referer.
        // Without vlc-plugin-ffmpeg, --avcodec-hw is omitted so VLC never exits with code 1.
        const QStringList presignedArgs = VlcPlayer::buildStreamArgs(
            {{"title", "Movie"}}, 0, 0,
            {{"url", "https://bucket.r2.cloudflarestorage.com/v.mp4?signature=xyz"},
             {"headers", QVariantMap{{"User-Agent", "UA"}, {"Referer", "https://ref.example/"}}}},
            0.0, false, {}, "", false);
        QVERIFY(!presignedArgs.join(' ').contains("--avcodec-hw"));
        QVERIFY(presignedArgs.contains(":http-user-agent=UA"));
        QVERIFY(!presignedArgs.contains(":http-referrer=https://ref.example/"));

        const QStringList neutralArgs = VlcPlayer::buildStreamArgs(
            {{"title", "Movie"}}, 0, 0,
            {{"url", "https://edge.hakunaymatata.com/v.mp4"},
             {"headers", QVariantMap{{"User-Agent", "UA"}, {"Referer", "https://ref.example/"}}}},
            0.0, false, {}, "", true);
        QVERIFY(neutralArgs.contains("--avcodec-hw=none"));
        QVERIFY(!neutralArgs.contains(":http-user-agent=UA"));
        QVERIFY(!neutralArgs.contains(":http-referrer=https://ref.example/"));

        // Windows TCP RC args use --rc-quiet and --rc-host=127.0.0.1:<port>.
        const QStringList winArgs = VlcPlayer::buildStreamArgs(
            {{"title", "Movie"}}, 0, 0,
            {{"url", "https://cdn.example.com/movie.mp4"}},
            0.0, true, {}, "127.0.0.1:42100", true, true);
        QVERIFY(winArgs.contains("--extraintf=oldrc"));
        QVERIFY(winArgs.contains("--rc-quiet"));
        QVERIFY(winArgs.contains("--rc-host=127.0.0.1:42100"));
        QVERIFY(!winArgs.contains("--rc-fake-tty"));
    }
};

QTEST_MAIN(EuthopiarTests)
#include "euthopiar_tests.moc"
