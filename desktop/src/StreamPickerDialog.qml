import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    property var colors: ({})
    property string qualityFilter: "all" // all | 4k | 1080p | multi
    property bool resumeEnabled: true

    anchors.centerIn: Overlay.overlay
    width: Math.min(840, parent ? parent.width - 64 : 780)
    height: Math.min(620, parent ? parent.height - 64 : 560)
    modal: true
    focus: true
    padding: 0
    onClosed: backend.cancelStreamSearch()

    Overlay.modal: Rectangle {
        color: colors.isLight ? "#55000000" : "#88121210"
    }

    readonly property var filteredStreams: {
        var list = backend.resolvedStreams || [];
        if (qualityFilter === "all")
            return list;
        var out = [];
        for (var i = 0; i < list.length; ++i) {
            var s = list[i];
            var q = (s.quality || "").toLowerCase();
            if (qualityFilter === "4k" && (q.indexOf("2160") >= 0 || q.indexOf("4k") >= 0))
                out.push(s);
            else if (qualityFilter === "1080p" && q.indexOf("1080") >= 0)
                out.push(s);
            else if (qualityFilter === "multi" && s.isMultiAudio)
                out.push(s);
        }
        return out;
    }

    background: GlassSurface {
        colors: root.colors
        tier: "modal"
        radiusValue: 18
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: backend.streamTarget && backend.streamTarget.title ? backend.streamTarget.title : qsTr("Select Stream")
                    font.pixelSize: 20
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    color: colors.textPrimary || "#EFEBE2"
                }
                Label {
                    font.pixelSize: 12
                    color: colors.textMuted || "#867F74"
                    text: {
                        var ep = backend.streamSeason > 0
                                 ? "S" + String(backend.streamSeason).padStart(2, "0") + "E" + String(backend.streamEpisode).padStart(2, "0") + " · "
                                 : "";
                        if (backend.streamsResolving)
                            return ep + qsTr("Searching %n provider(s)…", "", backend.pendingStreamPlugins);
                        return ep + qsTr("%n stream(s) found", "", (backend.resolvedStreams || []).length);
                    }
                }
            }

            GlassSurface {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                colors: root.colors
                tier: "pill"
                radiusValue: 17
                hovered: closeArea.containsMouse
                Label { anchors.centerIn: parent; text: "✕"; font.pixelSize: 13; color: colors.textPrimary || "#EFEBE2" }
                MouseArea { id: closeArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.close() }
            }
        }

        // Filter pills + Resume toggle
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [
                    { id: "all", label: qsTr("All") },
                    { id: "4k", label: qsTr("4K") },
                    { id: "1080p", label: qsTr("1080p") },
                    { id: "multi", label: qsTr("Multi-Audio") }
                ]
                delegate: GlassSurface {
                    required property var modelData
                    readonly property bool isActive: root.qualityFilter === modelData.id
                    Layout.preferredHeight: 32
                    Layout.preferredWidth: qLbl.implicitWidth + 24
                    colors: root.colors
                    tier: "pill"
                    radiusValue: 16
                    active: isActive
                    hovered: qArea.containsMouse
                    Rectangle {
                        anchors.fill: parent
                        radius: 16
                        visible: parent.isActive
                        color: colors.pillActiveBg || "#D97757"
                    }
                    Label {
                        id: qLbl
                        anchors.centerIn: parent
                        text: modelData.label
                        font.pixelSize: 12
                        font.bold: parent.isActive
                        color: parent.isActive ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4")
                    }
                    MouseArea { id: qArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.qualityFilter = modelData.id }
                }
            }
            Item { Layout.fillWidth: true }
            Label {
                text: root.resumeEnabled ? qsTr("Resume: On") : qsTr("Resume: Off")
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: root.resumeEnabled ? (colors.accent || "#D97757") : (colors.textMuted || "#867F74")
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.resumeEnabled = !root.resumeEnabled }
            }
        }

        // Stream list
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                visible: backend.streamsResolving && root.filteredStreams.length === 0
                spacing: 12
                ClaudeMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 58
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                    thinking: true
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Asking providers for streams…")
                    color: colors.textMuted || "#867F74"
                    font.pixelSize: 14
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: !backend.streamsResolving && root.filteredStreams.length === 0
                spacing: 12
                ClaudeMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 58
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: backend.enabledPluginCount === 0
                          ? qsTr("No plugins enabled. Open Settings and click Sync Official Plugins.")
                          : qsTr("No streams match this filter.")
                    color: colors.textMuted || "#867F74"
                    font.pixelSize: 14
                }
            }

            ListView {
                anchors.fill: parent
                clip: true
                spacing: 8
                model: root.filteredStreams
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                SmoothWheel {}

                delegate: Item {
                    id: streamRow
                    required property var modelData
                    width: ListView.view.width
                    height: 76

                    GlassSurface {
                        anchors.fill: parent
                        colors: root.colors
                        tier: "card"
                        radiusValue: 12
                        hovered: stMouse.containsMouse
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 14
                        spacing: 14

                        Rectangle {
                            Layout.preferredWidth: 78
                            Layout.preferredHeight: 44
                            radius: 8
                            color: (streamRow.modelData.quality || "").indexOf("2160") >= 0 ? "#28D97757" : "#18EFEBE2"
                            border.color: (streamRow.modelData.quality || "").indexOf("2160") >= 0 ? "#88D97757" : "#26EFEBE2"
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 0
                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: (streamRow.modelData.quality || "").indexOf("2160") >= 0 ? "4K" : (streamRow.modelData.quality || "AUTO")
                                    font.pixelSize: 13; font.weight: Font.Black
                                    color: (streamRow.modelData.quality || "").indexOf("2160") >= 0 ? (root.colors.accentWarm || "#E89373") : (root.colors.textPrimary || "#EFEBE2")
                                }
                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: streamRow.modelData.format || "MP4"
                                    font.pixelSize: 9; font.bold: true
                                    color: root.colors.textMuted || "#867F74"
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3
                            RowLayout {
                                spacing: 8
                                Label {
                                    text: (streamRow.modelData.provider || "").toUpperCase()
                                    font.pixelSize: 12; font.weight: Font.Bold
                                    color: root.colors.accent || "#D97757"
                                }
                                Label {
                                    visible: (streamRow.modelData.server || "").length > 0
                                    text: streamRow.modelData.server + ((streamRow.modelData.subServer || "").length > 0 ? " › " + streamRow.modelData.subServer : "")
                                    font.pixelSize: 13; font.weight: Font.DemiBold
                                    color: root.colors.textPrimary || "#EFEBE2"
                                }
                                Label {
                                    visible: (streamRow.modelData.size || "").length > 0
                                    text: "· " + streamRow.modelData.size
                                    font.pixelSize: 12; color: root.colors.textMuted || "#867F74"
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                color: root.colors.textSecondary || "#B7B0A4"
                                text: {
                                    const parts = [];
                                    if (streamRow.modelData.audioBadge) parts.push(streamRow.modelData.audioBadge);
                                    if (streamRow.modelData.streamType) parts.push(streamRow.modelData.streamType);
                                    const tags = streamRow.modelData.tags || [];
                                    for (let t = 0; t < tags.length; ++t) parts.push(tags[t]);
                                    return parts.join(" · ");
                                }
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 40
                            Layout.preferredHeight: 40
                            radius: 20
                            color: root.colors.pillActiveBg || "#D97757"
                            Label { anchors.centerIn: parent; text: "▶"; font.pixelSize: 13; color: root.colors.pillActiveFg || "#191918" }
                        }
                    }

                    MouseArea {
                        id: stMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            backend.playStream(streamRow.modelData, root.resumeEnabled);
                            root.close();
                        }
                    }
                }
            }
        }
    }
}
