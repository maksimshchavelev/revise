// Settings.qml

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Revise as Revise

Item {
    id: root

    property var pageParams: null
    property string windowTitle: qsTr("Настройки - Revise")
    property bool openedAsWindow: false

    Revise.Background {
        id: background
        anchors.fill: parent
    }

    GridLayout {
        anchors.fill: parent
        columns: Revise.SettingsService.useMobileUi ? 1 : 2
        rowSpacing: 0
        columnSpacing: 0

        Revise.Toolbar {
            id: toolbar

            Layout.row: Revise.SettingsService.useMobileUi ? 1 : 0
            Layout.column: 0
            Layout.fillWidth: Revise.SettingsService.useMobileUi
            Layout.fillHeight: !Revise.SettingsService.useMobileUi
            Layout.preferredWidth: Revise.SettingsService.useMobileUi ? -1 : 150
            Layout.preferredHeight: Revise.SettingsService.useMobileUi ? 60 : -1
        }

        Revise.Flickable {
            Layout.row: 0
            Layout.column: Revise.SettingsService.useMobileUi ? 0 : 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 12

            contentWidth: width
            contentHeight: layout.implicitHeight

            Column {
                id: layout
                width: parent.width - 16
                spacing: 12

                // Main application settings
                Revise.SettingsPanel {
                    width: parent.width
                    header.label.text: qsTr("Основные настройки")
                    header.icon.source: "qrc:/res/img/settings.svg"

                    // UI scale
                    Revise.SettingsRow {
                        text: qsTr("Масштаб интерфейса")

                        control: GridLayout {
                            flow: Revise.SettingsService.useMobileUi ? GridLayout.TopToBottom : GridLayout.LeftToRight
                            rowSpacing: 8
                            columnSpacing: 8

                            Revise.ValueSlider {
                                id: uiScaleSlider

                                label.text: `${value.toFixed(0)}%`
                                slider.from: 70
                                slider.to: 130
                                slider.stepSize: 5
                                value: Revise.SettingsService.uiScale * 100
                            }

                            Revise.Button {
                                text: qsTr("Применить")
                                onClicked: Revise.SettingsService.uiScale = uiScaleSlider.value / 100
                            }
                        }
                    }

                    // Show notification about early access
                    Revise.LabeledCheckBox {
                        visible: Revise.BuildInfo.isBetaBuild
                        width: parent.width
                        text: qsTr("Уведомлять о раннем доступе")
                        checked: Revise.SettingsService.notifyAboutEarlyAccess
                        onChanged: function (checked) {
                            Revise.SettingsService.notifyAboutEarlyAccess = checked
                        }
                    }

                    // Notify about too old android
                    Revise.LabeledCheckBox {
                        visible: Revise.BuildInfo.isMobileBuild
                        width: parent.width
                        text: qsTr("Предупреждать о слишком старом Android (12 и ниже)")
                        checked: Revise.SettingsService.notifyAboutTooOldAndroid
                        onChanged: function (checked) {
                            Revise.SettingsService.notifyAboutTooOldAndroid = checked
                        }
                    }

                    // Use mobile UI?
                    Revise.LabeledCheckBox {
                        id: useMobileUiCheckBox
                        visible: Revise.BuildInfo.isMobileBuild
                        width: parent.width
                        text: qsTr("Использовать мобильный интерфейс")
                        checked: Revise.SettingsService.useMobileUi
                        onChanged: function (checked) {
                            useMobileUiDialog.use = checked;
                            useMobileUiDialog.requestOpen();
                        }
                    }
                }


                // Dialogs settings
                Revise.SettingsPanel {
                    width: parent.width
                    header.icon.source: "qrc:/res/img/dialog.svg"
                    header.label.text: qsTr("Диалоговые окна")

                    // Ask about removing one card
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать удаление карточки")
                        checked: Revise.SettingsService.askRemoveOneCard
                        onChanged: function (checked) {
                            Revise.SettingsService.askRemoveOneCard = checked
                        }
                    }

                    // Ask about removing many cards
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать удаление нескольких карточек")
                        checked: Revise.SettingsService.askRemoveManyCards
                        onChanged: function (checked) {
                            Revise.SettingsService.askRemoveManyCards = checked
                        }
                    }

                    // Ask about relearning one card
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать сброс прогресса обучения для одной карточки")
                        checked: Revise.SettingsService.askRelearnOneCard
                        onChanged: function (checked) {
                            Revise.SettingsService.askRelearnOneCard = checked
                        }
                    }

                    // Ask about relearning many cards
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать сброс прогресса обучения для нескольких карточек")
                        checked: Revise.SettingsService.askRelearnManyCards
                        onChanged: function (checked) {
                            Revise.SettingsService.askRelearnManyCards = checked
                        }
                    }

                    // Ask about removing a deck
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать удаление колоды")
                        checked: Revise.SettingsService.askRemoveDeck
                        onChanged: function (checked) {
                            Revise.SettingsService.askRemoveDeck = checked
                        }
                    }

                    // Ask about set difficulty to many cards
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать пакетное изменение сложности карточек")
                        checked: Revise.SettingsService.askSetDifficultyForManyCards
                        onChanged: function (checked) {
                            Revise.SettingsService.askSetDifficultyForManyCards = checked
                        }
                    }

                    // Ask about set state to many cards
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать пакетное изменение статуса карточек")
                        checked: Revise.SettingsService.askSetStateForManyCards
                        onChanged: function (checked) {
                            Revise.SettingsService.askSetStateForManyCards = checked
                        }
                    }

                    // Ask about aborting learning
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Подтверждать прерывание обучения")
                        checked: Revise.SettingsService.askAbortLearning
                        onChanged: function (checked) {
                            Revise.SettingsService.askAbortLearning = checked
                        }
                    }
                }


                // Study algorithm settings
                Revise.SettingsPanel {
                    width: parent.width
                    header.icon.source: "qrc:/res/img/action.svg"
                    header.label.text: qsTr("Алгоритм обучения")

                    // max learning interval
                    Revise.SettingsRow {
                        text: qsTr("Максимальный интервал (дней)")

                        control: Revise.SpinBox
                        {
                            id: maxIntervalSpinBox

                            width: 180
                            from: 1
                            to: 365

                            value: Revise.SettingsService.maxInterval
                            onValueModified: Revise.SettingsService.maxInterval = value
                        }

                        Revise.HoverableTooltip {
                            anchors.fill: parent
                            text: qsTr("Максимальный интервал повторения какой-либо карточки от 1 до 365")
                        }
                    }

                    // learning speed
                    Revise.SettingsRow {
                        text: qsTr("Скорость обучения")

                        control: Revise.ValueSlider
                        {
                            id: learningRateSlider

                            label.text: value.toFixed(1)
                            slider.from: 1.0
                            slider.to: 5.0
                            slider.stepSize: 0.1

                            Binding on value {
                                value: Revise.SettingsService.learningRate
                                when: !learningRateSlider.pressed
                            }

                            onMoved: Revise.SettingsService.learningRate = value
                        }

                        Revise.HoverableTooltip {
                            anchors.fill: parent
                            text: qsTr("Насколько быстро будет меняться сложность карточек")
                        }
                    }
                }

                Revise.SettingsPanel {
                    width: parent.width
                    header.icon.source: "qrc:/res/img/update.svg"
                    header.label.text: qsTr("Обновления")

                    // Update available alert
                    Revise.InlineMessage {
                        visible: Revise.UpdateChecker.hasUpdate
                        width: parent.width
                        type: Revise.InlineMessage.Type.Success
                        text: qsTr(`Доступно обновление (${currentVersionKeyValue.value.text} → ${Revise.UpdateChecker.updateVersion})`)
                    }

                    // Update failure alert
                    Revise.InlineMessage {
                        visible: Revise.UpdateChecker.hasError
                        width: parent.width
                        type: Revise.InlineMessage.Type.Error
                        text: qsTr(`Не удалось проверить наличие обновлений\n${Revise.UpdateChecker.updateErrorString}`)
                    }

                    // Check for updates
                    Revise.LabeledCheckBox {
                        width: parent.width
                        text: qsTr("Проверять наличие обновлений")
                        checked: Revise.SettingsService.checkForUpdates
                        onChanged: function (checked) {
                            Revise.SettingsService.checkForUpdates = checked
                        }
                    }

                    // Current version
                    Revise.KeyValue {
                        id: currentVersionKeyValue
                        key.text: qsTr("Текущая версия")
                        value.text: {
                            if (Revise.BuildInfo.isBetaBuild)
                                return `${Revise.BuildInfo.version}b`
                            return Revise.BuildInfo.version
                        }
                    }

                    // Last version
                    Revise.KeyValue {
                        visible: Revise.UpdateChecker.hasUpdate
                        key.text: qsTr("Последняя версия")
                        value.text: Revise.UpdateChecker.updateVersion
                    }

                    // Update release date
                    Revise.KeyValue {
                        visible: Revise.UpdateChecker.hasUpdate
                        key.text: qsTr("Дата последнего обновления")
                        value.text: Qt.formatDateTime(Revise.UpdateChecker.updatePublishedAt, "dd.MM.yyyy HH:mm")
                    }

                    // Open release page in browser
                    Revise.Button {
                        visible: Revise.UpdateChecker.hasUpdate
                        text: qsTr("Скачать")
                        backgroundItem.color: Revise.Theme.primaryColor
                        onClicked: Qt.openUrlExternally(Revise.UpdateChecker.updateUrl)
                    }
                }

                // Build info
                Revise.SettingsPanel {
                    width: parent.width
                    header.icon.source: "qrc:/res/img/build.svg"
                    header.label.text: qsTr("Информация о сборке")

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Название компилятора")
                        value.text: Revise.BuildInfo.compilerId
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Версия компилятора")
                        value.text: Revise.BuildInfo.compilerVersion
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Целевая архитектура")
                        value.text: Revise.BuildInfo.targetArch
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Имя хост-системы")
                        value.text: Revise.BuildInfo.buildHostSystem
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Хост-архитектура")
                        value.text: Revise.BuildInfo.hostArch
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Тип сборки")
                        value.text: Revise.BuildInfo.buildType
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Версия Qt")
                        value.text: Revise.BuildInfo.buildQtVersion
                        isVertical: Revise.SettingsService.useMobileUi
                    }

                    Revise.CopyableKeyValue {
                        key.text: qsTr("Хэш коммита в Git")
                        value.text: Revise.BuildInfo.buildGitCommitHash
                        isVertical: Revise.SettingsService.useMobileUi
                    }
                }


                // License text
                Revise.SettingsPanel {
                    width: parent.width
                    header.icon.source: "qrc:/res/img/info.svg"
                    header.label.text: qsTr("Текст лицензии")

                    Revise.Button {
                        text: qsTr("Показать лицензию")
                        onClicked: {
                            licenseDialog.messageText = Revise.SettingsService.licenseText;
                            licenseDialog.open();
                        }
                    }

                    Revise.LicenseDialog {
                        id: licenseDialog
                        titleText: qsTr("Текст лицензии")
                    }
                }
            }
        }
    }

    Revise.ConfirmDialog {
        id: useMobileUiDialog

        // Use mobile UI?
        property bool use

        titleText: {
            if (Revise.SettingsService.useMobileUi)
                return qsTr("Переключить на десктопный интерфейс?")
            return qsTr("Переключить на мобильный интерфейс?")
        }

        messageText: qsTr("В случае подтверждения интерфейс будет переключён. Может потребоваться перезапуск приложения")
        confirmButtonText: qsTr("Переключить")
        showDontAskAgainOption: false

        onAccepted: Revise.SettingsService.useMobileUi = use
    }

    Shortcut {
        sequence: "Back"
        enabled: Revise.BuildInfo.isMobileBuild
        onActivated: Revise.Router.back()
    }

    function onEnter() {
    }

    function onExit() {
    }
}
