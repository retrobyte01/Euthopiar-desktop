import QtQuick

// Kept as a harmless compatibility stub so older views referencing SmoothWheel
// compile cleanly. All wheel scaling (2x) is handled natively at the window
// level by WheelBooster (wheelbooster.h), avoiding Qt 6 WheelHandler conflicts
// with Flickable/ListView/GridView and nested horizontal carousels.
Item {
    property Flickable targetView: null
    property real multiplier: 2.0
    property bool horizontal: false
    visible: false
    enabled: false
    width: 0
    height: 0
}
