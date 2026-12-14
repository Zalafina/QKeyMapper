#include "qkeymapper_worker.h"
#include "qkeymapper.h"
#include "qmappingadvanceddialog.h"
#include "ui_qmappingadvanceddialog.h"
#include "qkeymapper_constants.h"
#include "qstyle_singletons.h"
#include "automation/qkm_window_access.h"
#include <QApplication>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QThread>

using namespace QKeyMapperConstants;

QMappingAdvancedDialog *QMappingAdvancedDialog::m_instance = Q_NULLPTR;

QByteArray QMappingAdvancedDialog::automationEditorFingerprint() const
{
    if (!qApp || QThread::currentThread() != qApp->thread() || thread() != qApp->thread()) return {};
    // shortcut: current advanced spins are decimal without special text; extend this guard for new formats.
    for (const auto *spin : findChildren<QAbstractSpinBox *>()) {
        if (!spin->hasAcceptableInput()) return {};
        bool ok = false;
        if (const auto *integer = qobject_cast<const QSpinBox *>(spin)) {
            const int pending = integer->locale().toInt(integer->cleanText(), &ok);
            if (!ok || pending != integer->value()) return {};
        } else if (const auto *decimal = qobject_cast<const QDoubleSpinBox *>(spin)) {
            const double pending = decimal->locale().toDouble(decimal->cleanText(), &ok);
            if (!ok || (pending != decimal->value() && !qFuzzyCompare(pending, decimal->value()))) return {};
        } else return {};
    }
    return QkmAutomation::windowInputFingerprint(this);
}

