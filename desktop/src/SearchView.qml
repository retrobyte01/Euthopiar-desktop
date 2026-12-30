import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var colors: ({})
    property string typeFilter: "all"
    property int yearFilter: 0

    signal openDetails(var item)

    function focusInput() {
        searchField.forceActiveFocus();
    }

    function runSearch() {
        backend.search(searchField.text, root.typeFilter, root.yearFilter);
    }

    Timer {
        id: debounce
        interval: 350
        onTriggered: root.runSearch()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 40
        anchors.rightMargin: 40
        anchors.topMargin: 28
        spacing: 18

        Label {
            text: qsTr("Find something.")
            font.pixelSize: 40
            font.weight: Font.Black
            color: colors.textPrimary || "#EFEBE2"
        }

        // Search input + type filters + year filter
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                colors: root.colors
                tier: "card"
                radiusValue: Math.min(colors.cardRadius !== undefined ? colors.cardRadius : 14, 14)
                hovered: searchField.activeFocus

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12
                    spacing: 10
                    Label { text: "⌕"; font.pixelSize: 20; color: colors.textMuted || "#867F74" }
                    TextInput {
                        id: searchField
                        Layout.fillWidth: true
                        color: colors.textPrimary || "#EFEBE2"
                        font.pixelSize: 15
                        clip: true
                        selectByMouse: true
                        onTextChanged: debounce.restart()
                        onAccepted: root.runSearch()
                        Label {
                            visible: searchField.text.length === 0
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Movies, series, anime…")
                            color: colors.textMuted || "#867F74"
                            font.pixelSize: 15
                        }
                    }
                    Label {
                        visible: searchField.text.length > 0
                        text: "✕"
                        font.pixelSize: 13
                        color: colors.textMuted || "#867F74"
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -6
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                searchField.text = "";
                                root.runSearch();
                            }
                        }
                    }
                }
            }

            // Year filter input
            GlassSurface {
                Layout.preferredWidth: 88
                Layout.preferredHeight: 44
                colors: root.colors
                tier: "pill"
                radiusValue: 12
                hovered: yearInput.activeFocus
                TextInput {
                    id: yearInput
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    verticalAlignment: TextInput.AlignVCenter
                    horizontalAlignment: TextInput.AlignHCenter
                    color: colors.textPrimary || "#EFEBE2"
                    font.pixelSize: 13
                    maximumLength: 4
                    validator: IntValidator { bottom: 1900; top: 2100 }
                    onTextChanged: {
                        var y = text.length === 4 ? parseInt(text, 10) : 0;
                        if (y !== root.yearFilter) {
                            root.yearFilter = y;
                            if (searchField.text.trim().length > 0)
                                debounce.restart();
                        }
                    }
                    Label {
                        visible: yearInput.text.length === 0
                        anchors.centerIn: parent
                        text: qsTr("Year")
                        color: colors.textMuted || "#867F74"
                        font.pixelSize: 13
                    }
                }
            }

            Repeater {
                model: [
                    { id: "all", label: qsTr("All") },
                    { id: "movie", label: qsTr("Movies") },
                    { id: "tv", label: qsTr("Series") },
                    { id: "anime", label: qsTr("Anime") }
                ]
                delegate: GlassSurface {
                    required property var modelData
                    readonly property bool isActive: root.typeFilter === modelData.id
                    Layout.preferredHeight: 40
                    Layout.preferredWidth: flbl.implicitWidth + 24
                    colors: root.colors
                    tier: "pill"
                    radiusValue: colors.pillRadius !== undefined ? colors.pillRadius : 20
                    hovered: fArea.containsMouse
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radiusValue
                        visible: parent.isActive
                        color: colors.pillActiveBg || "#D97757"
                    }
                    Label {
                        id: flbl
                        anchors.centerIn: parent
                        text: modelData.label
                        font.pixelSize: 13
                        font.weight: parent.isActive ? Font.Bold : Font.Medium
                        color: parent.isActive ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4")
                    }
                    MouseArea {
                        id: fArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.typeFilter = modelData.id;
                            if (searchField.text.trim().length > 0)
                                root.runSearch();
                        }
                    }
                }
            }
        }

        // Empty query -> Trending Today numbered list
        ColumnLayout {
            visible: searchField.text.trim().length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            RowLayout {
                spacing: 8
                HearthMascot {
                    size: 20
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                }
                Label {
                    text: qsTr("Trending today")
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: colors.textMuted || "#867F74"
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                model: backend.topTenItems
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                SmoothWheel {}

                delegate: Item {
                    id: trendRow
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 76

                    GlassSurface {
                        anchors.fill: parent
                        colors: root.colors
                        tier: "card"
                        radiusValue: Math.min(root.colors.cardRadius !== undefined ? root.colors.cardRadius : 12, 12)
                        hovered: rowMouse.containsMouse
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 16

                        Label {
                            Layout.preferredWidth: 42
                            text: (trendRow.index + 1 < 10 ? "0" : "") + (trendRow.index + 1)
                            font.pixelSize: 26
                            font.weight: Font.Black
                            color: trendRow.index < 3 ? (root.colors.accent || "#D97757") : (root.colors.textMuted || "#867F74")
                        }

                        Rectangle {
                            Layout.preferredWidth: 44
                            Layout.preferredHeight: 62
                            radius: 6
                            color: root.colors.surfaceLow || "#22211F"
                            clip: true
                            HearthMascot {
                                anchors.centerIn: parent
                                visible: trPoster.status !== Image.Ready
                                size: 22
                                bodyColor: root.colors.accent || "#D97757"
                                eyeColor: root.colors.bg || "#191918"
                                animated: false
                            }
                            Image {
                                id: trPoster
                                anchors.fill: parent
                                source: trendRow.modelData.posterUrl || ""
                                sourceSize: Qt.size(96, 136)
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                Layout.fillWidth: true
                                text: trendRow.modelData.title || ""
                                font.pixelSize: 15
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                                color: root.colors.textPrimary || "#EFEBE2"
                            }
                            Label {
                                font.pixelSize: 12
                                color: root.colors.textMuted || "#867F74"
                                text: {
                                    const t = trendRow.modelData.type === "anime" ? qsTr("Anime") : (trendRow.modelData.type === "tv" ? qsTr("Series") : qsTr("Movie"));
                                    return t + ((trendRow.modelData.year || 0) > 0 ? " · " + trendRow.modelData.year : "") + ((trendRow.modelData.rating || "").length > 0 ? " · ★ " + trendRow.modelData.rating : "");
                                }
                            }
                        }

                        Label {
                            text: "→"
                            font.pixelSize: 16
                            color: root.colors.accent || "#D97757"
                            visible: rowMouse.containsMouse
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openDetails(trendRow.modelData)
                    }
                }
            }
        }

        // Active search results grid
        Item {
            visible: searchField.text.trim().length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                visible: backend.searchLoading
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
                    text: qsTr("Searching…")
                    font.pixelSize: 15
                    color: colors.textMuted || "#867F74"
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: !backend.searchLoading && (backend.searchResults || []).length === 0
                spacing: 12
                HearthMascot {
                    Layout.alignment: Qt.AlignHCenter
                    size: 62
                    bodyColor: colors.accent || "#D97757"
                    eyeColor: colors.bg || "#191918"
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("No results found.")
                    font.pixelSize: 15
                    color: colors.textMuted || "#867F74"
                }
            }

            GridView {
                anchors.fill: parent
                visible: !backend.searchLoading && (backend.searchResults || []).length > 0
                cellWidth: 186
                cellHeight: 312
                clip: true
                model: backend.searchResults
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
