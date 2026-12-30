import QtQuick

// Cute Claude-inspired terracotta critter mascot used across navigation,
// empty states, loading/thinking states, and account headers.
Item {
    id: root
    property real size: 48
    property color bodyColor: "#D97757"
    property color eyeColor: "#191918"
    property bool animated: true
    property bool thinking: false

    implicitWidth: size
    implicitHeight: size

    readonly property real s: size / 48.0

    property real bobOffset: 0
    property bool blinking: false

    // Only bounce continuously while actively thinking/loading so idle CPU stays near 0%.
    SequentialAnimation on bobOffset {
        running: root.animated && root.thinking && root.visible
        loops: Animation.Infinite
        NumberAnimation { to: -4.5 * root.s; duration: 420; easing.type: Easing.InOutSine }
        NumberAnimation { to: 0; duration: 420; easing.type: Easing.InOutSine }
    }

    onThinkingChanged: if (!thinking) bobOffset = 0

    Timer {
        interval: 4500
        repeat: true
        running: root.animated && root.visible
        onTriggered: {
            root.blinking = true;
            unblink.restart();
        }
    }
    Timer {
        id: unblink
        interval: 140
        onTriggered: root.blinking = false
    }

    Item {
        width: parent.width
        height: parent.height
        y: root.bobOffset

        // Tiny side arms (blocky Claude critter silhouette)
        Rectangle {
            x: 2 * root.s
            y: 22 * root.s
            width: 7 * root.s
            height: 8 * root.s
            radius: 2.5 * root.s
            color: root.bodyColor
        }
        Rectangle {
            x: 39 * root.s
            y: 22 * root.s
            width: 7 * root.s
            height: 8 * root.s
            radius: 2.5 * root.s
            color: root.bodyColor
        }

        // Main rounded blocky body
        Rectangle {
            id: body
            x: 7 * root.s
            y: 12 * root.s
            width: 34 * root.s
            height: 24 * root.s
            radius: 5.5 * root.s
            color: root.bodyColor

            // Soft top highlight rim
            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 5 * root.s
                anchors.rightMargin: 5 * root.s
                anchors.topMargin: 1.5 * root.s
                height: 2 * root.s
                radius: 1 * root.s
                color: "#F3C3B0"
                opacity: 0.45
            }

            // Cozy eyes
            Rectangle {
                x: 9 * root.s
                y: root.blinking ? 10.5 * root.s : 8 * root.s
                width: 4 * root.s
                height: root.blinking ? 1.5 * root.s : 6 * root.s
                radius: 1.5 * root.s
                color: root.eyeColor
            }
            Rectangle {
                x: 21 * root.s
                y: root.blinking ? 10.5 * root.s : 8 * root.s
                width: 4 * root.s
                height: root.blinking ? 1.5 * root.s : 6 * root.s
                radius: 1.5 * root.s
                color: root.eyeColor
            }

            // Subtle warm cheek blush
            Rectangle {
                x: 5 * root.s
                y: 14 * root.s
                width: 4 * root.s
                height: 2.5 * root.s
                radius: 1.2 * root.s
                color: "#F4B4A0"
                opacity: 0.55
            }
            Rectangle {
                x: 25 * root.s
                y: 14 * root.s
                width: 4 * root.s
                height: 2.5 * root.s
                radius: 1.2 * root.s
                color: "#F4B4A0"
                opacity: 0.55
            }
        }

        // Four stubby legs like the iconic mascot
        Repeater {
            model: [11, 18, 26, 33]
            delegate: Rectangle {
                required property real modelData
                x: modelData * root.s
                y: 35 * root.s
                width: 4 * root.s
                height: 8 * root.s
                radius: 1.5 * root.s
                color: root.bodyColor
            }
        }

        // Little floating spark dot while thinking/loading (lightweight Text, no Canvas buffer)
        Text {
            visible: root.thinking
            x: 34 * root.s
            y: -1 * root.s
            text: "✦"
            font.pixelSize: Math.max(8, Math.round(12 * root.s))
            color: "#F0EBE1"
            SequentialAnimation on opacity {
                running: root.thinking && root.visible
                loops: Animation.Infinite
                NumberAnimation { to: 1.0; duration: 400 }
                NumberAnimation { to: 0.3; duration: 400 }
            }
        }
    }
}