QMappingAdvancedDialog::QMappingAdvancedDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::QMappingAdvancedDialog)
{
    m_instance = this;
    ui->setupUi(this);

    if (QStyle *windowsStyle = QKeyMapperStyle::windowsStyle()) {
        ui->mouseGroupBox->setStyle(windowsStyle);
        ui->gamepadGroupBox->setStyle(windowsStyle);
        ui->gamepadTouchpadGroupBox->setStyle(windowsStyle);
        ui->customNotificationGroupBox->setStyle(windowsStyle);
    }

    if (QStyle *fusionStyle = QKeyMapperStyle::fusionStyle()) {
        const auto childWidgets = findChildren<QWidget*>();
        for (QWidget *w : childWidgets) {
            if (!qobject_cast<QGroupBox*>(w)) {
                w->setStyle(fusionStyle);
            }
        }
    }

    ui->mouseXSpeedSpinBox->setRange(MOUSE_SPEED_MIN, MOUSE_SPEED_MAX);
    ui->mouseYSpeedSpinBox->setRange(MOUSE_SPEED_MIN, MOUSE_SPEED_MAX);
    ui->mouseXSpeedSpinBox->setValue(MOUSE_SPEED_DEFAULT);
    ui->mouseYSpeedSpinBox->setValue(MOUSE_SPEED_DEFAULT);

    ui->mousePollingIntervalSpinBox->setRange(MOUSE_POLLING_INTERNAL_MIN, MOUSE_POLLING_INTERNAL_MAX);
    ui->mousePollingIntervalSpinBox->setValue(MOUSE_POLLING_INTERNAL_DEFAULT);

    ui->gamepadTouchpadXSpeedSpinBox->setDecimals(2);
    ui->gamepadTouchpadYSpeedSpinBox->setDecimals(2);
    ui->gamepadTouchpadXSpeedSpinBox->setRange(GAMEPAD_TOUCHPAD_SPEED_MIN, GAMEPAD_TOUCHPAD_SPEED_MAX);
    ui->gamepadTouchpadYSpeedSpinBox->setRange(GAMEPAD_TOUCHPAD_SPEED_MIN, GAMEPAD_TOUCHPAD_SPEED_MAX);
    ui->gamepadTouchpadXSpeedSpinBox->setSingleStep(GAMEPAD_TOUCHPAD_SPEED_SINGLESTEP);
    ui->gamepadTouchpadYSpeedSpinBox->setSingleStep(GAMEPAD_TOUCHPAD_SPEED_SINGLESTEP);
    ui->gamepadTouchpadXSpeedSpinBox->setValue(GAMEPAD_TOUCHPAD_SPEED_DEFAULT);
    ui->gamepadTouchpadYSpeedSpinBox->setValue(GAMEPAD_TOUCHPAD_SPEED_DEFAULT);

    ui->showWindowPointKeyComboBox->addItem(tr(FUNCTION_KEY_NONE));
    ui->showWindowPointKeyComboBox->addItems(QKeyMapper_Worker::MultiKeyboardInputList);
    ui->showWindowPointKeyComboBox->setCurrentText(SHOW_POINTS_IN_WINDOW_KEY);

    ui->showScreenPointKeyComboBox->addItem(tr(FUNCTION_KEY_NONE));
    ui->showScreenPointKeyComboBox->addItems(QKeyMapper_Worker::MultiKeyboardInputList);
    ui->showScreenPointKeyComboBox->setCurrentText(SHOW_POINTS_IN_SCREEN_KEY);

    ui->customNotificationPositionComboBox->addItem(tr("None"));
    ui->customNotificationPositionComboBox->addItem(tr("Top Left"));
    ui->customNotificationPositionComboBox->addItem(tr("Top Center"));
    ui->customNotificationPositionComboBox->addItem(tr("Top Right"));
    ui->customNotificationPositionComboBox->addItem(tr("Bottom Left"));
    ui->customNotificationPositionComboBox->addItem(tr("Bottom Center"));
    ui->customNotificationPositionComboBox->addItem(tr("Bottom Right"));
    ui->customNotificationPositionComboBox->setCurrentIndex(NOTIFICATION_POSITION_DEFAULT);

    ui->LT_Threshold_PressSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->RT_Threshold_PressSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->LT_Threshold_LightPressSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->RT_Threshold_LightPressSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->LT_Threshold_ReleaseSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->RT_Threshold_ReleaseSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->LS_Threshold_PushSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->RS_Threshold_PushSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->LS_Threshold_LightPushSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->RS_Threshold_LightPushSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->LS_Threshold_ReleaseSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
    ui->RS_Threshold_ReleaseSpinBox->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);

    ui->LT_Threshold_PressSpinBox->setValue(GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT);
    ui->RT_Threshold_PressSpinBox->setValue(GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT);
    ui->LT_Threshold_LightPressSpinBox->setValue(GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT);
    ui->RT_Threshold_LightPressSpinBox->setValue(GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT);
    ui->LT_Threshold_ReleaseSpinBox->setValue(GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT);
    ui->RT_Threshold_ReleaseSpinBox->setValue(GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT);
    ui->LS_Threshold_PushSpinBox->setValue(GAMEPAD_STICK_PUSH_THRESHOLD_PERCENT_DEFAULT);
    ui->RS_Threshold_PushSpinBox->setValue(GAMEPAD_STICK_PUSH_THRESHOLD_PERCENT_DEFAULT);
    ui->LS_Threshold_LightPushSpinBox->setValue(GAMEPAD_STICK_LIGHTPUSH_THRESHOLD_PERCENT_DEFAULT);
    ui->RS_Threshold_LightPushSpinBox->setValue(GAMEPAD_STICK_LIGHTPUSH_THRESHOLD_PERCENT_DEFAULT);
    ui->LS_Threshold_ReleaseSpinBox->setValue(GAMEPAD_STICK_RELEASE_THRESHOLD_PERCENT_DEFAULT);
    ui->RS_Threshold_ReleaseSpinBox->setValue(GAMEPAD_STICK_RELEASE_THRESHOLD_PERCENT_DEFAULT);

    ui->LT_Threshold_PressSpinBox->setSuffix("%");
    ui->RT_Threshold_PressSpinBox->setSuffix("%");
    ui->LT_Threshold_LightPressSpinBox->setSuffix("%");
    ui->RT_Threshold_LightPressSpinBox->setSuffix("%");
    ui->LT_Threshold_ReleaseSpinBox->setSuffix("%");
    ui->RT_Threshold_ReleaseSpinBox->setSuffix("%");
    ui->LS_Threshold_PushSpinBox->setSuffix("%");
    ui->RS_Threshold_PushSpinBox->setSuffix("%");
    ui->LS_Threshold_LightPushSpinBox->setSuffix("%");
    ui->RS_Threshold_LightPushSpinBox->setSuffix("%");
    ui->LS_Threshold_ReleaseSpinBox->setSuffix("%");
    ui->RS_Threshold_ReleaseSpinBox->setSuffix("%");

    auto notifyDirty = []() {
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    };

    QObject::connect(ui->customNotificationEnableCheckBox, &QCheckBox::toggled, this,
                     [this](bool checked) {
                         updateCustomNotificationState();
                         emit customNotificationEnabledChanged(checked);
                     });
    QObject::connect(ui->customNotificationSetupButton, &QPushButton::clicked,
                     this, &QMappingAdvancedDialog::customNotificationSetupRequested);
    auto notifyGamepadConfigChanged = [this, notifyDirty]() {
        emit gamepadRuntimeConfigChanged();
        notifyDirty();
    };
    QObject::connect(ui->mouseXSpeedSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
                     this, [notifyGamepadConfigChanged](int) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->mouseYSpeedSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
                     this, [notifyGamepadConfigChanged](int) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->mousePollingIntervalSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
                     this, [notifyGamepadConfigChanged](int) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->gamepadTouchpadXSpeedSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                     this, [notifyGamepadConfigChanged](double) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->gamepadTouchpadYSpeedSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                     this, [notifyGamepadConfigChanged](double) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->gamepadTouchpadInvertXCheckBox, &QCheckBox::toggled,
                     this, [notifyGamepadConfigChanged](bool) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->gamepadTouchpadInvertYCheckBox, &QCheckBox::toggled,
                     this, [notifyGamepadConfigChanged](bool) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->ProcessIconAsTrayIconCheckBox, &QCheckBox::toggled,
                     this, [notifyDirty](bool) { notifyDirty(); });
    QObject::connect(ui->acceptVirtualGamepadInputCheckBox, &QCheckBox::toggled,
                     this, [notifyGamepadConfigChanged](bool) { notifyGamepadConfigChanged(); });
    QObject::connect(ui->enableCommonMappingTableCheckBox, &QCheckBox::toggled,
                     this, [this, notifyDirty](bool checked) {
                         emit commonMappingFeatureEnabledChanged(checked);
                         notifyDirty();
                     });
    QObject::connect(ui->showWindowPointKeyComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, [notifyDirty](int) { notifyDirty(); });
    QObject::connect(ui->showScreenPointKeyComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, [notifyDirty](int) { notifyDirty(); });
    QObject::connect(ui->customNotificationPositionComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, [notifyDirty](int) { notifyDirty(); });

    updateCustomNotificationState();
}

