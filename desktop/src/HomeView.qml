import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var colors: ({})
    property int heroIndex: 0
    property string categoryFilter: "all" // all | movie | tv | anime

    signal openDetails(var item)
    signal quickPlay(var item)

    readonly property var heroItem: {
        var list = backend.heroItems || [];
        if (list.length === 0)
            return null;
        return list[heroIndex % list.length];
    }

    readonly property var activeRows: {
        if (categoryFilter === "anime")
            return backend.animeRows || [];
        var rows = backend.homeRows || [];
        if (categoryFilter === "all")
            return rows;
        var filtered = [];
        for (var i = 0; i < rows.length; ++i) {
            var r = rows[i];
            var items = [];
            for (var j = 0; j < r.items.length; ++j) {
                var it = r.items[j];
                if (it.type === categoryFilter)
                    items.push(it);
            }
            if (items.length > 0)
                filtered.push({ title: r.title, eyebrow: r.eyebrow, items: items });
        }
        return filtered;
    }

    Timer {
        interval: 8500
        repeat: true
        running: root.visible && (backend.heroItems || []).length > 1
        onTriggered: root.heroIndex = (root.heroIndex + 1) % backend.heroItems.length
    }

    Flickable {
        id: scroll
        objectName: "homeScroll"
        anchors.fill: parent
        contentWidth: width
        contentHeight: mainCol.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        SmoothWheel {}

        ColumnLayout {
            id: mainCol
            width: scroll.width
            spacing: 28

            // Full-bleed Hero Spotlight Carousel
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(420, Math.min(540, root.height * 0.62))

                Image {
                    id: heroBackdrop
                    anchors.fill: parent
                    source: root.heroItem ? (root.heroItem.backdropUrl || root.heroItem.posterUrl || "") : ""
                    sourceSize: Qt.size(1280, 720)
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    opacity: status === Image.Ready ? 1.0 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 400 } }
                }

                // Bottom fade into app background
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#70191918" }
                        GradientStop { position: 0.35; color: "#1A191918" }
                        GradientStop { position: 0.72; color: "#BA191918" }
                        GradientStop { position: 1.0; color: colors.bg || "#191918" }
                    }
                }

                // Left editorial vignette
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "#D9191918" }
                        GradientStop { position: 0.48; color: "#55191918" }
                        GradientStop { position: 1.0; color: "transparent" }
                    }
                }

                // Friendly mascot empty/loading state when hero hasn't loaded yet
                ColumnLayout {
                    anchors.centerIn: parent
                    visible: root.heroItem === null
                    spacing: 14
                    ClaudeMascot {
                        Layout.alignment: Qt.AlignHCenter
                        size: 72
                        bodyColor: colors.accent || "#D97757"
                        eyeColor: colors.bg || "#191918"
                        thinking: backend.catalogLoading
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: backend.catalogLoading ? qsTr("Warming up your shelf…") : qsTr("No featured titles yet.")
                        font.pixelSize: 16
                        font.weight: Font.Medium
                        color: colors.textSecondary || "#B7B0A4"
                    }
                }

                // Hero content block
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 40
                    anchors.bottomMargin: 42
                    width: Math.min(620, parent.width - 120)
                    spacing: 14
                    visible: root.heroItem !== null

                    Image {
                        id: heroLogo
                        visible: root.heroItem && (root.heroItem.logoUrl || "").length > 0 && status === Image.Ready
                        source: root.heroItem ? (root.heroItem.logoUrl || "") : ""
                        sourceSize: Qt.size(480, 160)
                        Layout.maximumWidth: 360
                        Layout.maximumHeight: 112
                        fillMode: Image.PreserveAspectFit
                        horizontalAlignment: Image.AlignLeft
                        asynchronous: true
                    }

                    Label {
                        visible: !heroLogo.visible
                        Layout.fillWidth: true
                        text: root.heroItem ? root.heroItem.title : ""
                        font.pixelSize: 44
                        font.weight: Font.Black
                        wrapMode: Text.WordWrap
                        color: "#EFEBE2"
                    }

                    // Metadata badges line
                    RowLayout {
                        spacing: 10
                        Label {
                            visible: root.heroItem && (root.heroItem.year || 0) > 0
                            text: root.heroItem ? root.heroItem.year.toString() : ""
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: "#DDEFEBE2"
                        }
                        Rectangle {
                            width: 1; height: 12; color: "#44EFEBE2"
                            visible: root.heroItem && (root.heroItem.year || 0) > 0
                        }
                        Label {
                            text: {
                                var t = root.heroItem ? (root.heroItem.type || "movie") : "movie";
                                return t === "anime" ? qsTr("Anime") : (t === "tv" ? qsTr("TV Series") : qsTr("Movie"));
                            }
                            font.pixelSize: 13
                            color: "#DDEFEBE2"
                        }
                        Rectangle {
                            visible: root.heroItem && (root.heroItem.contentRating || "").length > 0
                            height: 20
                            width: certTxt.implicitWidth + 12
                            radius: 5
                            color: "#22191918"
                            border.color: "#55EFEBE2"
                            Label {
                                id: certTxt
                                anchors.centerIn: parent
                                text: root.heroItem ? (root.heroItem.contentRating || "") : ""
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: "#EFEBE2"
                            }
                        }
                        Rectangle {
                            visible: root.heroItem && (root.heroItem.rating || "").length > 0
                            height: 20
                            width: imdbTxt.implicitWidth + 12
                            radius: 5
                            color: "#CC191918"
                            border.color: "#88D97757"
                            Label {
                                id: imdbTxt
                                anchors.centerIn: parent
                                text: "IMDb " + (root.heroItem ? (root.heroItem.rating || "") : "")
                                font.pixelSize: 11
                                font.weight: Font.Bold
                                color: colors.accentWarm || "#E89373"
                            }
                        }
                        Rectangle {
                            visible: root.heroItem && (root.heroItem.rtRating || "").length > 0
                            height: 20
                            width: rtTxt.implicitWidth + 12
                            radius: 5
                            color: "#28D97757"
                            border.color: "#77D97757"
                            Label {
                                id: rtTxt
                                anchors.centerIn: parent
                                text: "RT " + (root.heroItem ? (root.heroItem.rtRating || "") : "")
                                font.pixelSize: 11
                                font.weight: Font.Bold
                                color: "#EFEBE2"
                            }
                        }
                    }

                    // Primary Hero Actions (Play · Details · + Watchlist)
                    RowLayout {
                        spacing: 12
                        Layout.topMargin: 4

                        Rectangle {
                            height: 44
                            width: playRow.implicitWidth + 44
                            radius: colors.pillRadius !== undefined ? colors.pillRadius : 22
                            color: playMouse.containsMouse ? (colors.accentWarm || "#E89373") : (colors.accent || "#D97757")
                            Behavior on color { ColorAnimation { duration: 120 } }
                            RowLayout {
                                id: playRow
                                anchors.centerIn: parent
                                spacing: 8
                                Label { text: "▶"; font.pixelSize: 13; color: colors.accentFg || "#191918" }
                                Label { text: qsTr("Play"); font.pixelSize: 14; font.weight: Font.Bold; color: colors.accentFg || "#191918" }
                            }
                            MouseArea {
                                id: playMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.heroItem) root.quickPlay(root.heroItem)
                            }
                        }

                        GlassSurface {
                            Layout.preferredHeight: 44
                            Layout.preferredWidth: infoRow.implicitWidth + 36
                            colors: root.colors
                            tier: "pill"
                            radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 22
                            hovered: infoMouse.containsMouse
                            RowLayout {
                                id: infoRow
                                anchors.centerIn: parent
                                spacing: 8
                                Rectangle {
                                    Layout.preferredWidth: 16
                                    Layout.preferredHeight: 16
                                    radius: 8
                                    color: "transparent"
                                    border.color: "#CCEFEBE2"
                                    border.width: 1
                                    Label { anchors.centerIn: parent; text: "i"; font.pixelSize: 10; font.weight: Font.Bold; color: "#EFEBE2" }
                                }
                                Label { text: qsTr("Details"); font.pixelSize: 14; font.weight: Font.DemiBold; color: "#EFEBE2" }
                            }
                            MouseArea {
                                id: infoMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.heroItem) root.openDetails(root.heroItem)
                            }
                        }

                        GlassSurface {
                            readonly property bool saved: root.heroItem
                                                          ? backend.isInBucket(root.heroItem.id, root.heroItem.type || "movie", "watchlist")
                                                          : false
                            Layout.preferredWidth: 44
                            Layout.preferredHeight: 44
                            colors: root.colors
                            tier: "pill"
                            radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 22
                            active: saved
                            hovered: addMouse.containsMouse
                            Label {
                                anchors.centerIn: parent
                                text: parent.saved ? "✓" : "+"
                                font.pixelSize: 20
                                font.weight: Font.Medium
                                color: parent.saved ? (colors.accentWarm || "#E89373") : "#EFEBE2"
                            }
                            MouseArea {
                                id: addMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.heroItem) backend.toggleBucket(root.heroItem, "watchlist")
                            }
                        }
                    }
                }

                // Vertical Hero Carousel Indicators (right edge)
                Column {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.rightMargin: 24
                    spacing: 8
                    visible: (backend.heroItems || []).length > 1

                    Repeater {
                        model: (backend.heroItems || []).length
                        delegate: Rectangle {
                            required property int index
                            width: 6
                            height: index === root.heroIndex ? 26 : 8
                            radius: 3
                            color: index === root.heroIndex ? (colors.accent || "#D97757") : "#55EFEBE2"
                            Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -4
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.heroIndex = index
                            }
                        }
                    }
                }
            }

            // Category Filter Strip (All · Movies · TV Series · Anime)
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 40
                Layout.rightMargin: 40
                spacing: 12

                Repeater {
                    model: [
                        { id: "all", label: qsTr("All") },
                        { id: "movie", label: qsTr("Movies") },
                        { id: "tv", label: qsTr("TV Series") },
                        { id: "anime", label: qsTr("Anime") }
                    ]
                    delegate: GlassSurface {
                        required property var modelData
                        readonly property bool isActive: root.categoryFilter === modelData.id
                        Layout.preferredHeight: 36
                        Layout.preferredWidth: catLbl.implicitWidth + 32
                        colors: root.colors
                        tier: "pill"
                        radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 18
                        hovered: catArea.containsMouse
                        Rectangle {
                            anchors.fill: parent
                            radius: parent.radiusValue
                            visible: parent.isActive
                            color: colors.pillActiveBg || "#D97757"
                        }
                        Label {
                            id: catLbl
                            anchors.centerIn: parent
                            text: modelData.label
                            font.pixelSize: 13
                            font.weight: parent.isActive ? Font.Bold : Font.Medium
                            color: parent.isActive ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4")
                        }
                        MouseArea {
                            id: catArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.categoryFilter = modelData.id
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                RowLayout {
                    visible: backend.catalogLoading
                    spacing: 8
                    ClaudeMascot {
                        size: 20
                        bodyColor: colors.accent || "#D97757"
                        eyeColor: colors.bg || "#191918"
                        thinking: true
                    }
                    Label {
                        text: qsTr("Refreshing catalog…")
                        font.pixelSize: 12
                        color: colors.textMuted || "#867F74"
                    }
                }
            }

            // Continue Watching row
            ColumnLayout {
                Layout.fillWidth: true
                visible: (backend.continueWatching || []).length > 0 && root.categoryFilter === "all"
                spacing: 14

                RowLayout {
                    Layout.leftMargin: 40
                    spacing: 12
                    Rectangle { width: 4; height: 22; radius: 2; color: colors.accent || "#D97757" }
                    Label {
                        text: qsTr("Continue Watching")
                        font.pixelSize: 20
                        font.weight: Font.Bold
                        color: colors.textPrimary || "#EFEBE2"
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 292
                    orientation: ListView.Horizontal
                    spacing: 18
                    clip: true
                    leftMargin: 40
                    rightMargin: 40
                    model: backend.continueWatching
                    SmoothWheel { horizontal: true }
                    delegate: MediaCard {
                        required property var modelData
                        item: modelData
                        progress: modelData.progress || 0
                        colors: root.colors
                        subtitleText: {
                            var pct = Math.round((modelData.progress || 0) * 100);
                            var ep = (modelData.season || 0) > 0
                                     ? "S" + String(modelData.season).padStart(2, "0") + "E" + String(modelData.episode).padStart(2, "0") + " · "
                                     : "";
                            return ep + (pct > 0 ? pct + "%" : qsTr("Resume"));
                        }
                        onClicked: function(m) { root.openDetails(m) }
                    }
                }
            }

            // Top 10 Today numbered rail (switches dynamically by category)
            ColumnLayout {
                Layout.fillWidth: true
                readonly property var activeTopTen: root.categoryFilter === "anime"
                                                    ? (backend.topTenAnimeItems || [])
                                                    : (root.categoryFilter === "tv"
                                                       ? (backend.topTenTvItems || [])
                                                       : (backend.topTenItems || []))
                visible: activeTopTen.length > 0
                spacing: 14

                RowLayout {
                    Layout.leftMargin: 40
                    spacing: 12
                    Rectangle { Layout.preferredWidth: 4; Layout.preferredHeight: 28; radius: 2; color: colors.accent || "#D97757" }
                    ColumnLayout {
                        spacing: 0
                        Label {
                            text: qsTr("Top 10 today")
                            font.pixelSize: 22
                            font.weight: Font.Bold
                            color: colors.textPrimary || "#EFEBE2"
                        }
                        Label {
                            text: qsTr("Updated daily")
                            font.pixelSize: 12
                            color: colors.textMuted || "#867F74"
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 300
                    orientation: ListView.Horizontal
                    spacing: 20
                    clip: true
                    leftMargin: 40
                    rightMargin: 40
                    model: parent.activeTopTen
                    SmoothWheel { horizontal: true }
                    delegate: MediaCard {
                        required property var modelData
                        required property int index
                        item: modelData
                        rank: index + 1
                        colors: root.colors
                        onClicked: function(m) { root.openDetails(m) }
                    }
                }
            }

            // Editorial Catalog Rows
            Repeater {
                model: root.activeRows
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 14

                    RowLayout {
                        Layout.leftMargin: 40
                        spacing: 12
                        Rectangle { width: 4; height: 22; radius: 2; color: colors.accent || "#D97757" }
                        ColumnLayout {
                            spacing: 0
                            Label {
                                visible: (modelData.eyebrow || "").length > 0
                                text: modelData.eyebrow || ""
                                font.pixelSize: 10
                                font.weight: Font.Bold
                                font.letterSpacing: 1.4
                                color: colors.accent || "#D97757"
                            }
                            Label {
                                text: modelData.title || ""
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: colors.textPrimary || "#EFEBE2"
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 294
                        orientation: ListView.Horizontal
                        spacing: 18
                        clip: true
                        leftMargin: 40
                        rightMargin: 40
                        model: modelData.items || []
                        SmoothWheel { horizontal: true }
                        delegate: MediaCard {
                            required property var modelData
                            item: modelData
                            colors: root.colors
                            onClicked: function(m) { root.openDetails(m) }
                        }
                    }
                }
            }

            // Cozy mascot sign-off at bottom of Home feed
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 12
                spacing: 10
                ClaudeMascot {
                    size: 28
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                }
                Label {
                    text: qsTr("euthopiar · you've reached the end of today's shelf")
                    font.pixelSize: 12
                    color: colors.textMuted || "#867F74"
                }
            }
        }
    }
}
