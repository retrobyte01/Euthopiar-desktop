import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var colors: ({})
    property int activeTab: 0 // 0=Episodes (TV) or Details & Cast, 1=Cast, 2=More Like This

    signal backRequested()
    signal playRequested(var mediaItem, int season, int episode)
    signal openItem(var item)
    signal openPlaylistPicker(var item)

    readonly property var d: backend.currentDetails || ({})
    readonly property bool isSeries: (d.type === "tv" || d.type === "anime")
    readonly property bool inWatchlist: d.id ? backend.isInBucket(d.id, d.type || "movie", "watchlist") : false
    readonly property bool inFavorites: d.id ? backend.isInBucket(d.id, d.type || "movie", "favorites") : false
    readonly property bool isCompleted: d.id ? backend.isInBucket(d.id, d.type || "movie", "completed") : false

    onDChanged: activeTab = 0

    Flickable {
        id: scroll
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        SmoothWheel {}

        ColumnLayout {
            id: body
            width: scroll.width
            spacing: 24

            // Full-bleed Details Backdrop
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 400

                Image {
                    anchors.fill: parent
                    source: root.d.backdropUrl || root.d.posterUrl || ""
                    sourceSize: Qt.size(1280, 720)
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                }

                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#70191918" }
                        GradientStop { position: 0.55; color: "#99191918" }
                        GradientStop { position: 1.0; color: colors.bg || "#191918" }
                    }
                }

                // Mascot loading indicator while details fetch
                RowLayout {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 28
                    visible: backend.detailsLoading
                    spacing: 8
                    ClaudeMascot {
                        size: 28
                        bodyColor: colors.accent || "#D97757"
                        eyeColor: colors.bg || "#191918"
                        thinking: true
                    }
                    Label {
                        text: qsTr("Loading details…")
                        font.pixelSize: 12
                        color: colors.textSecondary || "#B7B0A4"
                    }
                }

                // Back button
                GlassSurface {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.margins: 28
                    width: 40
                    height: 40
                    colors: root.colors
                    tier: "chrome"
                    radiusValue: 20
                    hovered: backArea.containsMouse
                    Label { anchors.centerIn: parent; text: "←"; font.pixelSize: 18; color: "#EFEBE2" }
                    MouseArea {
                        id: backArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.backRequested()
                    }
                }

                // Title & meta pinned bottom-left
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 40
                    anchors.bottomMargin: 20
                    width: Math.min(720, parent.width - 80)
                    spacing: 12

                    Image {
                        id: detailsLogo
                        visible: (root.d.logoUrl || "").length > 0 && status === Image.Ready
                        source: root.d.logoUrl || ""
                        sourceSize: Qt.size(480, 160)
                        Layout.maximumWidth: 340
                        Layout.maximumHeight: 100
                        fillMode: Image.PreserveAspectFit
                        horizontalAlignment: Image.AlignLeft
                        asynchronous: true
                    }

                    Label {
                        visible: !detailsLogo.visible
                        Layout.fillWidth: true
                        text: root.d.title || ""
                        font.pixelSize: 40
                        font.weight: Font.Black
                        wrapMode: Text.WordWrap
                        color: "#EFEBE2"
                    }

                    RowLayout {
                        spacing: 10
                        Label {
                            visible: (root.d.year || 0) > 0
                            text: (root.d.year || 0).toString()
                            font.pixelSize: 13
                            color: "#DDEFEBE2"
                        }
                        Label {
                            visible: root.isSeries && (root.d.seasonCount || 0) > 0
                            text: "· " + qsTr("%n season(s)", "", root.d.seasonCount || 0)
                            font.pixelSize: 13
                            color: "#DDEFEBE2"
                        }
                        Label {
                            visible: !root.isSeries && (root.d.runtime || 0) > 0
                            text: "· " + (root.d.runtime || 0) + " min"
                            font.pixelSize: 13
                            color: "#DDEFEBE2"
                        }
                        Rectangle {
                            visible: (root.d.contentRating || "").length > 0
                            height: 22; width: certLbl.implicitWidth + 14; radius: 5
                            color: "#33191918"; border.color: "#44EFEBE2"
                            Label { id: certLbl; anchors.centerIn: parent; text: root.d.contentRating || ""; font.pixelSize: 11; font.bold: true; color: "#EFEBE2" }
                        }
                        Rectangle {
                            visible: (root.d.rating || "").length > 0
                            height: 22; width: rLbl.implicitWidth + 14; radius: 5
                            color: "#CC191918"; border.color: "#88D97757"
                            Label { id: rLbl; anchors.centerIn: parent; text: "IMDb " + (root.d.rating || ""); font.pixelSize: 11; font.bold: true; color: colors.accentWarm || "#E89373" }
                        }
                        Label {
                            Layout.maximumWidth: 320
                            elide: Text.ElideRight
                            text: (root.d.genres || []).join(" · ")
                            font.pixelSize: 12
                            color: "#BBEFEBE2"
                        }
                    }
                }
            }

            // Action row + overview
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 40
                Layout.rightMargin: 40
                spacing: 18

                RowLayout {
                    spacing: 12

                    // Primary Play / Resume Button
                    Rectangle {
                        readonly property var movieProg: (!root.isSeries && root.d.id)
                                                         ? backend.progressFor(root.d.id, root.d.type || "movie", 0, 0)
                                                         : ({})
                        readonly property var nextEp: (root.isSeries && root.d.id)
                                                      ? backend.nextEpisodeFor(root.d.id, root.d.type || "tv")
                                                      : ({})
                        Layout.preferredHeight: 46
                        Layout.preferredWidth: playLbl.implicitWidth + 68
                        radius: colors.pillRadius !== undefined ? colors.pillRadius : 23
                        color: playBtn.containsMouse ? (colors.accentWarm || "#E89373") : (colors.pillActiveBg || "#D97757")
                        RowLayout {
                            anchors.centerIn: parent
                            spacing: 10
                            Label { text: "▶"; font.pixelSize: 14; color: colors.pillActiveFg || "#191918" }
                            Label {
                                id: playLbl
                                text: {
                                    if (root.isSeries) {
                                        var s = parent.parent.nextEp.season || backend.currentSeason || 1;
                                        var e = parent.parent.nextEp.episode || 1;
                                        var epTag = "S" + String(s).padStart(2, "0") + "E" + String(e).padStart(2, "0");
                                        return parent.parent.nextEp.resume
                                               ? qsTr("Resume %1").arg(epTag)
                                               : qsTr("Play %1").arg(epTag);
                                    }
                                    var pct = Math.round((parent.parent.movieProg.progress || 0) * 100);
                                    return (!parent.parent.movieProg.completed && pct > 2)
                                           ? qsTr("Resume (%1%)").arg(pct)
                                           : qsTr("Play");
                                }
                                font.pixelSize: 15
                                font.weight: Font.Bold
                                color: colors.pillActiveFg || "#191918"
                            }
                        }
                        MouseArea {
                            id: playBtn
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (root.isSeries) {
                                    root.playRequested(root.d, parent.nextEp.season || backend.currentSeason || 1, parent.nextEp.episode || 1);
                                } else {
                                    root.playRequested(root.d, 0, 0);
                                }
                            }
                        }
                    }

                    // Secondary pill actions (Watchlist, Favorite, Completed, Playlist, Trailer)
                    Repeater {
                        model: [
                            { icon: root.inWatchlist ? "✓" : "+", label: qsTr("Watchlist"), active: root.inWatchlist, action: "watchlist" },
                            { icon: root.inFavorites ? "♥" : "♡", label: qsTr("Favorite"), active: root.inFavorites, action: "favorites" },
                            { icon: "✓", label: qsTr("Completed"), active: root.isCompleted, action: "completed" },
                            { icon: "≡", label: qsTr("Playlist"), active: false, action: "playlist" },
                            { icon: "▶", label: qsTr("Trailer"), active: false, action: "trailer" }
                        ]
                        delegate: GlassSurface {
                            required property var modelData
                            visible: modelData.action !== "trailer" || (root.d.trailerKey || "").length > 0
                            Layout.preferredHeight: 44
                            Layout.preferredWidth: actRow.implicitWidth + 28
                            colors: root.colors
                            tier: "pill"
                            radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 22
                            active: modelData.active
                            hovered: actArea.containsMouse
                            RowLayout {
                                id: actRow
                                anchors.centerIn: parent
                                spacing: 7
                                Label { text: modelData.icon; font.pixelSize: 13; color: modelData.active ? (colors.accentWarm || "#E89373") : (colors.textPrimary || "#EFEBE2") }
                                Label { text: modelData.label; font.pixelSize: 13; font.weight: Font.Medium; color: modelData.active ? (colors.textPrimary || "#EFEBE2") : (colors.textPrimary || "#EFEBE2") }
                            }
                            MouseArea {
                                id: actArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (modelData.action === "playlist")
                                        root.openPlaylistPicker(root.d);
                                    else if (modelData.action === "trailer")
                                        backend.playTrailer(root.d.trailerKey || "", root.d.title || "");
                                    else
                                        backend.toggleBucket(root.d, modelData.action);
                                }
                            }
                        }
                    }
                }

                Label {
                    visible: (root.d.tagline || "").length > 0
                    text: root.d.tagline || ""
                    font.pixelSize: 14
                    font.italic: true
                    color: colors.textMuted || "#867F74"
                }

                Label {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 820
                    text: root.d.overview || ""
                    font.pixelSize: 15
                    lineHeight: 1.35
                    wrapMode: Text.WordWrap
                    color: colors.textSecondary || "#B7B0A4"
                }

                // Tabs
                RowLayout {
                    spacing: 26
                    Layout.topMargin: 8

                    Repeater {
                        model: root.isSeries
                               ? [qsTr("Episodes"), qsTr("Details & Cast"), qsTr("More like this")]
                               : [qsTr("Details & Cast"), qsTr("More like this")]
                        delegate: ColumnLayout {
                            required property string modelData
                            required property int index
                            spacing: 8
                            Label {
                                id: dTabLbl
                                text: modelData
                                font.pixelSize: 15
                                font.weight: root.activeTab === index ? Font.Bold : Font.Medium
                                color: root.activeTab === index ? (colors.textPrimary || "#EFEBE2") : (colors.textMuted || "#867F74")
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.activeTab = index
                                }
                            }
                            Rectangle {
                                Layout.preferredWidth: dTabLbl.implicitWidth
                                height: 2
                                color: root.activeTab === index ? (colors.accent || "#D97757") : "transparent"
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: colors.border || "#1FECE6DC" }

                // Episodes tab (Series/Anime)
                ColumnLayout {
                    visible: root.isSeries && root.activeTab === 0
                    Layout.fillWidth: true
                    spacing: 14

                    // Season pills
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: root.d.seasons || []
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool active: backend.currentSeason === modelData.seasonNumber
                                height: 34
                                width: sLbl.implicitWidth + 24
                                radius: 10
                                color: active ? (colors.pillActiveBg || "#D97757") : (colors.surfaceLow || "#22211F")
                                border.color: active ? "transparent" : (colors.border || "#1FECE6DC")
                                Label {
                                    id: sLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Season %1").arg(modelData.seasonNumber)
                                    font.pixelSize: 13
                                    font.weight: active ? Font.Bold : Font.Medium
                                    color: active ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4")
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.selectSeason(modelData.seasonNumber)
                                }
                            }
                        }
                    }

                    Repeater {
                        model: backend.currentEpisodes || []
                        delegate: GlassSurface {
                            required property var modelData
                            readonly property var prog: backend.progressFor(root.d.id || "", root.d.type || "tv", modelData.season, modelData.episode)
                            readonly property bool watched: prog.completed || false

                            Layout.fillWidth: true
                            Layout.preferredHeight: 104
                            colors: root.colors
                            tier: "card"
                            radiusValue: colors.cardRadius !== undefined ? Math.min(colors.cardRadius, 12) : 12
                            hovered: epMouse.containsMouse

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 14

                                Rectangle {
                                    width: 152
                                    height: 84
                                    radius: 8
                                    color: colors.surfaceHigh || "#34312D"
                                    clip: true
                                    ClaudeMascot {
                                        anchors.centerIn: parent
                                        visible: epStill.status !== Image.Ready
                                        size: 30
                                        bodyColor: colors.accent || "#D97757"
                                        eyeColor: colors.bg || "#191918"
                                        animated: false
                                    }
                                    Image {
                                        id: epStill
                                        anchors.fill: parent
                                        source: modelData.stillUrl || ""
                                        sourceSize: Qt.size(304, 168)
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                    }
                                    Rectangle {
                                        visible: (prog.progress || 0) > 0.02
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                        height: 3; color: "#66000000"
                                        Rectangle { height: 3; width: parent.width * Math.min(1, prog.progress || 0); color: colors.accent || "#D97757" }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Label {
                                            text: modelData.episode + ". " + (modelData.name || "")
                                            font.pixelSize: 15
                                            font.weight: Font.Bold
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                            color: colors.textPrimary || "#EFEBE2"
                                        }
                                        Label {
                                            visible: (modelData.runtime || 0) > 0
                                            text: modelData.runtime + "m"
                                            font.pixelSize: 12
                                            color: colors.textMuted || "#867F74"
                                        }
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.overview || ""
                                        font.pixelSize: 12
                                        color: colors.textSecondary || "#B7B0A4"
                                        maximumLineCount: 2
                                        wrapMode: Text.WordWrap
                                        elide: Text.ElideRight
                                    }
                                }

                                // Mark watched toggle
                                Rectangle {
                                    width: 34; height: 34; radius: 17
                                    color: watched ? (colors.accent || "#D97757") : "transparent"
                                    border.color: watched ? "transparent" : (colors.border || "#33EFEBE2")
                                    Label { anchors.centerIn: parent; text: "✓"; font.pixelSize: 14; color: watched ? (colors.accentFg || "#191918") : (colors.textMuted || "#867F74") }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: backend.toggleEpisodeWatched(root.d, modelData.season, modelData.episode)
                                    }
                                }

                                // Play episode button
                                Rectangle {
                                    width: 38; height: 38; radius: 19
                                    color: colors.pillActiveBg || "#D97757"
                                    Label { anchors.centerIn: parent; text: "▶"; font.pixelSize: 12; color: colors.pillActiveFg || "#191918" }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.playRequested(root.d, modelData.season, modelData.episode)
                                    }
                                }
                            }

                            MouseArea {
                                id: epMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                z: -1
                                onClicked: root.playRequested(root.d, modelData.season, modelData.episode)
                            }
                        }
                    }
                }

                // Cast tab
                ColumnLayout {
                    visible: (root.isSeries && root.activeTab === 1) || (!root.isSeries && root.activeTab === 0)
                    Layout.fillWidth: true
                    spacing: 14

                    Label {
                        text: qsTr("Top Cast")
                        font.pixelSize: 16
                        font.weight: Font.Bold
                        color: colors.textPrimary || "#EFEBE2"
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 14
                        Repeater {
                            model: root.d.cast || []
                            delegate: Item {
                                id: castCard
                                required property var modelData
                                width: 170
                                height: 74
                                GlassSurface {
                                    anchors.fill: parent
                                    colors: root.colors
                                    tier: "card"
                                    radiusValue: 10
                                }
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 10
                                    Rectangle {
                                        width: 48; height: 48; radius: 24
                                        color: root.colors.surfaceHigh || "#34312D"
                                        clip: true
                                        Image {
                                            anchors.fill: parent
                                            source: castCard.modelData.profileUrl || ""
                                            sourceSize: Qt.size(96, 96)
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                        }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        Label {
                                            Layout.fillWidth: true
                                            text: castCard.modelData.name || ""
                                            font.pixelSize: 12
                                            font.weight: Font.Bold
                                            elide: Text.ElideRight
                                            color: root.colors.textPrimary || "#EFEBE2"
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: castCard.modelData.character || ""
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            color: root.colors.textMuted || "#867F74"
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // More like this tab
                Flow {
                    visible: (root.isSeries && root.activeTab === 2) || (!root.isSeries && root.activeTab === 1)
                    Layout.fillWidth: true
                    spacing: 18
                    Repeater {
                        model: root.d.recommendations || []
                        delegate: MediaCard {
                            required property var modelData
                            item: modelData
                            colors: root.colors
                            onClicked: function(m) { root.openItem(m) }
                        }
                    }
                }
            }
        }
    }
}