QMappingAdvancedDialog::~QMappingAdvancedDialog()
{
    delete ui;
}

void QMappingAdvancedDialog::setUILanguage(int languageindex)
{
    Q_UNUSED(languageindex);
    setWindowTitle(tr("Mapping Advanced Setting"));

    ui->mouseGroupBox->setTitle(tr("Mouse"));
    ui->mouseXSpeedLabel->setText(tr("X Speed"));
    ui->mouseYSpeedLabel->setText(tr("Y Speed"));
    ui->mousePollingIntervalLabel->setText(tr("Polling"));
    ui->mousePollingIntervalSpinBox->setSuffix(tr(" ms"));

    ui->ProcessIconAsTrayIconCheckBox->setText(tr("ProcessIcon as TrayIcon"));
    ui->acceptVirtualGamepadInputCheckBox->setText(tr("Accept Virtual Gamepad Input"));
    ui->enableCommonMappingTableCheckBox->setText(tr("Enable Common Mapping Table"));
    ui->customNotificationGroupBox->setTitle(tr("Custom Notification"));
    ui->customNotificationEnableCheckBox->setText(tr("Enable Custom Notification"));
    ui->customNotificationPositionLabel->setText(tr("Position"));
    ui->customNotificationSetupButton->setText(tr("Custom Notification Setup"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_NONE, tr("None"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_TOP_LEFT, tr("Top Left"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_TOP_CENTER, tr("Top Center"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_TOP_RIGHT, tr("Top Right"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_BOTTOM_LEFT, tr("Bottom Left"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_BOTTOM_CENTER, tr("Bottom Center"));
    ui->customNotificationPositionComboBox->setItemText(NOTIFICATION_POSITION_BOTTOM_RIGHT, tr("Bottom Right"));

    ui->showWindowPointKeyLabel->setText(tr("ShowWindowPoint"));
    ui->showScreenPointKeyLabel->setText(tr("ShowScreenPoint"));

    ui->gamepadGroupBox->setTitle(tr("Gamepad"));
    ui->gamepadTouchpadGroupBox->setTitle(tr("Touchpad2Mouse"));
    ui->gamepadTouchpadXSpeedLabel->setText(tr("X Speed"));
    ui->gamepadTouchpadYSpeedLabel->setText(tr("Y Speed"));
    ui->gamepadTouchpadInvertXCheckBox->setText(tr("Invert X"));
    ui->gamepadTouchpadInvertYCheckBox->setText(tr("Invert Y"));
    ui->LT_ThresholdLabel->setText(tr("LT Threshold"));
    ui->RT_ThresholdLabel->setText(tr("RT Threshold"));
    ui->LS_ThresholdLabel->setText(tr("LS Threshold"));
    ui->RS_ThresholdLabel->setText(tr("RS Threshold"));
    ui->LT_Threshold_PressLabel->setText(tr("HPress"));
    ui->RT_Threshold_PressLabel->setText(tr("HPress"));
    ui->LS_Threshold_PushLabel->setText(tr("HPush"));
    ui->RS_Threshold_PushLabel->setText(tr("HPush"));
    ui->LT_Threshold_LightPressLabel->setText(tr("LPress"));
    ui->RT_Threshold_LightPressLabel->setText(tr("LPress"));
    ui->LS_Threshold_LightPushLabel->setText(tr("LPush"));
    ui->RS_Threshold_LightPushLabel->setText(tr("LPush"));
    ui->LT_Threshold_ReleaseLabel->setText(tr("Release"));
    ui->RT_Threshold_ReleaseLabel->setText(tr("Release"));
    ui->LS_Threshold_ReleaseLabel->setText(tr("Recenter"));
    ui->RS_Threshold_ReleaseLabel->setText(tr("Recenter"));
}

void QMappingAdvancedDialog::initGamepadThresholdSpinBoxes()
{
    // Set LT Press / LightPress / Release SpinBox ranges (Release <= LightPress <= Press)
    ui->LT_Threshold_PressSpinBox->setMinimum(ui->LT_Threshold_LightPressSpinBox->value());
    ui->LT_Threshold_LightPressSpinBox->setMinimum(ui->LT_Threshold_ReleaseSpinBox->value());
    ui->LT_Threshold_LightPressSpinBox->setMaximum(ui->LT_Threshold_PressSpinBox->value());
    ui->LT_Threshold_ReleaseSpinBox->setMaximum(ui->LT_Threshold_LightPressSpinBox->value());

    // Set RT Press / LightPress / Release SpinBox ranges (Release <= LightPress <= Press)
    ui->RT_Threshold_PressSpinBox->setMinimum(ui->RT_Threshold_LightPressSpinBox->value());
    ui->RT_Threshold_LightPressSpinBox->setMinimum(ui->RT_Threshold_ReleaseSpinBox->value());
    ui->RT_Threshold_LightPressSpinBox->setMaximum(ui->RT_Threshold_PressSpinBox->value());
    ui->RT_Threshold_ReleaseSpinBox->setMaximum(ui->RT_Threshold_LightPressSpinBox->value());

    // Set LS Push / LightPush / Release SpinBox ranges (Release <= LightPush <= Push)
    ui->LS_Threshold_PushSpinBox->setMinimum(ui->LS_Threshold_LightPushSpinBox->value());
    ui->LS_Threshold_LightPushSpinBox->setMinimum(ui->LS_Threshold_ReleaseSpinBox->value());
    ui->LS_Threshold_LightPushSpinBox->setMaximum(ui->LS_Threshold_PushSpinBox->value());
    ui->LS_Threshold_ReleaseSpinBox->setMaximum(ui->LS_Threshold_LightPushSpinBox->value());

    // Set RS Push / LightPush / Release SpinBox ranges (Release <= LightPush <= Push)
    ui->RS_Threshold_PushSpinBox->setMinimum(ui->RS_Threshold_LightPushSpinBox->value());
    ui->RS_Threshold_LightPushSpinBox->setMinimum(ui->RS_Threshold_ReleaseSpinBox->value());
    ui->RS_Threshold_LightPushSpinBox->setMaximum(ui->RS_Threshold_PushSpinBox->value());
    ui->RS_Threshold_ReleaseSpinBox->setMaximum(ui->RS_Threshold_LightPushSpinBox->value());

    // Connect LT Press / LightPress / Release SpinBox (three-way chain)
    QObject::connect(ui->LT_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int releaseValue){
        ui->LT_Threshold_LightPressSpinBox->setMinimum(releaseValue);
    });
    QObject::connect(ui->LT_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->LT_Threshold_LightPressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int lightPressValue){
        ui->LT_Threshold_ReleaseSpinBox->setMaximum(lightPressValue);
        ui->LT_Threshold_PressSpinBox->setMinimum(lightPressValue);
    });
    QObject::connect(ui->LT_Threshold_LightPressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->LT_Threshold_PressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int pressValue){
        ui->LT_Threshold_LightPressSpinBox->setMaximum(pressValue);
    });
    QObject::connect(ui->LT_Threshold_PressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });

    // Connect RT Press / LightPress / Release SpinBox (three-way chain)
    QObject::connect(ui->RT_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int releaseValue){
        ui->RT_Threshold_LightPressSpinBox->setMinimum(releaseValue);
    });
    QObject::connect(ui->RT_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->RT_Threshold_LightPressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int lightPressValue){
        ui->RT_Threshold_ReleaseSpinBox->setMaximum(lightPressValue);
        ui->RT_Threshold_PressSpinBox->setMinimum(lightPressValue);
    });
    QObject::connect(ui->RT_Threshold_LightPressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->RT_Threshold_PressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int pressValue){
        ui->RT_Threshold_LightPressSpinBox->setMaximum(pressValue);
    });
    QObject::connect(ui->RT_Threshold_PressSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });

    // Connect LS Push / LightPush / Release SpinBox (three-way chain)
    QObject::connect(ui->LS_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int releaseValue){
        ui->LS_Threshold_LightPushSpinBox->setMinimum(releaseValue);
    });
    QObject::connect(ui->LS_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->LS_Threshold_LightPushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int lightPushValue){
        ui->LS_Threshold_ReleaseSpinBox->setMaximum(lightPushValue);
        ui->LS_Threshold_PushSpinBox->setMinimum(lightPushValue);
    });
    QObject::connect(ui->LS_Threshold_LightPushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->LS_Threshold_PushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int pushValue){
        ui->LS_Threshold_LightPushSpinBox->setMaximum(pushValue);
    });
    QObject::connect(ui->LS_Threshold_PushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });

    // Connect RS Push / LightPush / Release SpinBox (three-way chain)
    QObject::connect(ui->RS_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int releaseValue){
        ui->RS_Threshold_LightPushSpinBox->setMinimum(releaseValue);
    });
    QObject::connect(ui->RS_Threshold_ReleaseSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->RS_Threshold_LightPushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int lightPushValue){
        ui->RS_Threshold_ReleaseSpinBox->setMaximum(lightPushValue);
        ui->RS_Threshold_PushSpinBox->setMinimum(lightPushValue);
    });
    QObject::connect(ui->RS_Threshold_LightPushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
    QObject::connect(ui->RS_Threshold_PushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int pushValue){
        ui->RS_Threshold_LightPushSpinBox->setMaximum(pushValue);
    });
    QObject::connect(ui->RS_Threshold_PushSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    });
}

