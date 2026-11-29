// UpdateDialog.qml

import QtQuick
import QtQuick.Controls
import Revise as Revise

Revise.ConfirmDialog {
    id: root

    dontAskAgainText: qsTr("Отключить проверку обновлений")
    confirmButtonText: qsTr("Скачать")
    cancelButtonText: qsTr("Позже")

    width: Math.min(420, Overlay.overlay ? Overlay.overlay.width * 0.9 : 420)

    contentItem: Item {
        implicitHeight: Math.min(releaseNotesLabel.implicitHeight, (Overlay.overlay ? Overlay.overlay.height : 600) * 0.75)

        Revise.Flickable {
            anchors.fill: parent
            clip: true
            contentWidth: width
            contentHeight: releaseNotesLabel.implicitHeight

            Revise.Text {
                id: releaseNotesLabel
                width: parent.width
                text: root.messageText
                wrapMode: Revise.Text.Wrap
                textFormat: Revise.Text.MarkdownText
            }
        }
    }
}
