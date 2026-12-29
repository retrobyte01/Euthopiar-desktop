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

    SequentialAnimation on bobOffset {
        running: root.animated
        loops: Animation.Infinite
        NumberAnimation { to: root.thinking ? -4.5 * root.s : -2.2 * root.s; duration: root.thinking ? 420 : 1200; easing.type: Easing.InOutSine }
        NumberAnimation { to: 0; duration: root.thinking ? 420 : 1200; easing.type: Easing.InOutSine }
    }

    Timer {
        interval: 3400
        repeat: true
        running: root.animated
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

        // Little floating spark dot while thinking/loading
        Canvas {
            visible: root.thinking
            x: 34 * root.s
            y: 1 * root.s
            width: 12 * root.s
            height: 12 * root.s
            onPaint: {
                var ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                ctx.fillStyle = "#F0EBE1";
                var c = width / 2;
                ctx.beginPath();
                ctx.moveTo(c, 0);
                ctx.quadraticCurveTo(c, c, width, c);
                ctx.quadraticCurveTo(c, c, c, height);
                ctx.quadraticCurveTo(c, c, 0, c);
                ctx.quadraticCurveTo(c, c, c, 0);
                ctx.fill();
            }
            SequentialAnimation on opacity {
                running: root.thinking
                loops: Animation.Infinite
                NumberAnimation { to: 1.0; duration: 400 }
                NumberAnimation { to: 0.3; duration: 400 }
            }
        }
    }
}