void QMappingAdvancedDialog::setGamepadThresholds(const GamepadThresholdSettings &settings)
{
    auto normalizeTriplet = [](int &pressOrPush, int &light, int &release) {
        pressOrPush = qBound(GAMEPAD_THRESHOLD_PERCENT_MIN, pressOrPush, GAMEPAD_THRESHOLD_PERCENT_MAX);
        release = qBound(GAMEPAD_THRESHOLD_PERCENT_MIN, release, pressOrPush);
        light = qBound(release, light, pressOrPush);
    };

    GamepadThresholdSettings normalized = settings;
    normalizeTriplet(normalized.ltPress, normalized.ltLightPress, normalized.ltRelease);
    normalizeTriplet(normalized.rtPress, normalized.rtLightPress, normalized.rtRelease);
    normalizeTriplet(normalized.lsPush, normalized.lsLightPush, normalized.lsRelease);
    normalizeTriplet(normalized.rsPush, normalized.rsLightPush, normalized.rsRelease);

    struct SpinTarget {
        QSpinBox *spin;
        int value;
    };
    const SpinTarget entries[12] = {
        { ui->LT_Threshold_PressSpinBox, normalized.ltPress },
        { ui->LT_Threshold_LightPressSpinBox, normalized.ltLightPress },
        { ui->LT_Threshold_ReleaseSpinBox, normalized.ltRelease },
        { ui->RT_Threshold_PressSpinBox, normalized.rtPress },
        { ui->RT_Threshold_LightPressSpinBox, normalized.rtLightPress },
        { ui->RT_Threshold_ReleaseSpinBox, normalized.rtRelease },
        { ui->LS_Threshold_PushSpinBox, normalized.lsPush },
        { ui->LS_Threshold_LightPushSpinBox, normalized.lsLightPush },
        { ui->LS_Threshold_ReleaseSpinBox, normalized.lsRelease },
        { ui->RS_Threshold_PushSpinBox, normalized.rsPush },
        { ui->RS_Threshold_LightPushSpinBox, normalized.rsLightPush },
        { ui->RS_Threshold_ReleaseSpinBox, normalized.rsRelease },
    };

    bool changed = false;
    bool prevBlocked[12]{};
    for (int i = 0; i < 12; ++i) {
        if (entries[i].spin->value() != entries[i].value) {
            changed = true;
        }
        prevBlocked[i] = entries[i].spin->blockSignals(true);
    }

    // Clear per-triplet min/max locks before assigning all 12 values so sequential updates cannot clamp them.
    for (const SpinTarget &entry : entries) {
        entry.spin->setRange(GAMEPAD_THRESHOLD_PERCENT_MIN, GAMEPAD_THRESHOLD_PERCENT_MAX);
        entry.spin->setValue(entry.value);
    }

    for (int group = 0; group < 4; ++group) {
        QSpinBox *pressSpin = entries[group * 3 + 0].spin;
        QSpinBox *lightSpin = entries[group * 3 + 1].spin;
        QSpinBox *releaseSpin = entries[group * 3 + 2].spin;
        pressSpin->setMinimum(lightSpin->value());
        lightSpin->setMinimum(releaseSpin->value());
        lightSpin->setMaximum(pressSpin->value());
        releaseSpin->setMaximum(lightSpin->value());
    }

    for (int i = 0; i < 12; ++i) {
        entries[i].spin->blockSignals(prevBlocked[i]);
    }

    if (changed) {
        emit gamepadRuntimeConfigChanged();
        if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
            keyMapper->requestSaveSettingDirty();
        }
    }
}

