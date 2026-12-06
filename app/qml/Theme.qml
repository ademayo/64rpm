pragma Singleton
import QtQuick

QtObject {
    property bool dark: true

    readonly property color bg: dark ? "#141A1C" : "#F5F4F0"
    readonly property color panel: dark ? "#1B2225" : "#FFFFFF"
    readonly property color panel2: dark ? "#243034" : "#EAE8E1"
    readonly property color input: dark ? "#111719" : "#FFFFFF"
    readonly property color line: dark ? "#34454A" : "#D6D2C7"
    readonly property color lineSoft: dark ? "#263337" : "#E5E1D8"
    readonly property color text: dark ? "#E7EDEF" : "#1E1D1A"
    readonly property color muted: dark ? "#9DAFB3" : "#66645D"
    readonly property color dim: dark ? "#7B8F94" : "#847F75"
    readonly property color accent: dark ? "#48B3C6" : "#137D8E"
    readonly property color accentText: dark ? "#0D1517" : "#FFFFFF"
    readonly property color danger: dark ? "#D87362" : "#A6402F"
    readonly property color warn: dark ? "#D6A65A" : "#95651D"
    readonly property color ok: dark ? "#7BB79A" : "#3E7A5E"
    readonly property color logBg: dark ? "#0F1618" : "#F0EDE6"
    readonly property color logText: dark ? "#B9C7C9" : "#3A3832"

    readonly property int radius: 4
    readonly property int radiusSmall: 3
    readonly property int controlHeight: 34
    readonly property int controlSmall: 28
    readonly property int pageMargin: 24
    readonly property int cardPadding: 16
    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space5: 24
    readonly property int space6: 32
    readonly property int sidebarWidth: 208
    readonly property int sidebarMargin: 16
}
