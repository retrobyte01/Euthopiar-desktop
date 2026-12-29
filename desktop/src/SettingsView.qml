import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var colors: ({})

    Flickable {
        id: scroll
        anchors.fill: parent
        contentWidth: width
        contentHeight: col.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        SmoothWheel {}

        ColumnLayout {
            id: col
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 40
            anchors.rightMargin: 40
            anchors.topMargin: 28
            spacing: 22

            Label {
                text: qsTr("Settings")
                font.pixelSize: 38
                font.weight: Font.Black
                color: colors.textPrimary || "#EFEBE2"
            }

            // Account & Google Cloud Sync
            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredHeight: syncCol.implicitHeight + 36
                colors: root.colors
                tier: "card"
                radiusValue: 16

                ColumnLayout {
                    id: syncCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 20
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        ClaudeMascot {
                            size: 44
                            bodyColor: colors.accent || "#D97757"
                            eyeColor: colors.bg || "#191918"
                            thinking: backend.syncBusy
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: qsTr("Account & Cloud Sync")
                                font.pixelSize: 18; font.weight: Font.Bold
                                color: colors.textPrimary || "#EFEBE2"
                            }
                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                font.pixelSize: 12
                                color: colors.textMuted || "#867F74"
                                text: backend.signedIn
                                      ? (backend.accountName + " (" + backend.accountEmail + ")" + (backend.lastSyncedText.length > 0 ? " · " + qsTr("Last synced %1").arg(backend.lastSyncedText) : ""))
                                      : qsTr("Sign in with Google to sync Watchlist, History, and Playlists via Supabase (compatible with Euthopiar Mobile/TV schema).")
                            }
                        }

                        Rectangle {
                            visible: !backend.signedIn
                            Layout.preferredHeight: 38
                            Layout.preferredWidth: gBtnLbl.implicitWidth + 32
                            radius: 19
                            color: backend.syncBusy ? (colors.surfaceHigh || "#34312D") : (colors.pillActiveBg || "#D97757")
                            Label {
                                id: gBtnLbl
                                anchors.centerIn: parent
                                text: backend.syncBusy ? qsTr("Waiting for browser…") : qsTr("Sign in with Google")
                                font.pixelSize: 13; font.weight: Font.Bold
                                color: backend.syncBusy ? (colors.textPrimary || "#EFEBE2") : (colors.pillActiveFg || "#191918")
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (backend.syncBusy) {
                                        backend.cancelSignIn();
                                        return;
                                    }
                                    backend.setSetting("supabaseUrl", supabaseUrlInput.text.trim());
                                    backend.setSetting("supabaseAnonKey", supabaseKeyInput.text.trim());
                                    backend.setSetting("googleClientId", googleClientIdInput.text.trim());
                                    backend.signInWithGoogle();
                                }
                            }
                        }

                        Rectangle {
                            visible: backend.signedIn
                            Layout.preferredHeight: 36
                            Layout.preferredWidth: snLbl.implicitWidth + 24
                            radius: 18
                            color: colors.accent || "#D97757"
                            Label { id: snLbl; anchors.centerIn: parent; text: backend.syncBusy ? qsTr("Syncing…") : qsTr("Sync Now"); font.pixelSize: 12; font.bold: true; color: colors.accentFg || "#191918" }
                            MouseArea { anchors.fill: parent; enabled: !backend.syncBusy; cursorShape: Qt.PointingHandCursor; onClicked: backend.syncNow() }
                        }

                        Rectangle {
                            visible: backend.signedIn
                            Layout.preferredHeight: 36
                            Layout.preferredWidth: soLbl.implicitWidth + 22
                            radius: 18
                            color: "transparent"
                            border.color: colors.borderActive || "#44D97757"
                            Label { id: soLbl; anchors.centerIn: parent; text: qsTr("Sign Out"); font.pixelSize: 12; color: colors.textPrimary || "#EFEBE2" }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.signOut() }
                        }
                    }

                    Label {
                        visible: backend.syncError.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: backend.syncError
                        font.pixelSize: 12
                        color: colors.accentWarm || "#E89373"
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label { text: qsTr("Supabase URL"); Layout.preferredWidth: 160; font.pixelSize: 12; color: colors.textSecondary || "#B3B3BD" }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 34; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                id: supabaseUrlInput
                                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true; selectByMouse: true
                                text: backend.supabaseUrl
                                onEditingFinished: backend.setSetting("supabaseUrl", text.trim())
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label { text: qsTr("Supabase Anon Key"); Layout.preferredWidth: 160; font.pixelSize: 12; color: colors.textSecondary || "#B3B3BD" }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 34; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                id: supabaseKeyInput
                                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true; selectByMouse: true; echoMode: TextInput.Password
                                text: backend.supabaseAnonKey
                                onEditingFinished: backend.setSetting("supabaseAnonKey", text.trim())
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label { text: qsTr("Google Client ID"); Layout.preferredWidth: 160; font.pixelSize: 12; color: colors.textSecondary || "#B3B3BD" }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 34; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                id: googleClientIdInput
                                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true; selectByMouse: true
                                text: backend.googleClientId
                                onEditingFinished: backend.setSetting("googleClientId", text.trim())
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Rectangle {
                            Layout.preferredHeight: 34; Layout.preferredWidth: exLbl.implicitWidth + 24; radius: 10
                            color: colors.isLight ? "#12000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            Label { id: exLbl; anchors.centerIn: parent; text: qsTr("Export Local Backup"); font.pixelSize: 12; font.weight: Font.Medium; color: colors.textPrimary || "#FFFFFF" }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.exportBackup("") }
                        }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 34; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                id: importPathInput
                                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true
                                Label {
                                    visible: importPathInput.text.length === 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Backup JSON file path to import…")
                                    color: colors.textMuted || "#8A8A96"; font.pixelSize: 12
                                }
                            }
                        }
                        Rectangle {
                            Layout.preferredHeight: 34; Layout.preferredWidth: imLbl.implicitWidth + 24; radius: 10
                            color: colors.isLight ? "#12000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            Label { id: imLbl; anchors.centerIn: parent; text: qsTr("Import"); font.pixelSize: 12; font.bold: true; color: colors.textPrimary || "#FFFFFF" }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (importPathInput.text.trim().length > 0 && backend.importBackup(importPathInput.text.trim()))
                                        importPathInput.text = "";
                                }
                            }
                        }
                    }
                }
            }

            // Appearance, Glass Theme & Region section
            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredHeight: appCol.implicitHeight + 36
                colors: root.colors
                tier: "card"
                radiusValue: 16

                ColumnLayout {
                    id: appCol
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 20
                    spacing: 14

                    Label { text: qsTr("Appearance & Glass Theme"); font.pixelSize: 18; font.weight: Font.Bold; color: colors.textPrimary || "#EFEBE2" }

                    RowLayout {
                        spacing: 12
                        Label { text: qsTr("Color Palette"); Layout.preferredWidth: 130; font.pixelSize: 13; color: colors.textSecondary || "#B7B0A4" }
                        Repeater {
                            model: [
                                { id: "obsidian", label: qsTr("Terracotta Hearth") },
                                { id: "system", label: qsTr("System Theme") }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool isActive: backend.appearanceMode === modelData.id
                                Layout.preferredHeight: 34; Layout.preferredWidth: thLbl.implicitWidth + 26; radius: 10
                                color: isActive ? (colors.pillActiveBg || "#D97757") : (colors.isLight ? "#10000000" : "#16EFEBE2")
                                border.color: isActive ? "transparent" : (colors.border || "#1FECE6DC")
                                Label { id: thLbl; anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; font.bold: parent.isActive; color: parent.isActive ? (colors.pillActiveFg || "#191918") : (colors.textSecondary || "#B7B0A4") }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.setSetting("appearanceMode", modelData.id) }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 12
                        Label { text: qsTr("Glass Style"); Layout.preferredWidth: 130; font.pixelSize: 13; color: colors.textSecondary || "#B7B0A4" }
                        Repeater {
                            model: [
                                { id: "liquid", label: qsTr("Liquid Glass") },
                                { id: "frosted", label: qsTr("Frosted Glass") },
                                { id: "solid", label: qsTr("Warm Solid") }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool isActive: backend.glassStyle === modelData.id
                                Layout.preferredHeight: 34; Layout.preferredWidth: gsLbl.implicitWidth + 26; radius: 10
                                color: isActive ? (colors.accent || "#D97757") : (colors.isLight ? "#10000000" : "#16EFEBE2")
                                border.color: isActive ? "transparent" : (colors.border || "#1FECE6DC")
                                Label { id: gsLbl; anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; font.bold: parent.isActive; color: parent.isActive ? (colors.accentFg || "#191918") : (colors.textSecondary || "#B7B0A4") }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.setSetting("glassStyle", modelData.id) }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 12
                        Label { text: qsTr("Glass Opacity"); Layout.preferredWidth: 130; font.pixelSize: 13; color: colors.textSecondary || "#B7B0A4" }
                        Slider {
                            Layout.preferredWidth: 220
                            from: 0.25
                            to: 1.0
                            value: backend.glassIntensity
                            onMoved: backend.setSetting("glassIntensity", value)
                        }
                        Label {
                            text: Math.round(backend.glassIntensity * 100) + "%"
                            font.pixelSize: 12
                            color: colors.textMuted || "#867F74"
                        }
                    }

                    RowLayout {
                        spacing: 12
                        Label { text: qsTr("Catalog Region"); Layout.preferredWidth: 130; font.pixelSize: 13; color: colors.textSecondary || "#B7B0A4" }
                        Repeater {
                            model: [
                                { id: "global", label: qsTr("Global") },
                                { id: "india", label: qsTr("India") },
                                { id: "us", label: qsTr("US") },
                                { id: "korea", label: qsTr("Korea") },
                                { id: "japan", label: qsTr("Japan") }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool isActive: backend.regionPreset === modelData.id
                                Layout.preferredHeight: 32; Layout.preferredWidth: rgLbl.implicitWidth + 20; radius: 10
                                color: isActive ? (colors.accent || "#D97757") : (colors.isLight ? "#10000000" : "#16EFEBE2")
                                border.color: isActive ? "transparent" : (colors.border || "#1FECE6DC")
                                Label { id: rgLbl; anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; font.bold: parent.isActive; color: parent.isActive ? (colors.accentFg || "#191918") : (colors.textSecondary || "#B7B0A4") }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.setSetting("regionPreset", modelData.id) }
                            }
                        }
                    }
                }
            }

            // Streaming Plugins section
            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredHeight: plugCol.implicitHeight + 36
                colors: root.colors
                tier: "card"
                radiusValue: 16

                ColumnLayout {
                    id: plugCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 20
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        ColumnLayout {
                            spacing: 2
                            Label {
                                text: qsTr("Streaming Plugins")
                                font.pixelSize: 18; font.weight: Font.Bold
                                color: colors.textPrimary || "#FFFFFF"
                            }
                            Label {
                                text: qsTr("Uses Euthopiar's official QuickJS plugin manifest via Node.js.")
                                font.pixelSize: 12
                                color: colors.textMuted || "#8A8A96"
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            Layout.preferredHeight: 38
                            Layout.preferredWidth: syncLbl.implicitWidth + 32
                            radius: 19
                            color: backend.pluginsSyncing ? (colors.surfaceHigh || "#34312D") : (colors.accent || "#D97757")
                            Label {
                                id: syncLbl
                                anchors.centerIn: parent
                                text: backend.pluginsSyncing ? qsTr("Syncing…") : qsTr("Sync Official Plugins")
                                font.pixelSize: 13; font.weight: Font.Bold; color: backend.pluginsSyncing ? (colors.textPrimary || "#EFEBE2") : (colors.accentFg || "#191918")
                            }
                            MouseArea {
                                anchors.fill: parent
                                enabled: !backend.pluginsSyncing
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.syncOfficialPlugins()
                            }
                        }
                    }

                    RowLayout {
                        spacing: 10
                        Rectangle {
                            Layout.preferredHeight: 26; Layout.preferredWidth: vlcSt.implicitWidth + 20; radius: 13
                            color: backend.vlcAvailable ? "#225FA777" : "#28D97757"
                            Label {
                                id: vlcSt; anchors.centerIn: parent; font.pixelSize: 11; font.bold: true
                                color: backend.vlcAvailable ? "#7AC493" : (colors.accentWarm || "#E89373")
                                text: backend.vlcAvailable ? qsTr("VLC: Ready") : qsTr("VLC: Missing")
                            }
                        }
                        Rectangle {
                            Layout.preferredHeight: 26; Layout.preferredWidth: nodeSt.implicitWidth + 20; radius: 13
                            color: backend.nodeAvailable ? "#225FA777" : "#28D97757"
                            Label {
                                id: nodeSt; anchors.centerIn: parent; font.pixelSize: 11; font.bold: true
                                color: backend.nodeAvailable ? "#7AC493" : (colors.accentWarm || "#E89373")
                                text: backend.nodeAvailable ? qsTr("Node.js: Ready") : qsTr("Node.js: Missing")
                            }
                        }
                        Label {
                            text: qsTr("%n plugin(s) enabled", "", backend.enabledPluginCount)
                            font.pixelSize: 12; color: colors.textSecondary || "#B3B3BD"
                        }
                    }

                    // Custom repo URL
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 38; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                id: repoInput
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true
                                Label {
                                    visible: repoInput.text.length === 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Add custom manifest.json URL…")
                                    color: colors.textMuted || "#8A8A96"; font.pixelSize: 12
                                }
                            }
                        }
                        Rectangle {
                            Layout.preferredHeight: 38; Layout.preferredWidth: addRepoLbl.implicitWidth + 24; radius: 8
                            color: colors.isLight ? "#16000000" : "#22FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            Label { id: addRepoLbl; anchors.centerIn: parent; text: qsTr("Add Repo"); font.pixelSize: 12; font.bold: true; color: colors.textPrimary || "#FFFFFF" }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (repoInput.text.trim().length > 0) {
                                        backend.syncPluginRepository(repoInput.text.trim());
                                        repoInput.text = "";
                                    }
                                }
                            }
                        }
                    }

                    // Import local .js plugin
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 38; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                id: localPluginInput
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true
                                Label {
                                    visible: localPluginInput.text.length === 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Import local .js plugin file path…")
                                    color: colors.textMuted || "#8A8A96"; font.pixelSize: 12
                                }
                            }
                        }
                        Rectangle {
                            Layout.preferredHeight: 38; Layout.preferredWidth: impPlugLbl.implicitWidth + 24; radius: 8
                            color: colors.isLight ? "#16000000" : "#22FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            Label { id: impPlugLbl; anchors.centerIn: parent; text: qsTr("Import .js"); font.pixelSize: 12; font.bold: true; color: colors.textPrimary || "#FFFFFF" }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (localPluginInput.text.trim().length > 0 && backend.installLocalPlugin(localPluginInput.text.trim()))
                                        localPluginInput.text = "";
                                }
                            }
                        }
                    }

                    // Configured repositories
                    Repeater {
                        model: backend.pluginRepositories || []
                        delegate: Rectangle {
                            required property string modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 38
                            radius: 8
                            color: colors.isLight ? "#0C000000" : "#12FFFFFF"
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 10
                                Label { text: modelData; Layout.fillWidth: true; elide: Text.ElideMiddle; font.pixelSize: 11; color: colors.textSecondary || "#B3B3BD" }
                                Label {
                                    text: qsTr("Remove")
                                    font.pixelSize: 11; color: colors.accentWarm || "#E89373"
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.removePluginRepository(modelData) }
                                }
                            }
                        }
                    }

                    Repeater {
                        model: backend.installedPlugins || []
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 54
                            radius: 10
                            color: colors.isLight ? "#0C000000" : "#12FFFFFF"
                            border.color: colors.border || "#1AFFFFFF"
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 14
                                anchors.rightMargin: 14
                                spacing: 12
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    RowLayout {
                                        spacing: 8
                                        Label { text: modelData.name || modelData.rawId; font.pixelSize: 13; font.weight: Font.Bold; color: colors.textPrimary || "#FFFFFF" }
                                        Label { text: "v" + (modelData.version || "1.0"); font.pixelSize: 11; color: colors.textMuted || "#8A8A96" }
                                    }
                                    Label { Layout.fillWidth: true; text: (modelData.supportedTypes || []).join(" · "); font.pixelSize: 11; color: colors.textMuted || "#8A8A96" }
                                }
                                Label {
                                    text: "✕"
                                    font.pixelSize: 12; color: colors.textMuted || "#8A8A96"
                                    MouseArea { anchors.fill: parent; anchors.margins: -6; cursorShape: Qt.PointingHandCursor; onClicked: backend.removePlugin(modelData.id) }
                                }
                                Rectangle {
                                    Layout.preferredWidth: 44; Layout.preferredHeight: 24; radius: 12
                                    color: modelData.enabled ? (colors.accent || "#D97757") : "#33EFEBE2"
                                    Rectangle {
                                        width: 18; height: 18; radius: 9; y: 3
                                        x: modelData.enabled ? 23 : 3
                                        color: modelData.enabled ? (colors.accentFg || "#191918") : "#EFEBE2"
                                        Behavior on x { NumberAnimation { duration: 120 } }
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.togglePlugin(modelData.id, !modelData.enabled) }
                                }
                            }
                        }
                    }
                }
            }

            // Playback & API keys
            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredHeight: pbCol.implicitHeight + 36
                colors: root.colors
                tier: "card"
                radiusValue: 16

                ColumnLayout {
                    id: pbCol
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 20
                    spacing: 14

                    Label { text: qsTr("Playback & API Keys"); font.pixelSize: 18; font.weight: Font.Bold; color: colors.textPrimary || "#FFFFFF" }

                    RowLayout {
                        spacing: 12
                        Label { text: qsTr("Preferred quality"); Layout.preferredWidth: 160; font.pixelSize: 13; color: colors.textSecondary || "#B3B3BD" }
                        Repeater {
                            model: ["4k", "1080p", "720p", "auto"]
                            delegate: Rectangle {
                                required property string modelData
                                readonly property bool isActive: backend.preferredQuality.toLowerCase() === modelData
                                Layout.preferredHeight: 30; Layout.preferredWidth: pqLbl.implicitWidth + 22; radius: 10
                                color: isActive ? (colors.accent || "#D97757") : (colors.isLight ? "#10000000" : "#16EFEBE2")
                                Label { id: pqLbl; anchors.centerIn: parent; text: modelData.toUpperCase(); font.pixelSize: 11; font.bold: parent.isActive; color: parent.isActive ? (colors.accentFg || "#191918") : (colors.textSecondary || "#B7B0A4") }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.setSetting("preferredQuality", modelData) }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 12
                        Label { text: qsTr("Hardware decoding"); Layout.preferredWidth: 160; font.pixelSize: 13; color: colors.textSecondary || "#B7B0A4" }
                        Rectangle {
                            Layout.preferredWidth: 44; Layout.preferredHeight: 24; radius: 12
                            color: backend.hwdecEnabled ? (colors.accent || "#D97757") : "#33EFEBE2"
                            Rectangle { width: 18; height: 18; radius: 9; y: 3; x: backend.hwdecEnabled ? 23 : 3; color: backend.hwdecEnabled ? (colors.accentFg || "#191918") : "#EFEBE2" }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: backend.setSetting("hwdecEnabled", !backend.hwdecEnabled) }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 12
                        Label { text: qsTr("VLC extra args"); Layout.preferredWidth: 160; font.pixelSize: 13; color: colors.textSecondary || "#B3B3BD" }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 36; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true; selectByMouse: true
                                text: backend.vlcExtraArgs
                                onEditingFinished: backend.setSetting("vlcExtraArgs", text)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 12
                        Label { text: qsTr("TMDB API key (optional)"); Layout.preferredWidth: 160; font.pixelSize: 13; color: colors.textSecondary || "#B3B3BD" }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 36; radius: 8
                            color: colors.isLight ? "#10000000" : "#18FFFFFF"; border.color: colors.border || "#22FFFFFF"
                            TextInput {
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#FFFFFF"
                                font.pixelSize: 12; clip: true; echoMode: TextInput.Password
                                text: backend.tmdbApiKey
                                onEditingFinished: backend.setSetting("tmdbApiKey", text)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 12
                        Label { text: qsTr("SubDL API key (optional)"); Layout.preferredWidth: 160; font.pixelSize: 13; color: colors.textSecondary || "#B7B0A4" }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 36; radius: 8
                            color: colors.isLight ? "#10000000" : "#18EFEBE2"; border.color: colors.border || "#1FECE6DC"
                            TextInput {
                                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                                verticalAlignment: TextInput.AlignVCenter; color: colors.textPrimary || "#EFEBE2"
                                font.pixelSize: 12; clip: true; echoMode: TextInput.Password
                                text: backend.subdlApiKey
                                onEditingFinished: backend.setSetting("subdlApiKey", text)
                            }
                        }
                    }
                }
            }

            // About footer card with app icon & mascot
            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredHeight: aboutRow.implicitHeight + 32
                colors: root.colors
                tier: "card"
                radiusValue: 16

                RowLayout {
                    id: aboutRow
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 14
                    Image {
                        source: "qrc:/euthopiar.svg"
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        sourceSize.width: 80
                        sourceSize.height: 80
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: qsTr("Euthopiar Desktop v1.0.0")
                            font.pixelSize: 14; font.weight: Font.Bold
                            color: colors.textPrimary || "#EFEBE2"
                        }
                        Label {
                            text: qsTr("Terracotta Hearth theme · 2× mouse scroll · Qt 6 + VLC")
                            font.pixelSize: 12
                            color: colors.textMuted || "#867F74"
                        }
                    }
                    ClaudeMascot {
                        size: 38
                        bodyColor: colors.accent || "#D97757"
                        eyeColor: colors.bg || "#191918"
                    }
                }
            }
        }
    }
}