void QMappingAdvancedDialog::resetGamepadThresholdsToDefaults(void)
{
    const GamepadThresholdSettings defaults{
        GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_STICK_PUSH_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_STICK_LIGHTPUSH_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_STICK_RELEASE_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_STICK_PUSH_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_STICK_LIGHTPUSH_THRESHOLD_PERCENT_DEFAULT,
        GAMEPAD_STICK_RELEASE_THRESHOLD_PERCENT_DEFAULT,
    };
    setGamepadThresholds(defaults);
}

int QMappingAdvancedDialog::getMouseXSpeed()
{
    return ui->mouseXSpeedSpinBox->value();
}

int QMappingAdvancedDialog::getMouseYSpeed()
{
    return ui->mouseYSpeedSpinBox->value();
}

int QMappingAdvancedDialog::getMousePollingInterval()
{
    return ui->mousePollingIntervalSpinBox->value();
}

bool QMappingAdvancedDialog::getProcessIconAsTrayIcon()
{
    return ui->ProcessIconAsTrayIconCheckBox->isChecked();
}

bool QMappingAdvancedDialog::getAcceptVirtualGamepadInput()
{
    return ui->acceptVirtualGamepadInputCheckBox->isChecked();
}

bool QMappingAdvancedDialog::getCommonMappingTableEnabled()
{
    return ui->enableCommonMappingTableCheckBox->isChecked();
}

