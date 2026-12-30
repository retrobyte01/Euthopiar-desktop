import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var colors: ({})
    property int activeTab: 0 // 0=Saved, 1=History, 2=Playlists
    property string bucketFilter: "all" // all | watchlist | favorites | completed
    property string sortBy: "recent" // recent | title | rating | year
    property string selectedPlaylistId: ""
    property string renamingPlaylistId: ""

    signal openDetails(var item)

    readonly property var savedItems: backend.libraryForBucket(bucketFilter, sortBy)

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 40
        anchors.rightMargin: 40
        anchors.topMargin: 28
        spacing: 18

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Library")
                font.pixelSize: 38
                font.weight: Font.Black
                color: colors.textPrimary || "#EFEBE2"
            }
            Item { Layout.fillWidth: true }
        }

        // Primary Tabs (Saved / History / Playlists)
        RowLayout {
            spacing: 28
            Repeater {
                model: [
                    { idx: 0, label: qsTr("Saved"), count: (backend.libraryItems || []).length },
                    { idx: 1, label: qsTr("History"), count: (backend.historyItems || []).length },
                    { idx: 2, label: qsTr("Playlists"), count: (backend.playlists || []).length }
                ]
                delegate: ColumnLayout {
                    required property var modelData
                    spacing: 8
                    Item {
                        Layout.preferredWidth: tabRow.implicitWidth
                        Layout.preferredHeight: tabRow.implicitHeight
                        RowLayout {
                            id: tabRow
                            anchors.centerIn: parent
                            spacing: 6
                            Label {
                                text: modelData.label
                                font.pixelSize: 15
                                font.weight: root.activeTab === modelData.idx ? Font.Bold : Font.Medium
                                color: root.activeTab === modelData.idx ? (colors.textPrimary || "#EFEBE2") : (colors.textMuted || "#867F74")
                            }
                            Label {
                                text: modelData.count.toString()
                                font.pixelSize: 12
                                color: colors.textMuted || "#867F74"
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.activeTab = modelData.idx
                        }
                    }
                    Rectangle {
                        Layout.preferredWidth: tabRow.implicitWidth
                        height: 2
                        color: root.activeTab === modelData.idx ? (colors.accent || "#D97757") : "transparent"
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: colors.border || "#1FECE6DC" }

        // TAB 0: Saved
        ColumnLayout {
            visible: root.activeTab === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Repeater {
                    model: [
                        { id: "all", label: qsTr("All") },
                        { id: "watchlist", label: qsTr("Watchlist") },
                        { id: "favorites", label: qsTr("Favorites") },
                        { id: "completed", label: qsTr("Completed") }
                    ]
                    delegate: GlassSurface {
                        required property var modelData
                        readonly property bool isActive: root.bucketFilter === modelData.id
                        Layout.preferredHeight: 34
                        Layout.preferredWidth: bLbl.implicitWidth + 28
                        colors: root.colors
                        tier: "pill"
                        radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 17
                        hovered: bArea.containsMouse
                        Rectangle { anchors.fill: parent; radius: parent.radiusValue; visible: parent.isActive; color: colors.pillActiveBg || "#D97757" }
                        Label {
                            id: bLbl
                            anchors.centerIn: parent
                            text: modelData.label
                            font.pixelSize: 13
                            font.weight: parent.isActive ? Font.Bold : Font.Medium
                            color: parent.isActive ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4")
                        }
                        MouseArea { id: bArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.bucketFilter = modelData.id }
                    }
                }
                Item { Layout.fillWidth: true }
                Repeater {
                    model: [
                        { id: "recent", label: qsTr("Recent") },
                        { id: "title", label: qsTr("A-Z") },
                        { id: "rating", label: qsTr("Rating") },
                        { id: "year", label: qsTr("Year") }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool active: root.sortBy === modelData.id
                        Layout.preferredHeight: 28; Layout.preferredWidth: sLbl.implicitWidth + 18; radius: 8
                        color: active ? (colors.surfaceHigh || "#34312D") : "transparent"
                        border.color: active ? (colors.borderActive || "#44D97757") : (colors.border || "#1FECE6DC")
                        Label { id: sLbl; anchors.centerIn: parent; text: modelData.label; font.pixelSize: 11; color: active ? (colors.textPrimary || "#EFEBE2") : (colors.textMuted || "#867F74") }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.sortBy = modelData.id }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.centerIn: parent
                    visible: root.savedItems.length === 0
                    spacing: 12
                    ClaudeMascot {
                        Layout.alignment: Qt.AlignHCenter
                        size: 64
                        bodyColor: colors.accent || "#D97757"
                        eyeColor: colors.bg || "#191918"
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Your library is empty. Save titles from Home or Search.")
                        font.pixelSize: 15
                        color: colors.textMuted || "#867F74"
                    }
                }

                GridView {
                    anchors.fill: parent
                    visible: root.savedItems.length > 0
                    cellWidth: 186
                    cellHeight: 312
                    clip: true
                    model: root.savedItems
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    SmoothWheel {}
                    delegate: Item {
                        required property var modelData
                        width: 174
                        height: 300
                        MediaCard {
                            item: modelData
                            colors: root.colors
                            onClicked: function(m) { root.openDetails(m) }
                        }
                        Rectangle {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.margins: 8
                            width: 24; height: 24; radius: 12
                            color: "#CC141210"
                            border.color: "#44F5EDE2"
                            Label { anchors.centerIn: parent; text: "✕"; font.pixelSize: 11; color: "#F5F0E8" }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.removeLibraryItem(modelData.id, modelData.type)
                            }
                        }
                    }
                }
            }
        }

        // TAB 1: History
        Item {
            visible: root.activeTab === 1
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                visible: (backend.historyItems || []).length === 0
                spacing: 12
                ClaudeMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 64
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Nothing watched yet. Play any title to track progress.")
                    font.pixelSize: 15
                    color: colors.textMuted || "#867F74"
                }
            }

            ListView {
                anchors.fill: parent
                visible: (backend.historyItems || []).length > 0
                clip: true
                spacing: 10
                model: backend.historyItems
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                SmoothWheel {}
                delegate: Item {
                    id: histRow
                    required property var modelData
                    width: ListView.view.width
                    height: 78
                    GlassSurface {
                        anchors.fill: parent
                        colors: root.colors
                        tier: "card"
                        radiusValue: 12
                        hovered: hMouse.containsMouse
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 14
                        Rectangle {
                            width: 42; height: 58; radius: 6; clip: true
                            color: root.colors.surfaceHigh || "#34312D"
                            ClaudeMascot {
                                anchors.centerIn: parent
                                visible: histPoster.status !== Image.Ready
                                size: 22
                                bodyColor: root.colors.accent || "#D97757"
                                eyeColor: root.colors.bg || "#191918"
                                animated: false
                            }
                            Image { id: histPoster; anchors.fill: parent; source: histRow.modelData.posterUrl || ""; sourceSize: Qt.size(96, 132); fillMode: Image.PreserveAspectCrop; asynchronous: true }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Label {
                                text: histRow.modelData.title || ""
                                font.pixelSize: 15; font.weight: Font.Bold
                                color: root.colors.textPrimary || "#EFEBE2"
                            }
                            Label {
                                font.pixelSize: 12; color: root.colors.textMuted || "#867F74"
                                text: {
                                    const ep = (histRow.modelData.season || 0) > 0
                                               ? "S" + String(histRow.modelData.season).padStart(2, "0") + "E" + String(histRow.modelData.episode).padStart(2, "0") + " · "
                                               : "";
                                    const pct = Math.round((histRow.modelData.progress || 0) * 100);
                                    return ep + (histRow.modelData.completed ? qsTr("Completed") : (pct + "%"));
                                }
                            }
                            Rectangle {
                                Layout.preferredWidth: 220; height: 3; radius: 2; color: "#28EFEBE2"
                                Rectangle { height: 3; radius: 2; width: parent.width * Math.min(1, histRow.modelData.progress || 0); color: root.colors.accent || "#D97757" }
                            }
                        }
                        Rectangle {
                            width: 32; height: 32; radius: 16; color: "transparent"
                            border.color: root.colors.border || "#1FECE6DC"
                            Label { anchors.centerIn: parent; text: "✕"; font.pixelSize: 12; color: root.colors.textMuted || "#867F74" }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.removeHistoryItem(histRow.modelData.id, histRow.modelData.type)
                            }
                        }
                    }
                    MouseArea {
                        id: hMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        z: -1
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openDetails(histRow.modelData)
                    }
                }
            }
        }

        // TAB 2: Playlists
        ColumnLayout {
            visible: root.activeTab === 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Rectangle {
                    Layout.preferredWidth: 300
                    height: 40
                    radius: 10
                    color: colors.surfaceMid || "#2A2825"
                    border.color: colors.border || "#1FECE6DC"
                    TextInput {
                        id: newPlaylistInput
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 14
                        verticalAlignment: TextInput.AlignVCenter
                        color: colors.textPrimary || "#EFEBE2"
                        font.pixelSize: 13
                        clip: true
                        onAccepted: {
                            if (text.trim().length > 0) {
                                root.selectedPlaylistId = backend.createPlaylist(text.trim());
                                text = "";
                            }
                        }
                        Label {
                            visible: newPlaylistInput.text.length === 0
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("New playlist name…")
                            color: colors.textMuted || "#867F74"
                            font.pixelSize: 13
                        }
                    }
                }
                Rectangle {
                    height: 40
                    width: crLbl.implicitWidth + 28
                    radius: 10
                    color: colors.pillActiveBg || "#D97757"
                    Label { id: crLbl; anchors.centerIn: parent; text: qsTr("Create"); font.pixelSize: 13; font.bold: true; color: colors.pillActiveFg || "#191918" }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (newPlaylistInput.text.trim().length > 0) {
                                root.selectedPlaylistId = backend.createPlaylist(newPlaylistInput.text.trim());
                                newPlaylistInput.text = "";
                            }
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.centerIn: parent
                    visible: (backend.playlists || []).length === 0
                    spacing: 12
                    ClaudeMascot {
                        Layout.alignment: Qt.AlignHCenter
                        size: 64
                        bodyColor: colors.accent || "#D97757"
                        eyeColor: colors.bg || "#191918"
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("No playlists yet. Create one above to organize titles.")
                        font.pixelSize: 15
                        color: colors.textMuted || "#867F74"
                    }
                }

                ListView {
                    anchors.fill: parent
                    visible: (backend.playlists || []).length > 0
                    clip: true
                    spacing: 14
                    model: backend.playlists
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    SmoothWheel {}
                    delegate: Item {
                    id: plCard
                    required property var modelData
                    width: ListView.view.width
                    implicitHeight: plCol.implicitHeight + 28
                    GlassSurface {
                        anchors.fill: parent
                        colors: root.colors
                        tier: "card"
                        radiusValue: 14
                    }

                    ColumnLayout {
                        id: plCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                visible: root.renamingPlaylistId !== plCard.modelData.id
                                text: plCard.modelData.name || ""
                                font.pixelSize: 17; font.weight: Font.Bold
                                color: root.colors.textPrimary || "#EFEBE2"
                            }
                            Rectangle {
                                visible: root.renamingPlaylistId === plCard.modelData.id
                                Layout.preferredWidth: 240; Layout.preferredHeight: 32; radius: 8
                                color: root.colors.isLight ? "#10000000" : "#18EFEBE2"; border.color: root.colors.borderActive || "#44D97757"
                                TextInput {
                                    anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                                    verticalAlignment: TextInput.AlignVCenter; color: root.colors.textPrimary || "#EFEBE2"
                                    text: plCard.modelData.name || ""
                                    onAccepted: {
                                        if (text.trim().length > 0)
                                            backend.renamePlaylist(plCard.modelData.id, text.trim());
                                        root.renamingPlaylistId = "";
                                    }
                                }
                            }
                            Label {
                                text: qsTr("%n item(s)", "", (plCard.modelData.items || []).length)
                                font.pixelSize: 12; color: root.colors.textMuted || "#867F74"
                            }
                            Item { Layout.fillWidth: true }
                            Rectangle {
                                Layout.preferredHeight: 28; Layout.preferredWidth: renLbl.implicitWidth + 18; radius: 8
                                color: root.colors.isLight ? "#12000000" : "#18EFEBE2"; border.color: root.colors.border || "#1FECE6DC"
                                Label { id: renLbl; anchors.centerIn: parent; text: qsTr("Rename"); font.pixelSize: 11; color: root.colors.textPrimary || "#EFEBE2" }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: root.renamingPlaylistId = (root.renamingPlaylistId === plCard.modelData.id ? "" : plCard.modelData.id)
                                }
                            }
                            Rectangle {
                                Layout.preferredHeight: 28; Layout.preferredWidth: delLbl.implicitWidth + 20; radius: 8
                                color: "#28D97757"; border.color: "#66D97757"
                                Label { id: delLbl; anchors.centerIn: parent; text: qsTr("Delete"); font.pixelSize: 11; color: root.colors.accentWarm || "#E89373" }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.deletePlaylist(plCard.modelData.id)
                                }
                            }
                        }

                        Flow {
                            id: plFlow
                            Layout.fillWidth: true
                            spacing: 14
                            readonly property string plId: plCard.modelData.id
                            Repeater {
                                model: plCard.modelData.items || []
                                delegate: Item {
                                    required property var modelData
                                    width: 124
                                    height: 230
                                    MediaCard {
                                        item: modelData
                                        cardWidth: 124
                                        cardHeight: 186
                                        colors: root.colors
                                        onClicked: function(m) { root.openDetails(m) }
                                    }
                                    Rectangle {
                                        anchors.top: parent.top
                                        anchors.left: parent.left
                                        anchors.margins: 6
                                        width: 22; height: 22; radius: 11
                                        color: "#CC191918"
                                        border.color: "#44EFEBE2"
                                        Label { anchors.centerIn: parent; text: "✕"; font.pixelSize: 10; color: "#EFEBE2" }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: backend.removeFromPlaylist(plFlow.plId, modelData.id, modelData.type)
                                        }
                                    }
                                }
                            }
                        }
                    }
                    }
                }
            }
        }
    }
}
