import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var item: ({})
    property int rank: 0
    property real progress: 0
    property string subtitleText: ""
    property real cardWidth: 164
    property real cardHeight: 246
    property bool showMeta: true
    property var colors: ({})

    signal clicked(var mediaItem)

    implicitWidth: rank > 0 ? cardWidth + 34 : cardWidth
    implicitHeight: cardHeight + (showMeta ? 46 : 0)

    readonly property bool isSaved: root.item && root.item.id
                                    ? backend.isInBucket(root.item.id, root.item.type || "movie", "watchlist")
                                    : false

    property bool hovered: hoverArea.containsMouse

    // Refined warm outlined Top-10 numeral tucked beside poster
    Text {
        visible: root.rank > 0
        text: root.rank.toString()
        anchors.left: parent.left
        anchors.bottom: posterFrame.bottom
        anchors.bottomMargin: -14
        font.pixelSize: 94
        font.weight: Font.Black
        color: "transparent"
        style: Text.Outline
        styleColor: hovered ? (colors.accent || "#D97757") : (colors.rankStroke || "#66ECE6DC")
        opacity: hovered ? 0.95 : 0.65
        Behavior on opacity { NumberAnimation { duration: 150 } }
    }

    Rectangle {
        id: posterFrame
        x: root.rank > 0 ? 34 : 0
        width: root.cardWidth
        height: root.cardHeight
        radius: colors.cardRadius !== undefined ? colors.cardRadius : 12
        color: colors.surfaceLow || "#22211F"
        border.color: root.hovered ? (colors.accent || "#D97757") : (colors.border || "#1FECE6DC")
        border.width: root.hovered ? 1.5 : 1
        clip: true

        scale: root.hovered ? 1.03 : 1.0
        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on border.color { ColorAnimation { duration: 150 } }

        Image {
            id: posterImg
            anchors.fill: parent
            source: root.item.posterUrl || ""
            sourceSize: Qt.size(Math.round(root.cardWidth * 2), Math.round(root.cardHeight * 2))
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            opacity: status === Image.Ready ? 1.0 : 0.0
            Behavior on opacity { NumberAnimation { duration: 220 } }
        }

        // Cute mascot placeholder while poster loads or is missing
        Rectangle {
            anchors.fill: parent
            visible: posterImg.status !== Image.Ready
            color: colors.surfaceMid || "#292825"
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                HearthMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 36
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                    animated: false
                }
                Label {
                    Layout.maximumWidth: posterFrame.width - 24
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    text: root.item.title || ""
                    color: colors.textMuted || "#867F74"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                }
            }
        }

        // Warm rating badge (top-right)
        Rectangle {
            visible: (root.item.rating || "").length > 0
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 8
            height: 22
            width: ratingLbl.implicitWidth + 12
            radius: 7
            color: "#D9191918"
            border.color: "#33ECE6DC"
            border.width: 1
            Label {
                id: ratingLbl
                anchors.centerIn: parent
                text: "★ " + (root.item.rating || "")
                font.pixelSize: 11
                font.weight: Font.DemiBold
                color: colors.accent || "#D97757"
            }
        }

        // Saved badge (top-left)
        Rectangle {
            visible: root.isSaved
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 8
            width: 22
            height: 22
            radius: 11
            color: colors.accent || "#D97757"
            Label {
                anchors.centerIn: parent
                text: "✓"
                font.pixelSize: 11
                font.bold: true
                color: "#191918"
            }
        }

        // Resume progress bar
        Rectangle {
            visible: root.progress > 0.01
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 4
            color: "#66000000"
            Rectangle {
                height: parent.height
                width: Math.max(6, parent.width * Math.min(1.0, root.progress))
                color: colors.accent || "#D97757"
            }
        }
    }

    ColumnLayout {
        visible: root.showMeta
        x: posterFrame.x
        y: posterFrame.height + 8
        width: root.cardWidth
        spacing: 2

        Label {
            Layout.fillWidth: true
            text: root.item.title || ""
            elide: Text.ElideRight
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: colors.textPrimary || "#EFEBE2"
        }

        Label {
            Layout.fillWidth: true
            elide: Text.ElideRight
            font.pixelSize: 11
            color: colors.textMuted || "#867F74"
            text: {
                if (root.subtitleText.length > 0)
                    return root.subtitleText;
                var parts = [];
                var t = root.item.type || "movie";
                parts.push(t === "anime" ? qsTr("Anime") : (t === "tv" ? qsTr("Series") : qsTr("Movie")));
                if ((root.item.year || 0) > 0)
                    parts.push(root.item.year.toString());
                return parts.join(" · ");
            }
        }
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked(root.item)
    }
}