QString QMappingAdvancedDialog::getShowWindowPointKey()
{
    return ui->showWindowPointKeyComboBox->currentText();
}

QString QMappingAdvancedDialog::getShowScreenPointKey()
{
    return ui->showScreenPointKeyComboBox->currentText();
}

QString QMappingAdvancedDialog::getCanonicalShowWindowPointKey(void) const
{
    if (ui->showWindowPointKeyComboBox->currentIndex() == FUNCTION_KEY_NONE_INDEX) {
        return QString::fromLatin1(FUNCTION_KEY_NONE);
    }
    return ui->showWindowPointKeyComboBox->currentText();
}

QString QMappingAdvancedDialog::getCanonicalShowScreenPointKey(void) const
{
    if (ui->showScreenPointKeyComboBox->currentIndex() == FUNCTION_KEY_NONE_INDEX) {
        return QString::fromLatin1(FUNCTION_KEY_NONE);
    }
    return ui->showScreenPointKeyComboBox->currentText();
}

int QMappingAdvancedDialog::getLeftTriggerPressThreshold()
{
    return ui->LT_Threshold_PressSpinBox->value();
}

int QMappingAdvancedDialog::getLeftTriggerLightPressThreshold()
{
    return ui->LT_Threshold_LightPressSpinBox->value();
}

