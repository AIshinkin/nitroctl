import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 740
    height: 550
    minimumWidth: 640
    minimumHeight: 510
    visible: true
    title: "Nitro Control"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    property var rows: backend.samples
    property var last: rows.length ? rows[rows.length-1] : [-1,-1,-1,-1]
    property color gpuColor: theme.light ? "#13746b" : "#81c7b2"
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "R"; onActivated: backend.reset() }
    onRowsChanged: if (plot) plot.requestPaint()
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 26
        spacing: 14
        RowLayout {
            Label { text: "Nitro Control"; font.pixelSize: 24; font.bold: true }
            Item { Layout.fillWidth: true }
            Label { text: "ACER   /   AN517-41"; opacity: 0.65; font.letterSpacing: 2 }
        }
        RowLayout {
            spacing: 14
            Repeater {
                model: ["CPU   ·   Ryzen 5 5600H", "GPU   ·   RTX 3060"]
                Rectangle {
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 108
                    radius: theme.radius
                    color: Qt.alpha(theme.foreground,0.065)
                    Label { x: 18; y: 16; text: modelData; color: index ? win.gpuColor : theme.accent; font.bold: true }
                    Label {
                        x: 18; y: 47; font.pixelSize: 31
                        text: last[index] < 0 ? "— °C" : last[index].toFixed(1)+" °C"
                    }
                    Label {
                        anchors.right: parent.right; anchors.rightMargin: 18; y: 62
                        text: (last[index+2] < 0 ? "—" : last[index+2])+" RPM"
                    }
                }
            }
        }
        RowLayout {
            Label { objectName: "history"; text: qsTr("Last 5 minutes"); font.bold: true }
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Clear graph") + "  [R]"; flat: true; onClicked: backend.reset() }
        }
        Canvas {
            id: plot
            Layout.fillHeight: true
            Layout.fillWidth: true
            property color fg: theme.foreground
            property color cpu: theme.accent
            property color gpu: win.gpuColor
            onFgChanged: requestPaint()
            onCpuChanged: requestPaint()
            onGpuChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                const y = t => 10 + (110-t)*(height-22)/110
                c.font = "12px sans-serif"
                for (const t of [0,30,60,90,110]) {
                    c.fillStyle = fg
                    c.globalAlpha = 0.65
                    c.fillText(t+"°",0,y(t)+4)
                    c.globalAlpha = 0.13
                    c.fillRect(40,y(t),width-40,1)
                }
                c.globalAlpha = 1
                c.lineWidth = 2.5
                for (let n=0;n<2;n++) {
                    c.strokeStyle = n ? gpu : cpu
                    c.fillStyle = c.strokeStyle
                    c.beginPath()
                    let prev = -10
                    for (const r of rows) {
                        if (r[n]<0) { prev=-10; continue }
                        const x = width-5-(last[4]-r[4])*(width-46)/300
                        if (r[4]-prev>4) c.moveTo(x,y(r[n]))
                        else c.lineTo(x,y(r[n]))
                        prev = r[4]
                    }
                    c.stroke()
                    if (last[n]>=0) {
                        c.beginPath()
                        c.arc(width-5,y(last[n]),4,0,2*Math.PI)
                        c.fill()
                    }
                }
            }
        }
        RowLayout {
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: backend.mode === "retry" ? qsTr("Auto failed, retrying")
                    : backend.busy ? qsTr("Waiting for authorization")
                    : backend.rejected ? qsTr("Command failed or cancelled")
                    : backend.mode === "max" ? qsTr("Max active")
                    : backend.mode === "" ? qsTr("Read only")
                    : qsTr("Automatic cooling")
            }
            Button {
                objectName: "autoButton"
                text: "Auto"
                enabled: !backend.busy && backend.mode !== ""
                onClicked: backend.requestFan(false)
            }
            Button {
                objectName: "maxButton"
                text: qsTr("Max")
                enabled: !backend.busy && backend.mode === "idle" && last[2]>=0 && last[3]>=0
                onClicked: backend.requestFan(true)
            }
        }
        Label {
            visible: last[2]<0 || last[3]<0
            text: last[2]<0 || last[3]<0 ? qsTr("Fan readings unavailable") : qsTr("Fans monitored")
            opacity: 0.8
        }
        Label {
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            text: backend.logFile ? "CSV   ·   "+backend.logFile : qsTr("Waiting for CSV")
            opacity: 0.65
        }
    }
}
