import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: root
    required property real seconds
    property real minimum: 0.01
    signal edited(real value)

    implicitHeight: 36
    color: "#3a3a3a"
    radius: 6
    border.color: field.activeFocus ? "#5a9fd4" : "#555555"

    function commit(value: real) {
        if (value > 0)
            edited(Math.max(minimum, Math.min(100, Math.round(value * 100) / 100)))
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 2
        spacing: 2
        TextField {
            id: field
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "white"
            horizontalAlignment: Text.AlignHCenter
            selectByMouse: true
            background: Item {}
            validator: RegularExpressionValidator { regularExpression: /^\d{0,3}([.,]\d{0,2})?$/ }
            text: root.seconds.toFixed(2)
            onEditingFinished: {
                root.commit(Number(text.replace(",", ".")))
                text = Qt.binding(() => root.seconds.toFixed(2))
                focus = false
            }
        }
        ColumnLayout {
            spacing: 1
            Repeater {
                model: [1, -1]
                delegate: Button {
                    required property int modelData
                    Layout.preferredWidth: 24
                    Layout.preferredHeight: 15
                    padding: 0
                    text: modelData === 1 ? "+" : "−"
                    onClicked: root.commit(Math.max(root.minimum, root.seconds + modelData * 0.05))
                }
            }
        }
    }
}