int QMappingAdvancedDialog::getLeftTriggerReleaseThreshold()
{
    return ui->LT_Threshold_ReleaseSpinBox->value();
}

int QMappingAdvancedDialog::getRightTriggerPressThreshold()
{
    return ui->RT_Threshold_PressSpinBox->value();
}

int QMappingAdvancedDialog::getRightTriggerLightPressThreshold()
{
    return ui->RT_Threshold_LightPressSpinBox->value();
}

int QMappingAdvancedDialog::getRightTriggerReleaseThreshold()
{
    return ui->RT_Threshold_ReleaseSpinBox->value();
}

int QMappingAdvancedDialog::getLeftStickPushThreshold()
{
    return ui->LS_Threshold_PushSpinBox->value();
}

int QMappingAdvancedDialog::getLeftStickLightPushThreshold()
{
    return ui->LS_Threshold_LightPushSpinBox->value();
}

int QMappingAdvancedDialog::getLeftStickReleaseThreshold()
{
    return ui->LS_Threshold_ReleaseSpinBox->value();
}

int QMappingAdvancedDialog::getRightStickPushThreshold()
{
    return ui->RS_Threshold_PushSpinBox->value();
}

int QMappingAdvancedDialog::getRightStickLightPushThreshold()
{
    return ui->RS_Threshold_LightPushSpinBox->value();
}

int QMappingAdvancedDialog::getRightStickReleaseThreshold()
{
    return ui->RS_Threshold_ReleaseSpinBox->value();
}

double QMappingAdvancedDialog::getGamepadTouchpadXSpeed()
{
    return ui->gamepadTouchpadXSpeedSpinBox->value();
}

double QMappingAdvancedDialog::getGamepadTouchpadYSpeed()
{
    return ui->gamepadTouchpadYSpeedSpinBox->value();
}

bool QMappingAdvancedDialog::getGamepadTouchpadInvertX()
{
    return ui->gamepadTouchpadInvertXCheckBox->isChecked();
}

bool QMappingAdvancedDialog::getGamepadTouchpadInvertY()
{
    return ui->gamepadTouchpadInvertYCheckBox->isChecked();
}

bool QMappingAdvancedDialog::getCustomNotificationEnabled()
{
    return ui->customNotificationEnableCheckBox->isChecked();
}

int QMappingAdvancedDialog::getCustomNotificationPosition()
{
    return ui->customNotificationPositionComboBox->currentIndex();
}

void QMappingAdvancedDialog::setMouseXSpeed(int speed)
{
    ui->mouseXSpeedSpinBox->setValue(speed);
}

void QMappingAdvancedDialog::setMouseYSpeed(int speed)
{
    ui->mouseYSpeedSpinBox->setValue(speed);
}

void QMappingAdvancedDialog::setMousePollingInterval(int interval)
{
    ui->mousePollingIntervalSpinBox->setValue(interval);
}

void QMappingAdvancedDialog::setProcessIconAsTrayIcon(bool checked)
{
    ui->ProcessIconAsTrayIconCheckBox->setChecked(checked);
}

void QMappingAdvancedDialog::setAcceptVirtualGamepadInput(bool checked)
{
    ui->acceptVirtualGamepadInputCheckBox->setChecked(checked);
}

void QMappingAdvancedDialog::setCommonMappingTableEnabled(bool enabled)
{
    ui->enableCommonMappingTableCheckBox->setChecked(enabled);
}

void QMappingAdvancedDialog::setShowWindowPointKey(const QString &keyname)
{
    if (keyname == FUNCTION_KEY_NONE) {
        ui->showWindowPointKeyComboBox->setCurrentIndex(FUNCTION_KEY_NONE_INDEX);
    }
    else if(QKeyMapper_Worker::MultiKeyboardInputList.contains(keyname)) {
        ui->showWindowPointKeyComboBox->setCurrentText(keyname);
    }
    else {
        ui->showWindowPointKeyComboBox->setCurrentText(SHOW_POINTS_IN_WINDOW_KEY);
    }
}

