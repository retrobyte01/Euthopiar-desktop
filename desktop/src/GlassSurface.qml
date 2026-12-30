import QtQuick
import QtQuick.Effects

// Optical layered glass surface supporting Liquid Glass, Frosted Glass, and
// Warm Solid modes. Derives its tint and caustic highlights from the active
// palette (Terracotta Hearth or System Theme) and optionally samples Main.qml's
// pre-blurred MultiEffect backdrop for non-scrolling chrome and modal tiers.
Rectangle {
    id: glass
    property var colors: ({})
    property string tier: "card" // "chrome" | "card" | "modal" | "pill"
    property bool hovered: false
    property bool active: false
    property real radiusValue: colors && colors.cardRadius !== undefined ? colors.cardRadius : 14

    readonly property string style: (colors && colors.glassStyle) ? colors.glassStyle : "liquid"
    readonly property real strength: (colors && colors.glassIntensity !== undefined) ? colors.glassIntensity : 0.72
    readonly property bool isLight: Boolean(colors && colors.isLight)
    readonly property color tintBase: (colors && colors.surfaceLow)
                                      ? colors.surfaceLow
                                      : (isLight ? Qt.rgba(0.965, 0.945, 0.915, 1.0) : Qt.rgba(0.133, 0.129, 0.122, 1.0))
    readonly property color accentTint: (colors && colors.accent)
                                        ? colors.accent
                                        : Qt.rgba(0.85, 0.467, 0.341, 1.0)
    readonly property Item blurItem: (colors && colors.blurSource) ? colors.blurSource : null
    readonly property int blurRevision: (colors && colors.blurRevision !== undefined) ? colors.blurRevision : 0
    readonly property bool useLiveBlur: style !== "solid"
                                        && blurItem !== null
                                        && glass.visible
                                        && (tier === "chrome" || tier === "modal")
                                        && width > 0 && height > 0

    property rect sampleRect: Qt.rect(0, 0, 1, 1)

    function updateSampleRect() {
        if (!useLiveBlur || !blurItem)
            return;
        const pt = glass.mapToItem(blurItem, 0, 0);
        const bw = Math.max(1, blurItem.width);
        const bh = Math.max(1, blurItem.height);
        const sx = Math.max(0, Math.min(bw - 1, pt.x));
        const sy = Math.max(0, Math.min(bh - 1, pt.y));
        const sw = Math.max(1, Math.min(bw - sx, glass.width));
        const sh = Math.max(1, Math.min(bh - sy, glass.height));
        glass.sampleRect = Qt.rect(sx, sy, sw, sh);
        liveBackdropSource.scheduleUpdate();
    }

    onXChanged: updateSampleRect()
    onYChanged: updateSampleRect()
    onWidthChanged: updateSampleRect()
    onHeightChanged: updateSampleRect()
    onVisibleChanged: if (visible) updateSampleRect()
    onBlurItemChanged: updateSampleRect()
    onBlurRevisionChanged: if (useLiveBlur) liveBackdropSource.scheduleUpdate()
    Component.onCompleted: updateSampleRect()

    radius: radiusValue
    clip: true

    // Base surface tint: unmistakably translucent in Liquid mode, soft in Frosted,
    // opaque matte in Solid.
    color: {
        if (style === "solid") {
            if (active && colors && colors.surfaceHigh)
                return colors.surfaceHigh;
            return tintBase;
        }
        let baseAlpha;
        if (style === "liquid") {
            baseAlpha = tier === "modal" ? 0.56 : (tier === "chrome" ? 0.30 : (tier === "pill" ? 0.22 : 0.26));
        } else {
            // frosted
            baseAlpha = tier === "modal" ? 0.80 : (tier === "chrome" ? 0.62 : (tier === "pill" ? 0.48 : 0.56));
        }
        if (hovered)
            baseAlpha += style === "liquid" ? 0.10 : 0.08;
        if (active)
            baseAlpha += style === "liquid" ? 0.14 : 0.12;
        const scale = style === "liquid" ? (0.45 + strength * 0.60) : (0.55 + strength * 0.50);
        const a = Math.max(0.14, Math.min(0.94, baseAlpha * scale));
        return Qt.rgba(tintBase.r, tintBase.g, tintBase.b, a);
    }

    border.width: style === "liquid" ? 1.2 : 1
    border.color: {
        if (active)
            return Qt.rgba(accentTint.r, accentTint.g, accentTint.b, style === "liquid" ? 0.85 : 0.65);
        if (style === "solid")
            return isLight ? Qt.rgba(0.15, 0.13, 0.11, 0.16) : Qt.rgba(0.925, 0.905, 0.87, 0.13);
        if (style === "liquid") {
            if (isLight)
                return hovered ? Qt.rgba(1, 1, 1, 0.95) : Qt.rgba(1, 1, 1, 0.72);
            return hovered ? Qt.rgba(1, 0.98, 0.95, 0.42) : Qt.rgba(1, 0.98, 0.95, 0.24);
        }
        // frosted
        if (isLight)
            return hovered ? Qt.rgba(0.15, 0.13, 0.11, 0.24) : Qt.rgba(0.15, 0.13, 0.11, 0.12);
        return hovered ? Qt.rgba(0.95, 0.93, 0.90, 0.24) : Qt.rgba(0.95, 0.93, 0.90, 0.12);
    }

    Behavior on color { ColorAnimation { duration: 150 } }
    Behavior on border.color { ColorAnimation { duration: 150 } }

    // On-demand blurred backdrop refraction for non-scrolling chrome & modals,
    // clipped cleanly to the rounded glass shape so corners never bleed.
    ShaderEffectSource {
        id: liveBackdropSource
        anchors.fill: parent
        visible: false
        sourceItem: glass.useLiveBlur ? glass.blurItem : null
        sourceRect: glass.sampleRect
        live: false
        recursive: false
        smooth: true
    }

    Rectangle {
        id: cornerMask
        anchors.fill: parent
        radius: glass.radius
        color: "#FFFFFF"
        visible: false
        layer.enabled: glass.useLiveBlur
    }

    MultiEffect {
        anchors.fill: parent
        visible: glass.useLiveBlur
        z: -2
        source: liveBackdropSource
        maskEnabled: true
        maskSource: cornerMask
        opacity: glass.style === "liquid" ? 0.82 : 0.52
    }

    // Diagonal optical refraction wash (top-left bright specular -> bottom-right warm bounce)
    Rectangle {
        visible: glass.style !== "solid"
        anchors.fill: parent
        radius: glass.radius
        z: 0
        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: glass.isLight
                       ? Qt.rgba(1, 1, 1, glass.style === "liquid" ? (glass.hovered ? 0.62 : 0.46) : 0.24)
                       : Qt.rgba(1, 0.98, 0.95, glass.style === "liquid" ? (glass.hovered ? 0.20 : 0.13) : 0.05)
            }
            GradientStop {
                position: 0.42
                color: glass.isLight
                       ? Qt.rgba(1, 1, 1, glass.style === "liquid" ? 0.08 : 0.02)
                       : Qt.rgba(1, 0.98, 0.95, glass.style === "liquid" ? 0.02 : 0.0)
            }
            GradientStop {
                position: 1.0
                color: Qt.rgba(
                    glass.accentTint.r, glass.accentTint.g, glass.accentTint.b,
                    glass.style === "liquid" ? (glass.hovered ? 0.14 : 0.08) : 0.025
                )
            }
        }
    }

    // Inner bevel rim for unmistakable Liquid Glass thickness
    Rectangle {
        visible: glass.style === "liquid"
        anchors.fill: parent
        anchors.margins: 1
        radius: Math.max(0, glass.radius - 1)
        color: "transparent"
        border.width: 1
        border.color: glass.isLight
                      ? Qt.rgba(1, 1, 1, glass.hovered ? 0.60 : 0.40)
                      : Qt.rgba(1, 0.98, 0.95, glass.hovered ? 0.16 : 0.09)
    }

    // Crisp horizontal top specular highlight lip
    Rectangle {
        visible: glass.style === "liquid"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Math.max(8, glass.radius * 0.55)
        anchors.rightMargin: Math.max(8, glass.radius * 0.55)
        anchors.topMargin: 1
        height: 1.5
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop {
                position: 0.35
                color: glass.isLight
                       ? Qt.rgba(1, 1, 1, 0.95)
                       : Qt.rgba(1, 0.98, 0.95, glass.hovered ? 0.65 : 0.46)
            }
            GradientStop {
                position: 0.65
                color: glass.isLight
                       ? Qt.rgba(1, 1, 1, 0.85)
                       : Qt.rgba(1, 0.98, 0.95, glass.hovered ? 0.45 : 0.28)
            }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    // Subtle bottom warm caustic edge
    Rectangle {
        visible: glass.style === "liquid"
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Math.max(10, glass.radius * 0.65)
        anchors.rightMargin: Math.max(10, glass.radius * 0.65)
        anchors.bottomMargin: 1
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop {
                position: 0.5
                color: Qt.rgba(glass.accentTint.r, glass.accentTint.g, glass.accentTint.b, glass.hovered ? 0.55 : 0.34)
            }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
}
