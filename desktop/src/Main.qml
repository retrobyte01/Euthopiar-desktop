import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1280
    height: 820
    minimumWidth: 920
    minimumHeight: 620
    visible: true
    title: "Euthopiar"
    color: colors.bg

    readonly property bool useSystemTheme: backend.appearanceMode === "system"
    readonly property bool isLight: useSystemTheme && theme.light
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    // Disable single-key shortcuts whenever a text input holds keyboard focus
    // so typing "q", "s", "1"-"4", "/", or "?" never triggers navigation/quit.
    readonly property bool typingInField: {
        var f = win.activeFocusItem;
        if (!f) return false;
        return f instanceof TextInput || f instanceof TextEdit;
    }

    readonly property var colors: useSystemTheme ? ({
        isLight: theme.light,
        glassStyle: backend.glassStyle || "liquid",
        glassIntensity: backend.glassIntensity,
        blurSource: blurredBackdrop,
        bg: theme.background,
        surfaceLow: theme.light ? "#F2EFEA" : "#22211F",
        surfaceMid: theme.light ? "#E6E1D9" : "#2A2825",
        surfaceHigh: theme.light ? "#DAD3C9" : "#34312D",
        accent: theme.accent,
        accentWarm: "#E89373",
        accentFg: theme.accentForeground,
        textPrimary: theme.foreground,
        textSecondary: theme.light ? "#3C3833" : "#B7B0A4",
        textMuted: theme.light ? "#6A645C" : "#867F74",
        border: theme.light ? "#20000000" : "#1FECE6DC",
        borderActive: theme.light ? "#44000000" : "#44D97757",
        pillActiveBg: theme.accent,
        pillActiveFg: theme.accentForeground,
        rankStroke: theme.light ? "#66000000" : "#66ECE6DC",
        cardRadius: theme.radius > 0 ? theme.radius : 12,
        pillRadius: theme.radius > 0 ? Math.max(theme.radius, 12) : 20
    }) : ({
        isLight: false,
        glassStyle: backend.glassStyle || "liquid",
        glassIntensity: backend.glassIntensity,
        blurSource: blurredBackdrop,
        bg: "#191918",
        surfaceLow: "#22211F",
        surfaceMid: "#2A2825",
        surfaceHigh: "#34312D",
        accent: "#D97757",
        accentWarm: "#E89373",
        accentFg: "#191918",
        textPrimary: "#EFEBE2",
        textSecondary: "#B7B0A4",
        textMuted: "#867F74",
        border: "#1FECE6DC",
        borderActive: "#44D97757",
        pillActiveBg: "#D97757",
        pillActiveFg: "#191918",
        rankStroke: "#66ECE6DC",
        cardRadius: theme.radius > 0 ? theme.radius : 12,
        pillRadius: 20
    })

    Material.theme: win.isLight ? Material.Light : Material.Dark
    Material.accent: colors.accent
    Material.background: colors.bg
    Material.foreground: colors.textPrimary

    property string currentPage: "home" // home | search | discover | library | settings | details
    property string previousPage: "home"
    property var playlistTarget: ({})

    function navigate(page) {
        if (page === currentPage)
            return;
        if (currentPage !== "details")
            previousPage = currentPage;
        currentPage = page;
        if (page === "search")
            searchView.focusInput();
    }

    function showDetails(item) {
        if (currentPage !== "details")
            previousPage = currentPage;
        backend.openDetails(item);
        currentPage = "details";
    }

    function requestPlay(item, season, episode) {
        backend.findStreams(item, season, episode);
        streamPicker.open();
    }

    Shortcut { sequence: "1"; enabled: !win.typingInField; onActivated: win.navigate("home") }
    Shortcut { sequence: "2"; enabled: !win.typingInField; onActivated: win.navigate("search") }
    Shortcut { sequence: "3"; enabled: !win.typingInField; onActivated: win.navigate("discover") }
    Shortcut { sequence: "4"; enabled: !win.typingInField; onActivated: win.navigate("library") }
    Shortcut { sequence: "S"; enabled: !win.typingInField; onActivated: win.navigate("settings") }
    Shortcut { sequence: "/"; enabled: !win.typingInField; onActivated: win.navigate("search") }
    Shortcut { sequence: "?"; enabled: !win.typingInField; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.typingInField; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (streamPicker.opened)
                streamPicker.close();
            else if (playlistPopup.opened)
                playlistPopup.close();
            else if (help.opened)
                help.close();
            else if (win.currentPage === "details")
                win.currentPage = win.previousPage;
        }
    }

    // Live GPU-blurred backdrop (ambient glows + active artwork) so Liquid and
    // Frosted Glass surfaces genuinely refract rich color and light behind them.
    Item {
        id: rawBackdrop
        anchors.fill: parent
        visible: false

        Rectangle {
            anchors.fill: parent
            color: win.colors.bg
        }

        // Diffused artwork layer behind every page
        Image {
            anchors.fill: parent
            source: {
                if (win.currentPage === "details" && backend.currentDetails && backend.currentDetails.backdropUrl)
                    return backend.currentDetails.backdropUrl;
                return (backend.heroItems || []).length > 0 ? (backend.heroItems[0].backdropUrl || "") : "";
            }
            fillMode: Image.PreserveAspectCrop
            opacity: win.colors.glassStyle === "liquid"
                     ? (win.isLight ? 0.30 : 0.44)
                     : (win.isLight ? 0.16 : 0.24)
            asynchronous: true
        }

        Canvas {
            anchors.fill: parent
            property color glowA: win.colors.accent
            property color glowB: win.colors.accentWarm || "#E89373"
            property bool lightMode: win.isLight
            property bool liquidMode: win.colors.glassStyle === "liquid"
            onGlowAChanged: requestPaint()
            onGlowBChanged: requestPaint()
            onLightModeChanged: requestPaint()
            onLiquidModeChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);

                const a1 = liquidMode ? (lightMode ? 0.24 : 0.28) : (lightMode ? 0.11 : 0.13);
                const a2 = liquidMode ? (lightMode ? 0.18 : 0.22) : (lightMode ? 0.08 : 0.10);

                const r1 = Math.max(width, height) * 0.56;
                const g1 = ctx.createRadialGradient(width * 0.18, height * 0.12, 0, width * 0.18, height * 0.12, r1);
                g1.addColorStop(0.0, Qt.rgba(glowA.r, glowA.g, glowA.b, a1));
                g1.addColorStop(0.50, Qt.rgba(glowB.r, glowB.g, glowB.b, a1 * 0.42));
                g1.addColorStop(1.0, "rgba(0,0,0,0)");
                ctx.fillStyle = g1;
                ctx.fillRect(0, 0, width, height);

                const r2 = Math.max(width, height) * 0.52;
                const g2 = ctx.createRadialGradient(width * 0.84, height * 0.82, 0, width * 0.84, height * 0.82, r2);
                g2.addColorStop(0.0, Qt.rgba(glowB.r, glowB.g, glowB.b, a2));
                g2.addColorStop(0.55, Qt.rgba(glowA.r, glowA.g, glowA.b, a2 * 0.38));
                g2.addColorStop(1.0, "rgba(0,0,0,0)");
                ctx.fillStyle = g2;
                ctx.fillRect(0, 0, width, height);

                if (liquidMode) {
                    const r3 = Math.max(width, height) * 0.36;
                    const g3 = ctx.createRadialGradient(width * 0.52, height * 0.44, 0, width * 0.52, height * 0.44, r3);
                    g3.addColorStop(0.0, Qt.rgba(glowA.r, glowA.g, glowA.b, lightMode ? 0.12 : 0.14));
                    g3.addColorStop(1.0, "rgba(0,0,0,0)");
                    ctx.fillStyle = g3;
                    ctx.fillRect(0, 0, width, height);
                }
            }
        }
    }

    MultiEffect {
        id: blurredBackdrop
        anchors.fill: parent
        visible: win.colors.glassStyle !== "solid"
        source: rawBackdrop
        blurEnabled: true
        blur: win.colors.glassStyle === "liquid" ? 1.0 : 0.78
        blurMax: 64
        saturation: win.colors.glassStyle === "liquid" ? 0.35 : 0.12
        autoPaddingEnabled: false
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        // Main page stack (leaves room below floating top bar except on Hero/Details)
        Item {
            anchors.fill: parent
            anchors.topMargin: (win.currentPage === "home" || win.currentPage === "details") ? 0 : 76

            HomeView {
                anchors.fill: parent
                visible: win.currentPage === "home"
                colors: win.colors
                onOpenDetails: function(m) { win.showDetails(m) }
                onQuickPlay: function(m) {
                    if (m.type === "movie") {
                        win.requestPlay(m, 0, 0);
                    } else {
                        var next = backend.nextEpisodeFor(m.id, m.type || "tv");
                        win.requestPlay(m, next.season || 1, next.episode || 1);
                    }
                }
            }

            SearchView {
                id: searchView
                anchors.fill: parent
                visible: win.currentPage === "search"
                colors: win.colors
                onOpenDetails: function(m) { win.showDetails(m) }
            }

            DiscoverView {
                anchors.fill: parent
                visible: win.currentPage === "discover"
                colors: win.colors
                onOpenDetails: function(m) { win.showDetails(m) }
            }

            LibraryView {
                anchors.fill: parent
                visible: win.currentPage === "library"
                colors: win.colors
                onOpenDetails: function(m) { win.showDetails(m) }
            }

            SettingsView {
                anchors.fill: parent
                visible: win.currentPage === "settings"
                colors: win.colors
            }

            DetailsView {
                anchors.fill: parent
                visible: win.currentPage === "details"
                colors: win.colors
                onBackRequested: win.currentPage = win.previousPage
                onPlayRequested: function(m, s, e) { win.requestPlay(m, s, e) }
                onOpenItem: function(m) { win.showDetails(m) }
                onOpenPlaylistPicker: function(m) {
                    win.playlistTarget = m;
                    playlistPopup.open();
                }
            }
        }

        // Floating Terracotta Hearth Glass Top Bar
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 76
            color: (win.currentPage === "home" || win.currentPage === "details")
                   ? (colors.glassStyle === "liquid" ? "transparent" : (win.isLight ? "#44FAF6F0" : "#44191918"))
                   : "transparent"
            visible: win.currentPage !== "details"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 36
                anchors.rightMargin: 36
                spacing: 20

                // Wordmark with animated Claude mascot
                Item {
                    Layout.preferredWidth: wordmarkRow.implicitWidth
                    Layout.preferredHeight: 36
                    RowLayout {
                        id: wordmarkRow
                        anchors.centerIn: parent
                        spacing: 9
                        ClaudeMascot {
                            size: 28
                            bodyColor: colors.accent
                            eyeColor: colors.bg
                            thinking: backend.catalogLoading || backend.searchLoading || backend.discoverLoading || backend.streamsResolving
                        }
                        Label {
                            text: "euthopiar"
                            font.pixelSize: 19
                            font.weight: Font.Bold
                            font.letterSpacing: 0.6
                            color: (win.currentPage === "home" && !win.isLight) ? "#EFEBE2" : colors.textPrimary
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: win.navigate("home")
                    }
                }

                Item { Layout.fillWidth: true }

                // Floating Frosted/Liquid Glass Nav Dock
                GlassSurface {
                    Layout.preferredWidth: navRow.implicitWidth + 14
                    Layout.preferredHeight: 46
                    colors: win.colors
                    tier: "chrome"
                    radiusValue: 23

                    RowLayout {
                        id: navRow
                        anchors.centerIn: parent
                        spacing: 4

                        Repeater {
                            model: [
                                { id: "home", label: qsTr("Home") },
                                { id: "search", label: qsTr("Search") },
                                { id: "discover", label: qsTr("Discover") },
                                { id: "library", label: qsTr("Library") }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool active: win.currentPage === modelData.id
                                Layout.preferredHeight: 34
                                Layout.preferredWidth: nLbl.implicitWidth + 28
                                radius: 17
                                color: active
                                       ? colors.pillActiveBg
                                       : (nMouse.containsMouse ? (win.isLight ? "#14000000" : "#1CECE6DC") : "transparent")
                                Behavior on color { ColorAnimation { duration: 120 } }
                                Label {
                                    id: nLbl
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    font.pixelSize: 13
                                    font.weight: active ? Font.Bold : Font.Medium
                                    color: active ? colors.pillActiveFg : (win.isLight ? "#3C3833" : colors.textSecondary)
                                }
                                MouseArea {
                                    id: nMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: win.navigate(modelData.id)
                                }
                            }
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                // Playing indicator + Profile dot + Settings glass pill
                RowLayout {
                    spacing: 10

                    Rectangle {
                        visible: backend.isPlaying
                        Layout.preferredHeight: 34
                        Layout.preferredWidth: plInd.implicitWidth + 22
                        radius: 17
                        color: "#33D97757"
                        border.color: "#88D97757"
                        Label {
                            id: plInd
                            anchors.centerIn: parent
                            text: qsTr("● Playing")
                            font.pixelSize: 11
                            font.bold: true
                            color: colors.accentWarm || "#E89373"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: backend.stopPlayback()
                        }
                    }

                    // Signed-in account pill
                    GlassSurface {
                        visible: backend.signedIn
                        Layout.preferredHeight: 36
                        Layout.preferredWidth: accRow.implicitWidth + 20
                        colors: win.colors
                        tier: "pill"
                        radiusValue: 18
                        RowLayout {
                            id: accRow
                            anchors.centerIn: parent
                            spacing: 6
                            Rectangle {
                                Layout.preferredWidth: 18
                                Layout.preferredHeight: 18
                                radius: 9
                                color: colors.accent
                                Label {
                                    anchors.centerIn: parent
                                    text: (backend.accountName || backend.accountEmail || "U").charAt(0).toUpperCase()
                                    font.pixelSize: 10
                                    font.bold: true
                                    color: colors.accentFg
                                }
                            }
                            Label {
                                text: backend.accountName || backend.accountEmail
                                font.pixelSize: 12
                                color: colors.textPrimary
                                elide: Text.ElideRight
                                Layout.maximumWidth: 110
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.navigate("settings")
                        }
                    }

                    GlassSurface {
                        Layout.preferredHeight: 38
                        Layout.preferredWidth: stLbl.implicitWidth + 26
                        colors: win.colors
                        tier: "chrome"
                        radiusValue: 19
                        active: win.currentPage === "settings"
                        hovered: stArea.containsMouse
                        Label {
                            id: stLbl
                            anchors.centerIn: parent
                            text: "⚙ " + qsTr("Settings")
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: colors.textPrimary
                        }
                        MouseArea {
                            id: stArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.navigate("settings")
                        }
                    }
                }
            }
        }

        // Bottom frosted toast notification
        GlassSurface {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 28
            visible: backend.statusMessage.length > 0
            height: 42
            width: Math.min(parent.width - 64, toastLbl.implicitWidth + 40)
            colors: win.colors
            tier: "modal"
            radiusValue: 21
            Label {
                id: toastLbl
                anchors.centerIn: parent
                text: backend.statusMessage
                font.pixelSize: 13
                font.weight: Font.Medium
                color: colors.textPrimary
            }
        }
    }

    StreamPickerDialog {
        id: streamPicker
        objectName: "streamPicker"
        colors: win.colors
    }

    // Add to playlist glass dialog
    Popup {
        id: playlistPopup
        anchors.centerIn: Overlay.overlay
        width: 390
        modal: true
        focus: true
        padding: 22
        Overlay.modal: Rectangle { color: win.isLight ? "#55000000" : "#88121210" }
        background: GlassSurface { colors: win.colors; tier: "modal"; radiusValue: 16 }
        ColumnLayout {
            width: parent.width
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            Label { text: qsTr("Add to Playlist"); font.pixelSize: 17; font.bold: true; color: colors.textPrimary }
            RowLayout {
                visible: (backend.playlists || []).length === 0
                spacing: 12
                ClaudeMascot {
                    size: 36
                    bodyColor: colors.accent
                    eyeColor: colors.bg
                }
                Label {
                    text: qsTr("Create a playlist in Library first.")
                    font.pixelSize: 13; color: colors.textMuted
                }
            }
            Repeater {
                model: backend.playlists || []
                delegate: GlassSurface {
                    required property var modelData
                    readonly property bool inside: win.playlistTarget && win.playlistTarget.id
                                                   ? backend.isInPlaylist(modelData.id, win.playlistTarget.id, win.playlistTarget.type || "movie")
                                                   : false
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    colors: win.colors
                    tier: "pill"
                    radiusValue: 10
                    active: inside
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14
                        Label { text: modelData.name || ""; Layout.fillWidth: true; color: colors.textPrimary; font.pixelSize: 13 }
                        Label { text: inside ? "✓" : "+"; color: inside ? colors.accent : colors.textMuted; font.bold: true }
                    }
                    MouseArea {
                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (inside)
                                backend.removeFromPlaylist(modelData.id, win.playlistTarget.id, win.playlistTarget.type || "movie");
                            else
                                backend.addToPlaylist(modelData.id, win.playlistTarget);
                        }
                    }
                }
            }
        }
    }

    // Shortcuts glass overlay
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 26
        Overlay.modal: Rectangle { color: win.isLight ? "#55000000" : "#88121210" }
        background: GlassSurface { colors: win.colors; tier: "modal"; radiusValue: 16 }

        ColumnLayout {
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Keyboard Shortcuts")
                font.pixelSize: 18; font.bold: true
                color: colors.textPrimary
                Layout.bottomMargin: 6
            }

            Repeater {
                model: [
                    { keys: "1 / 2 / 3 / 4", action: qsTr("Switch Home / Search / Discover / Library") },
                    { keys: "/", action: qsTr("Focus search") },
                    { keys: "S", action: qsTr("Open settings & plugins") },
                    { keys: "Escape", action: qsTr("Close dialog or go back") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q / Ctrl+Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24
                    Label { Layout.preferredWidth: 120; text: modelData.keys; color: colors.accent; font.bold: true }
                    Label { text: modelData.action; color: colors.textPrimary }
                }
            }
        }
    }
}