void QMappingAdvancedDialog::setShowScreenPointKey(const QString &keyname)
{
    if (keyname == FUNCTION_KEY_NONE) {
        ui->showScreenPointKeyComboBox->setCurrentIndex(FUNCTION_KEY_NONE_INDEX);
    }
    else if(QKeyMapper_Worker::MultiKeyboardInputList.contains(keyname)) {
        ui->showScreenPointKeyComboBox->setCurrentText(keyname);
    }
    else {
        ui->showScreenPointKeyComboBox->setCurrentText(SHOW_POINTS_IN_SCREEN_KEY);
    }
}

void QMappingAdvancedDialog::setLeftTriggerPressThreshold(int threshold)
{
    ui->LT_Threshold_PressSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setLeftTriggerLightPressThreshold(int threshold)
{
    ui->LT_Threshold_LightPressSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setLeftTriggerReleaseThreshold(int threshold)
{
    ui->LT_Threshold_ReleaseSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setRightTriggerPressThreshold(int threshold)
{
    ui->RT_Threshold_PressSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setRightTriggerLightPressThreshold(int threshold)
{
    ui->RT_Threshold_LightPressSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setRightTriggerReleaseThreshold(int threshold)
{
    ui->RT_Threshold_ReleaseSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setLeftStickPushThreshold(int threshold)
{
    ui->LS_Threshold_PushSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setLeftStickLightPushThreshold(int threshold)
{
    ui->LS_Threshold_LightPushSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setLeftStickReleaseThreshold(int threshold)
{
    ui->LS_Threshold_ReleaseSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setRightStickPushThreshold(int threshold)
{
    ui->RS_Threshold_PushSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setRightStickLightPushThreshold(int threshold)
{
    ui->RS_Threshold_LightPushSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setRightStickReleaseThreshold(int threshold)
{
    ui->RS_Threshold_ReleaseSpinBox->setValue(threshold);
}

void QMappingAdvancedDialog::setGamepadTouchpadXSpeed(double speed)
{
    ui->gamepadTouchpadXSpeedSpinBox->setValue(speed);
}

void QMappingAdvancedDialog::setGamepadTouchpadYSpeed(double speed)
{
    ui->gamepadTouchpadYSpeedSpinBox->setValue(speed);
}

void QMappingAdvancedDialog::setGamepadTouchpadInvertX(bool enabled)
{
    ui->gamepadTouchpadInvertXCheckBox->setChecked(enabled);
}

void QMappingAdvancedDialog::setGamepadTouchpadInvertY(bool enabled)
{
    ui->gamepadTouchpadInvertYCheckBox->setChecked(enabled);
}

void QMappingAdvancedDialog::setCustomNotificationEnabled(bool enabled)
{
    ui->customNotificationEnableCheckBox->setChecked(enabled);
    updateCustomNotificationState();
}

void QMappingAdvancedDialog::setCustomNotificationPosition(int position)
{
    if (NOTIFICATION_POSITION_NONE <= position && position <= NOTIFICATION_POSITION_BOTTOM_RIGHT) {
        ui->customNotificationPositionComboBox->setCurrentIndex(position);
    }
    else {
        ui->customNotificationPositionComboBox->setCurrentIndex(NOTIFICATION_POSITION_DEFAULT);
    }
}

void QMappingAdvancedDialog::setProcessIconAsTrayIconEnabled(bool enabled)
{
    ui->ProcessIconAsTrayIconCheckBox->setEnabled(enabled);
}

bool QMappingAdvancedDialog::isProcessIconAsTrayIconEnabled(void) const
{
    return ui->ProcessIconAsTrayIconCheckBox->isEnabled();
}

void QMappingAdvancedDialog::updateCustomNotificationState()
{
    const bool enabled = ui->customNotificationEnableCheckBox->isChecked();
    ui->customNotificationPositionLabel->setEnabled(enabled);
    ui->customNotificationPositionComboBox->setEnabled(enabled);
    ui->customNotificationSetupButton->setEnabled(enabled);
}

bool QMappingAdvancedDialog::event(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange) {
        if (!isActiveWindow()) {
            close();
        }
    }
    return QDialog::event(event);
}

void QMappingAdvancedDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QWidget *focused = focusWidget();
        if (focused && focused != this) {
            focused->clearFocus();
        }
    }

    QDialog::mousePressEvent(event);
}
