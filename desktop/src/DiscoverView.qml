import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var colors: ({})
    property string mediaType: "movie"
    property int genreId: 0
    property string sortBy: "popularity.desc"

    signal openDetails(var item)

    function reload() {
        backend.discover(mediaType, genreId, 0, sortBy);
    }

    readonly property var genreModel: [
        { id: 0, label: qsTr("All Genres") },
        { id: 28, label: qsTr("Action") },
        { id: 12, label: qsTr("Adventure") },
        { id: 35, label: qsTr("Comedy") },
        { id: 18, label: qsTr("Drama") },
        { id: 878, label: qsTr("Sci-Fi") },
        { id: 53, label: qsTr("Thriller") },
        { id: 27, label: qsTr("Horror") },
        { id: 80, label: qsTr("Crime") },
        { id: 14, label: qsTr("Fantasy") },
        { id: 16, label: qsTr("Animation") }
    ]

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 40
        anchors.rightMargin: 40
        anchors.topMargin: 28
        spacing: 18

        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Label {
                text: qsTr("Discover")
                font.pixelSize: 38
                font.weight: Font.Black
                color: colors.textPrimary || "#EFEBE2"
            }
            Item { Layout.fillWidth: true }

            Repeater {
                model: [
                    { id: "movie", label: qsTr("Movies") },
                    { id: "tv", label: qsTr("TV Series") },
                    { id: "anime", label: qsTr("Anime") }
                ]
                delegate: GlassSurface {
                    required property var modelData
                    readonly property bool isActive: root.mediaType === modelData.id
                    Layout.preferredHeight: 36
                    Layout.preferredWidth: mlbl.implicitWidth + 28
                    colors: root.colors
                    tier: "pill"
                    radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 18
                    hovered: mArea.containsMouse
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radiusValue
                        visible: parent.isActive
                        color: colors.pillActiveBg || "#D97757"
                    }
                    Label {
                        id: mlbl
                        anchors.centerIn: parent
                        text: modelData.label
                        font.pixelSize: 13
                        font.weight: parent.isActive ? Font.Bold : Font.Medium
                        color: parent.isActive ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4")
                    }
                    MouseArea {
                        id: mArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.mediaType = modelData.id;
                            root.genreId = 0;
                            root.reload();
                        }
                    }
                }
            }
        }

        // Mood / Genre chips + sort selector
        Flow {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: root.genreModel
                delegate: Item {
                    id: genreChip
                    required property var modelData
                    readonly property bool isActive: root.genreId === modelData.id
                    readonly property real rVal: root.colors && root.colors.pillRadius !== undefined ? root.colors.pillRadius : 16
                    width: glbl.implicitWidth + 24
                    height: 32
                    GlassSurface {
                        anchors.fill: parent
                        colors: root.colors
                        tier: "pill"
                        radiusValue: genreChip.rVal
                        active: genreChip.isActive
                        hovered: gArea.containsMouse
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: genreChip.rVal
                        visible: genreChip.isActive
                        color: root.colors && root.colors.accent ? root.colors.accent : "#D97757"
                    }
                    Label {
                        id: glbl
                        anchors.centerIn: parent
                        text: genreChip.modelData.label
                        font.pixelSize: 12
                        font.weight: genreChip.isActive ? Font.Bold : Font.Medium
                        color: genreChip.isActive
                               ? (root.colors && root.colors.accentFg ? root.colors.accentFg : "#191918")
                               : (root.colors && root.colors.textSecondary ? root.colors.textSecondary : "#B7B0A4")
                    }
                    MouseArea {
                        id: gArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.genreId = genreChip.modelData.id;
                            root.reload();
                        }
                    }
                }
            }
        }

        RowLayout {
            spacing: 10
            Label { text: qsTr("Sort by"); font.pixelSize: 12; color: colors.textMuted || "#867F74" }
            Repeater {
                model: [
                    { id: "popularity.desc", label: qsTr("Popular") },
                    { id: "vote_average.desc", label: qsTr("Top Rated") },
                    { id: "primary_release_date.desc", label: qsTr("Newest") }
                ]
                delegate: GlassSurface {
                    required property var modelData
                    readonly property bool isActive: root.sortBy === modelData.id
                    Layout.preferredHeight: 28
                    Layout.preferredWidth: slbl.implicitWidth + 20
                    colors: root.colors
                    tier: "pill"
                    radiusValue: 8
                    active: isActive
                    hovered: sArea.containsMouse
                    Label {
                        id: slbl
                        anchors.centerIn: parent
                        text: modelData.label
                        font.pixelSize: 12
                        color: parent.isActive ? (colors.textPrimary || "#EFEBE2") : (colors.textSecondary || "#B7B0A4")
                    }
                    MouseArea {
                        id: sArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.sortBy = modelData.id;
                            root.reload();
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
                visible: backend.discoverLoading
                spacing: 12
                HearthMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 62
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                    thinking: true
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Loading discovery catalog…")
                    color: colors.textMuted || "#867F74"
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: !backend.discoverLoading && (backend.discoverResults || []).length === 0
                spacing: 12
                HearthMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 62
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Nothing found here yet. Try another genre.")
                    color: colors.textMuted || "#867F74"
                }
            }

            GridView {
                anchors.fill: parent
                visible: !backend.discoverLoading && (backend.discoverResults || []).length > 0
                cellWidth: 186
                cellHeight: 312
                clip: true
                model: backend.discoverResults
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                SmoothWheel {}

                delegate: MediaCard {
                    required property var modelData
                    item: modelData
                    colors: root.colors
                    onClicked: function(m) { root.openDetails(m) }
                }
            }
        }
    }
}
