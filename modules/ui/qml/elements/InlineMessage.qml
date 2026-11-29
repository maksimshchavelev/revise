// InlineMessage.qml

import QtQuick
import Revise as Revise

/*!
    \qmltype InlineMessage
    \inqmlmodule Revise
    \brief Displays an inline status or notification banner inside a layout.

    InlineMessage provides a styled container with a translucent background,
    a subtle border, and wrapped text to highlight contextual feedback such as
    informational notices, successful operations, or error messages.

    The appearance automatically adapts to the selected \l type using colors
    defined in \l {Revise::Theme}{Theme}.

    Example usage:
    \qml
    InlineMessage {
        Layout.fillWidth: true
        type: InlineMessage.Type.Error
        text: qsTr("Failed to check for updates.")
    }
    \endqml
*/
Item {
    id: root

    /*!
        \qmlproperty enumeration InlineMessage::Type
        Specifies the severity and visual style of the message.

        \value InlineMessage.Type.Info
               Informational message styled with \c Theme.blue.
        \value InlineMessage.Type.Success
               Confirmation or positive status styled with \c Theme.green.
        \value InlineMessage.Type.Error
               Error or failure notice styled with \c Theme.red.
    */
    enum Type {
        Info,
        Success,
        Error
    }

    /*!
        \qmlproperty enumeration InlineMessage::type
        The message severity type that determines the background, border, and text colors.

        The default value is \c InlineMessage.Type.Success.
    */
    property int type: InlineMessage.Type.Success

    /*!
        \qmlproperty int InlineMessage::padding
        The inner margin in pixels applied around the message text on all sides.

        The default value is \c 16.
    */
    property int padding: 16

    /*!
        \qmlproperty string InlineMessage::text
        The message text displayed inside the banner.

        Text automatically wraps to fit the width of the item.
    */
    property string text

    /*!
        \qmlproperty color InlineMessage::accentColor
        \readonly
        The base theme color derived from the current \l type.
    */
    readonly property color accentColor: {
        switch (root.type) {
            case InlineMessage.Type.Success:
                return Revise.Theme.green
            case InlineMessage.Type.Error:
                return Revise.Theme.red
            case InlineMessage.Type.Info:
                return Revise.Theme.blue
            default:
                return Revise.Theme.primaryColor
        }
    }

    implicitWidth: label.implicitWidth + padding * 2
    implicitHeight: label.implicitHeight + padding * 2

    Rectangle {
        id: bg
        anchors.fill: parent
        radius: 12
        color: Qt.alpha(root.accentColor, 0.2)
        border.width: 1
        border.color: Qt.alpha(root.accentColor, 0.4)
    }

    Revise.Text {
        id: label
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: root.padding
        anchors.rightMargin: root.padding
        color: Qt.lighter(root.accentColor, 1.5)
        text: root.text
        wrapMode: Revise.Text.Wrap
    }
}
