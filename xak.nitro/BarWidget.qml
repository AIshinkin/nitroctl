import QtQuick
import Quickshell.Io
import qs.Ui
import qs.Commons
import qs.Commons as Commons

BarWidget {
  id: root
  moduleName: "xak.nitro"
  implicitWidth: icon.implicitWidth
  implicitHeight: icon.implicitHeight
  property bool popupOpen: false
  property bool rejected: false
  property string fanMode: "missing"
  property var values: [-1,-1,-1,-1]
  readonly property string fan: "󰈐"
  readonly property string script: decodeURIComponent(Qt.resolvedUrl("snapshot").toString().replace(/^file:\/\//, ""))
  function close() { popupOpen = false }
  function refresh() { if (popupOpen && !poll.running) poll.running = true }
  onPopupOpenChanged: refresh()
  function change(maximum) {
    if (action.running) return
    rejected = false
    action.command = ["/usr/bin/bash","-c",maximum ?
      "echo max | /usr/bin/pkexec /usr/bin/tee /sys/module/nitro_mode/parameters/mode" :
      "echo auto | /usr/bin/pkexec /usr/bin/tee /sys/module/nitro_mode/parameters/mode"]
    action.running = true
  }
  Translations { id: strings; directory: Qt.resolvedUrl("i18n") }
  Timer { interval: 2000; running: root.popupOpen; repeat: true; onTriggered: root.refresh() }
  Process {
    id: poll
    command: ["/usr/bin/bash", root.script]
    stdout: StdioCollector {
      onStreamFinished: {
        const a = text.trim().split("|")
        root.fanMode = ["max","idle","retry"].includes(a[0]) ? a[0] : "missing"
        root.values = [130000,130,12000,12000].map((limit,i)=>{
          const s = a[i+1]
          return /^[0-9]{1,6}(\.[0-9]+)?$/.test(s) && Number(s)<=limit ? Number(s)/(i===0?1000:1) : -1
        })
      }
    }
  }
  Process {
    id: action
    onExited: (code,status) => { root.rejected = code !== 0; root.refresh() }
  }
  WidgetButton {
    id: icon
    anchors.fill: parent
    bar: root.bar
    text: root.fan
    tooltipText: "Nitro Control"
    onPressed: root.popupOpen = !root.popupOpen
  }
  component Caption: Text {
    textFormat: Text.PlainText
    color: Commons.Color.popups.text
    font.family: Style.font.family
    font.pixelSize: Style.font.body
  }
  PopupCard {
    id: popup
    anchorItem: root
    bar: root.bar
    owner: root
    open: root.popupOpen
    contentWidth: popup.fittedContentWidth(Style.space(340))
    contentHeight: popup.fittedContentHeight(col.implicitHeight)
    Column {
      id: col
      width: parent.width
      spacing: Style.space(14)
      Row {
        spacing: Style.space(14)
        Caption { text: root.fan; font.pixelSize: Style.space(26); anchors.verticalCenter: parent.verticalCenter }
        Column {
          spacing: Style.space(3)
          Caption { text: "Nitro Control"; font.bold: true; font.pixelSize: Style.font.subtitle }
          Caption { text: "Acer Nitro 5  ·  AN517-41"; opacity: 0.7 }
        }
      }
      PanelSeparator {}
      Repeater {
        model: ["CPU  ·  Ryzen 5", "GPU  ·  RTX 3060"]
        Column {
          required property int index
          required property string modelData
          width: col.width
          spacing: Style.space(8)
          readonly property real temp: root.values[index]
          readonly property real rpm: root.values[index+2]
          Item {
            width: parent.width
            height: label.implicitHeight
            Caption { id: label; text: modelData; font.bold: true }
            Caption { anchors.right: parent.right; text: (temp<0?"—":Commons.I18n.formatNumber(temp,1))+" °C   "+(rpm<0?"—":Commons.I18n.formatNumber(rpm))+" RPM" }
          }
          Rectangle {
            width: parent.width
            height: Style.space(4)
            color: Qt.alpha(Commons.Color.popups.text,0.16)
            Rectangle {
              width: parent.width*Math.min(1,Math.max(0,temp/110))
              height: parent.height
              color: Commons.Color.popups.text
            }
          }
        }
      }
      PanelSeparator {}
      Caption { text: strings.t("mode"); opacity: 0.75 }
      Row {
        width: parent.width
        spacing: Style.space(4)
        Repeater {
          model: ["Auto","Max"]
          Button {
            required property int index
            required property string modelData
            width: (col.width-Style.space(4))/2
            height: Style.space(32)
            text: modelData
            bordered: true
            selected: root.fanMode === (index ? "max" : "idle")
            enabled: !action.running && !selected && root.fanMode !== "missing" && (!index || (root.fanMode==="idle" && root.values[2]>=0 && root.values[3]>=0))
            onClicked: root.change(index===1)
          }
        }
      }
      Caption {
        visible: text.length>0
        text: action.running ? strings.t("auth") : root.rejected ? strings.t("error") : root.fanMode==="missing" ? strings.t("missing") : root.fanMode==="retry" ? strings.t("retry") : root.values[2]<0 || root.values[3]<0 ? strings.t("off") : ""
      }
      Button {
        width: parent.width
        height: Style.space(32)
        text: strings.t("graph")
        bordered: true
        onClicked: { root.close(); root.bar.run("gtk-launch nitroctl") }
      }
    }
  }
}
