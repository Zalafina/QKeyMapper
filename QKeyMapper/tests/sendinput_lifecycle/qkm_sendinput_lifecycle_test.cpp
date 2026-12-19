#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QSemaphore>
#include <QTimer>
#include <QToolButton>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QSettings>
#include <QScopeGuard>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QStyleOption>
#include <QTabWidget>
#include <QTabBar>
#include <QScopedValueRollback>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QDir>
#include <QAction>
#include <QMenu>
#include <QTranslator>
#include <QLocalSocket>
#include <QUuid>
#include <qt_windows.h>
#include <SDL3/SDL_init.h>
#include <cstring>
#include <thread>
#include <atomic>
#include "../../automation/qkm_control_dialog.h"
#include "../../automation/qkm_ipc_frame.h"
#include "../../automation/qkm_local_identity.h"
#include "../../automation/qkm_source_snapshot.h"
#include "../../automation/qkm_mapping_changes.h"
#include "../../automation/qkm_window_image.h"
#include "../../automation/qkm_window_access.h"
#include "../../automation/qkm_demo_mode.h"
#include "../../automation/qkm_demo_process.h"
#include "../../automation/qkm_demo_host.h"
#ifdef QKM_IBINPUT_OUTPUT_PROBE
#define QKM_OUTPUT_PROBE_IMPLEMENTATION
#include "../ibinput/native_output_probe.h"
#undef QKM_OUTPUT_PROBE_IMPLEMENTATION
#endif

extern void qkmSetLifecycleTestForegroundHwnd(HWND hwnd);
extern void qkmSetDirectSwitchCleanupBarrierHook(void (*hook)());
extern void qkmSetFnSwitchBurstStopBarrierHook(void (*hook)(int));
#include "../../qgeneraladvanceddialog.h"
#include "../../qfloatingbuttonsetupdialog.h"
#include "../../qmappingadvanceddialog.h"
#include "../../qnotificationsetupdialog.h"
#include "../../qvbuttonpanel.h"
#include "../../qitemsetupdialog.h"
#include "../../qkeymapper_worker.h"
#include "../../qkeymapper.h"
#include "../../qkeymapper_qt_compat.h"
#include "../../qkm_input_producer_work.h"
#include "../../qkm_input_owner_fence.h"
#include "../../interception_worker.h"

// Test fixtures observe coordinator state without adding a product control entry.
class QkmMappingStopTestAccess {
public:
    static void armReturn(QKeyMapper *mapper)
    {
        mapper->recordLastAutoMatchedSetting(QStringLiteral("McpReturn"));
        mapper->m_LastAutoMatchedSettingTimer.setInterval(10);
        mapper->startLastAutoMatchedSettingTimer();
    }
    static bool returnCaptured(QKeyMapper *mapper)
    {
        return mapper->m_mappingStopRestoreSetting == QStringLiteral("McpReturn")
            && !mapper->m_LastAutoMatchedSettingTimer.isActive();
    }
    static bool windowGeometryAllowed(QKeyMapper *mapper)
    {
        return mapper->windowGeometryAdjustmentAllowed();
    }
    static QString idleBusyMessage(QKeyMapper *mapper, const QString &fallback)
    {
        return mapper->automationIdleContextBusyMessage(fallback);
    }
    static quint64 loadGeneration(QKeyMapper *mapper) { return mapper->m_MappingLoadGeneration; }
    static QString loadedGroup(QKeyMapper *mapper) { return mapper->m_LoadedMappingSettingGroup; }
    static bool loadAccepted(QKeyMapper *mapper) { return mapper->m_MappingSourceLoadAccepted; }
    static quint64 fenceGeneration(QKeyMapper *mapper) { return mapper->m_mappingStopFenceGeneration; }
    static void deliverOldTail(QKeyMapper *mapper, quint64 operation, quint64 generation)
    {
        mapper->finishMappingStop(operation, generation);
    }
    static bool ibInputStopPending(QKeyMapper *mapper) { return mapper->m_IbInputStopPending; }
    static bool ibInputMatchDeferred(QKeyMapper *mapper) { return mapper->m_IbInputMatchDeferred; }
    static void callSetKeyHook(QKeyMapper *mapper, HWND hwnd) { mapper->setKeyHook(hwnd); }
    static void callSetKeyUnHook(QKeyMapper *mapper) { mapper->setKeyUnHook(); }
    static void callSetKeyMappingRestart(QKeyMapper *mapper) { mapper->setKeyMappingRestart(); }
    static void callCheckGlobalSwitchTimeout(QKeyMapper *mapper) { mapper->checkGlobalSettingSwitchTimeout(); }
    static void callMatchForegroundWindow(QKeyMapper *mapper) { mapper->matchForegroundWindow(); }
    static void callSetKeyMapStatus(QKeyMapper *mapper, QKeyMapper::KeyMapStatus status) { mapper->setKeyMapStatus(status); }
};

class QkmMappingAdditionTestAccess {
public:
    static bool hostHasNoProduct() { return QKeyMapper::m_instance == nullptr; }
    static QJsonObject run(QKeyMapper *mapper, const QString &mode);
    static QJsonObject equality(QKeyMapper *mapper);
    static QJsonObject serialization(QKeyMapper *mapper, bool cold);
    static QJsonObject generalSave(QKeyMapper *mapper, bool rich = false);
    static QJsonObject profileSave(QKeyMapper *mapper, bool cold);
    static QJsonObject windowMatchSave(QKeyMapper *mapper, bool cold);
    static QJsonObject commonSave(QKeyMapper *mapper, bool cold);
    static QJsonObject notificationSave(QKeyMapper *mapper, bool cold);
    static QJsonObject profileOptionSave(QKeyMapper *mapper, bool cold);
    static QJsonObject saveTarget(QKeyMapper *mapper, bool cold);
    static QJsonObject renameSettingsGui(QKeyMapper *mapper);
    static QJsonObject renameUiCapture(QKeyMapper *mapper);
    static QJsonObject itemSetupMouseSpeedUiCapture(QKeyMapper *mapper);
    static QJsonObject mappingPreparation(QKeyMapper *mapper, bool cold);
    static QJsonObject hotKeyPreparation(QKeyMapper *mapper, bool cold);
    static QJsonObject fullSavePayload(QKeyMapper *mapper, bool cold);
    static QJsonObject saveDependencies(QKeyMapper *mapper);
    static QJsonObject saveSnapshot(QKeyMapper *mapper);
    static QJsonObject saveResult(QKeyMapper *mapper, bool cold, bool guiOnly = false,
        const QkmAutomation::AutomationRequest *request = nullptr);
    static void startSaveContext(QKeyMapper *mapper);
    static void managementProbe(QKeyMapper *mapper);
    static QJsonObject saveContext(QKeyMapper *mapper, const QkmAutomation::AutomationRequest &request);
    static QJsonObject saveExecution(QKeyMapper *mapper, const QkmAutomation::AutomationRequest &request);
    static QJsonObject tableState(QKeyMapper *mapper);
    static QJsonObject mappingEditGui(QKeyMapper *mapper);
    static QJsonObject mappingDisabledGui(QKeyMapper *mapper);
    static QJsonObject mappingOriginalConflictGui(QKeyMapper *mapper);
    static QJsonObject pressedState149(QKeyMapper *mapper);
    static QJsonObject sequenceContext150(QKeyMapper *mapper);
    static QJsonObject sequenceRelease150();
    static QJsonObject phase2SequenceHistoryPreview(QKeyMapper *mapper);
    static QJsonObject mappingRemovalGui(QKeyMapper *mapper);
    static QJsonObject mappingRemovalShared(QKeyMapper *mapper);
    static QJsonObject commonComments(QKeyMapper *mapper, const QString &mode);
    static QJsonObject uiLocalization(QKeyMapper *mapper);
    static void uiLocalizationWindows(QKeyMapper *mapper, QJsonObject &evidence)
    {
        evidence.insert(QStringLiteral("advanced_hwnd"), QString::number(quintptr(mapper->m_GeneralAdvancedDialog->winId())));
        evidence.insert(QStringLiteral("control_hwnd"), QString::number(quintptr(mapper->m_McpControlDialog->winId())));
        evidence.insert(QStringLiteral("advanced_visible"), mapper->m_GeneralAdvancedDialog->isVisible());
        evidence.insert(QStringLiteral("control_visible"), mapper->m_McpControlDialog->isVisible());
    }
    static void uiLocalizationAdvanced(QKeyMapper *mapper)
    {
        mapper->m_McpControlDialog->close();
        mapper->m_GeneralAdvancedDialog->show();
        mapper->m_GeneralAdvancedDialog->raise();
        mapper->m_GeneralAdvancedDialog->activateWindow();
    }
};
#include "../../qkm_ibinput_client.h"

namespace {
using namespace QKeyMapperConstants;

struct LifecycleResult {
    QAtomicInt downStarted{0};
    QAtomicInt downFinished{0};
    QAtomicInt upStarted{0};
    QAtomicInt upFinished{0};
    QAtomicInt cancelledDown{0};
    QAtomicInt borrowerCalls{0};
    bool passed = true;
    int activeAtCleanup = 0;
    int pauseAtCleanup = 0;
    qint64 cleanupMs = 0;
    bool stoppedBeforeSubmission = false;
    bool controllersEmptyBeforeDispatch = false;
    bool pendingAfterDispatch = false;
    int stopDownQueued = 0;
    int stopUpQueued = 0;
    quint64 workAtSubmission = 0;
    quint64 workAtBarrier = 0;
    quint64 workAtSecondBarrier = 0;
    quint64 workAfterQueueClear = 0;
    quint64 workAfterJoin = 0;
    QStringList sourceRevisionTrace;
    bool sourceGateBefore = false;
    bool sourceGateAfter = false;
    int idleStatesChecked = 0;
    int callbackDownsTracked = 0;
    int callbackUpsTracked = 0;
    QStringList inputProducerTrace;
    int producerSubmissions = 0;
    quint64 producersWhileTaskWaiting = 0;
    quint64 fenceFirstGeneration = 0;
    quint64 fenceLastGeneration = 0;
    quint64 fenceCancelledGeneration = 0;
    int fenceReachedCount = 0;
    int fenceGuiTurns = 0;
    int fenceOwnersAtRelease = 0;
    bool fencePendingAtRelease = false;
    bool fenceCancelledHookIgnored = false;
    bool fenceInterceptionContextAvailable = false;
    QStringList ownerFenceTrace;
    bool burstCycleTimerDestroyed = false;
    bool burstPressTimerDestroyed = false;
    bool burstSourceContainsKeyAtCleanup = false;
    QAtomicInt drainGuiTurns{0};
    QStringList drainTrace;
    QAtomicInt guiStopDowns{0};
    QAtomicInt guiStopUps{0};
    int guiStopUnhooks = 0;
    int guiStopTimeouts = 0;
    int guiStopCompletions = 0;
    int guiStopTurns = 0;
    bool guiStopBlockedBeforeUnhook = false;
    bool guiStopBlockedAtTimeout = false;
    bool guiStopAdmissionRejected = false;
    QStringList guiStopTrace;
    quint64 guiStopLastOperation = 0;
    quint64 guiStopLastFence = 0;
    bool guiStopStaleIgnored = false;
    bool guiStopReturnCaptured = false;
    bool guiStopReturnLoaded = false;
    int guiStopBusySourceChecks = 0;
    bool drainResourcesIntact = false;
    bool drainFinalPoolsFinished = false;
    int buttonLockAfterDispatch = 0;
    bool observeRepeats = false;
    bool observeSingleRoot = false;
    QMutex traceMutex;
    QStringList repeatTrace;
    QAtomicInt repeatRounds{0};
    int repeatRuns = 0;
    QStringList lifecycleDispatchTrace;
    QStringList sourceContextTrace;
    QStringList virtualReleaseTrace;
    QJsonObject mappingAdditionEvidence;
    QJsonObject mappingEqualityEvidence;
    QJsonObject settingsSerializationEvidence;
    QJsonObject settingsGeneralEvidence;
    QJsonObject commonCommentsEvidence;
    QJsonObject uiLocalizationEvidence;
    QJsonObject ibInputLifecycleEvidence;
};
LifecycleResult *result = nullptr;
QString demoHostFixturePath;
bool demoManagementProbe = false;

class ObservedTask : public SendInputTask {
public:
    using SendInputTask::SendInputTask;
    ObservedTask(const QStringList &keys, int direction, const QString &original)
        : SendInputTask(-1, keys, direction, original, SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL) {}

    void run() override
    {
        if (m_keyupdown == KEY_DOWN) {
            result->downStarted.fetchAndAddRelaxed(1);
            if (s_SendInputTaskControllerMap[m_real_originalkey].task_stopping.loadAcquire()) {
                result->cancelledDown.fetchAndAddRelaxed(1);
            }
        } else {
            result->upStarted.fetchAndAddRelaxed(1);
        }
        SendInputTask::run();
        if (result->observeRepeats) {
            if (m_keyupdown == KEY_DOWN && (m_sendmode == SENDMODE_KEYSEQ_NORMAL
                || (result->observeSingleRoot && m_sendmode == SENDMODE_NORMAL))) {
                QMutexLocker locker(&result->traceMutex);
                result->repeatTrace.append(expandRepeatKeys(expandMacroKeys(m_inputKeys)));
            }
            if (m_keyupdown == KEY_UP && m_original_key.endsWith(QStringLiteral(":") + KEYSEQUENCE_FINAL_STR)) {
                result->repeatRounds.fetchAndAddRelease(1);
            }
        }
        if (m_keyupdown == KEY_DOWN) {
            result->downFinished.fetchAndAddRelaxed(1);
        } else {
            result->upFinished.fetchAndAddRelaxed(1);
        }
    }
};

void submit(const QStringList &keys, int direction, const QString &original)
{
    auto *task = new ObservedTask(keys, direction, original);
    auto &controller = SendInputTask::s_SendInputTaskControllerMap[task->m_real_originalkey];
    controller.task_threadpool->start(task);
}

void finish(bool passed)
{
    result->passed = result->passed && passed;
    if (qEnvironmentVariable("QKM_LIFECYCLE_OWNER_CLOSE") == QStringLiteral("1")) {
        QSaveFile ready(qEnvironmentVariable("QKM_LIFECYCLE_RESULT") + QStringLiteral(".owner-close-ready"));
        const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), result->passed}}).toJson();
        if (ready.open(QIODevice::WriteOnly) && ready.write(bytes) == bytes.size() && ready.commit()) return;
        result->passed = false;
    }
    QMetaObject::invokeMethod(QCoreApplication::instance(), []() {
        QCoreApplication::exit(result->passed ? 0 : 2);
    }, Qt::QueuedConnection);
}

void installOwnerFenceTest(bool cancel)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [cancel] {
        auto *fence = new InputOwnerFence(QCoreApplication::instance());
        auto *hook = QKeyMapper_Hook_Proc::getInstance();
        const auto entered = QSharedPointer<QSemaphore>::create();
        const auto blocked = QSharedPointer<QSemaphore>::create();
        result->fenceInterceptionContextAvailable = Interception_Worker::getInterceptionContext() != nullptr;
        QObject::connect(fence, &InputOwnerFence::ownerObserved, fence, [](quint64 generation, int owners) {
            result->ownerFenceTrace.append(QStringLiteral("%1:%2").arg(generation).arg(owners));
        });
        QObject::connect(fence, &InputOwnerFence::reached, fence, [fence, cancel](quint64 generation) {
            ++result->fenceReachedCount;
            const bool passed = generation == result->fenceLastGeneration && !fence->pending()
                && fence->observedOwners() == InputOwnerFence::All && result->fenceReachedCount == 1
                && result->fenceLastGeneration > result->fenceFirstGeneration && result->fenceGuiTurns > 0
                && result->fencePendingAtRelease
                && (!cancel || (result->fenceCancelledHookIgnored
                    && generation > result->fenceCancelledGeneration));
            fence->deleteLater();
            finish(passed);
        });
        if (cancel) {
            QObject::connect(hook, &QKeyMapper_Hook_Proc::inputFenceReached_Signal, fence,
                [fence](quint64 generation) {
                    if (generation == result->fenceCancelledGeneration) {
                        result->fenceCancelledHookIgnored = !fence->pending() && result->fenceReachedCount == 0;
                        result->fenceLastGeneration = fence->request();
                    }
                }, Qt::QueuedConnection);
        }
        QMetaObject::invokeMethod(hook, [entered, blocked] {
            entered->release();
            blocked->acquire();
        }, Qt::QueuedConnection);
        result->fenceFirstGeneration = fence->request();
        result->fenceLastGeneration = fence->request();
        auto *poll = new QTimer(fence);
        QObject::connect(poll, &QTimer::timeout, fence, [fence, poll, entered, blocked, cancel] {
            ++result->fenceGuiTurns;
            if (entered->available() == 0
                || fence->observedOwners() != (InputOwnerFence::Worker | InputOwnerFence::Interception)) { return; }
            poll->stop();
            result->fenceOwnersAtRelease = fence->observedOwners();
            result->fencePendingAtRelease = fence->pending() && result->fenceReachedCount == 0;
            if (cancel) {
                result->fenceCancelledGeneration = result->fenceLastGeneration;
                fence->cancel();
            }
            blocked->release();
        });
        poll->start(1);
        QTimer::singleShot(3000, fence, [fence, blocked] {
            fence->cancel();
            blocked->release();
            finish(false);
        });
    }, Qt::QueuedConnection);
}

void installSessionLockQueueTest(QKeyMapper_Worker *worker)
{
    result->sourceGateBefore = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
    result->passed = !result->sourceGateBefore && SendInputWorkItem::outstanding() == 0
        && QKeyMapper::getInstance()->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED
        && QKeyMapper_Worker::pressedRealKeysList.isEmpty();
    if (!result->passed) { finish(false); return; }
    QKeyMapper_Worker::pressedRealKeysList.append(QStringLiteral("QkmSessionProbe"));
    QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.append(QStringLiteral("QkmSessionProbe"));
    emit worker->sessionLockStateChanged_Signal(true, QSharedPointer<SendInputWorkItem>::create());
    emit worker->sessionLockStateChanged_Signal(false, QSharedPointer<SendInputWorkItem>::create());
    result->workAtSubmission = SendInputWorkItem::outstanding();
    result->sourceGateAfter = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
    QMetaObject::invokeMethod(worker, [] {
        result->workAtBarrier = SendInputWorkItem::outstanding();
        finish(result->workAtSubmission == 2 && result->workAtBarrier == 0 && result->sourceGateAfter
            && QKeyMapper_Worker::pressedRealKeysList.isEmpty()
            && QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.isEmpty()
            && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED);
    }, Qt::QueuedConnection);
}

void installSendInputDrainTest(QKeyMapper_Worker *worker, const QString &mode)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [worker, mode] {
        auto *heartbeat = new QTimer(QCoreApplication::instance());
        QObject::connect(heartbeat, &QTimer::timeout, heartbeat, [] { result->drainGuiTurns.fetchAndAddRelaxed(1); });
        heartbeat->start(5);
        QMetaObject::invokeMethod(worker, [worker, mode, heartbeat] {
            auto *previousData = QKeyMapper::KeyMappingDataList;
            auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
            auto &row = data->first();
            row.Original_Key = SENDON_MAPPINGSTOP_STR;
            row.Mapping_Keys = QStringList{QStringLiteral("QkmProbeNoOp⏱250")};
            row.Pure_OriginalKeys = QStringList{row.Original_Key};
            QKeyMapper::KeyMappingDataList = data;
            const auto finished = QSharedPointer<bool>::create(false);
            const auto finishTest = [worker, previousData, data, heartbeat, finished] {
                if (*finished) { return; }
                *finished = true;
                QMetaObject::invokeMethod(worker, [previousData, data, heartbeat] {
                    SendInputTask::clearSendInputTaskControllerMap();
                    QKeyMapper::KeyMappingDataList = previousData;
                    delete data;
                    QMetaObject::invokeMethod(heartbeat, [heartbeat] {
                        heartbeat->stop();
                        heartbeat->deleteLater();
                        finish(result->passed && SendInputWorkItem::outstanding() == 0);
                    }, Qt::QueuedConnection);
                }, Qt::QueuedConnection);
            };
            QObject::connect(worker, &QKeyMapper_Worker::sendInputDrainObserved_Signal, worker,
                [worker, mode, finishTest](quint64 generation, const QString &outcome) {
                    result->drainTrace.append(QStringLiteral("%1:%2").arg(generation).arg(outcome));
                    if (outcome == QStringLiteral("timeout") || outcome == QStringLiteral("superseded")
                        || outcome == QStringLiteral("shutdown")) {
                        const auto controller = SendInputTask::s_SendInputTaskControllerMap.constFind(SENDON_MAPPINGSTOP_STR);
                        result->drainResourcesIntact = SendInputWorkItem::outstanding() > 0
                            && controller != SendInputTask::s_SendInputTaskControllerMap.cend()
                            && !controller->task_stopping.loadAcquire() && !SendInputTask::poolsFinished();
                        result->passed = result->passed && result->drainResourcesIntact;
                        if (mode == QStringLiteral("drain_timeout") && generation == 1
                            && outcome == QStringLiteral("timeout")) {
                            worker->observeSendInputDrain(2, 2000);
                            return;
                        }
                        if ((mode == QStringLiteral("drain_supersede") && generation == 1
                                && outcome == QStringLiteral("superseded"))
                            || (mode == QStringLiteral("drain_shutdown") && generation == 1
                                && outcome == QStringLiteral("shutdown"))) { return; }
                        result->passed = false;
                        finishTest();
                        return;
                    }
                    const QStringList expected = mode == QStringLiteral("drain_wait")
                        ? QStringList{QStringLiteral("1:drained")}
                        : mode == QStringLiteral("drain_timeout")
                        ? QStringList{QStringLiteral("1:timeout"), QStringLiteral("2:drained")}
                        : QStringList{QStringLiteral("1:superseded"), QStringLiteral("2:drained")};
                    result->drainFinalPoolsFinished = SendInputTask::poolsFinished();
                    result->passed = result->passed && outcome == QStringLiteral("drained")
                        && result->drainTrace == expected && result->drainFinalPoolsFinished
                        && SendInputWorkItem::outstanding() == 0 && InputProducerWorkItem::outstanding() == 0
                        && result->drainGuiTurns.loadAcquire() > 0;
                    finishTest();
                }, Qt::DirectConnection);
            worker->emit_sendInputKeysSignal_Wrapper(0, row.Mapping_Keys, KEY_DOWN, row.Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
            worker->emit_sendInputKeysSignal_Wrapper(0, row.Mapping_Keys, KEY_UP, row.Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
            QMetaObject::invokeMethod(worker, [worker, mode, finishTest] {
                worker->observeSendInputDrain(1, mode == QStringLiteral("drain_timeout") ? 25 : 2000);
                if (mode == QStringLiteral("drain_supersede")) {
                    worker->observeSendInputDrain(2, 2000);
                    worker->observeSendInputDrain(1, 2000);
                }
                if (mode == QStringLiteral("drain_shutdown")) {
                    const bool invoked = QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);
                    result->passed = result->passed && invoked
                        && result->drainTrace == QStringList{QStringLiteral("1:shutdown")};
                    finishTest();
                }
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void clickMappingButton(QWidget *button)
{
    const QPoint local(8, button->height() / 2);
    const QPointF window = button->mapTo(button->window(), local);
    const QPointF global = button->mapToGlobal(local);
    QMouseEvent press(QEvent::MouseButtonPress, local, window, global,
        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, local, window, global,
        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(button, &press);
    QCoreApplication::sendEvent(button, &release);
}

int clickSaveAsNewPromptIfShown(QKeyMapper *mapper, const std::function<void()> &trigger)
{
    int renamePrompts = 0;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, mapper, [&]() {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) { return; }
        if (auto *saveAs = box->findChild<QPushButton *>(QStringLiteral("saveAsNewButton"))) {
            answer.stop();
            ++renamePrompts;
            clickMappingButton(saveAs);
        }
    });
    answer.start(10);
    trigger();
    answer.stop();
    return renamePrompts;
}

bool prepareGuiStopReturnFixture()
{
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    ini.setValue(QString::fromLatin1(SETTINGSELECT), QString::fromLatin1(GROUPNAME_GLOBALSETTING));
    for (const QString &group : {QString::fromLatin1(GROUPNAME_GLOBALSETTING), QStringLiteral("McpReturn")}) {
        ini.beginGroup(group);
        ini.setValue(QString::fromLatin1(KEYMAPDATA_ORIGINALKEYS), QString());
        ini.setValue(QString::fromLatin1(KEYMAPDATA_MAPPINGKEYS), QString());
        ini.setValue(QStringLiteral("MappingTable_TabNameList"),
            QStringList{group == QLatin1String(GROUPNAME_GLOBALSETTING) ? QStringLiteral("GlobalTab") : QStringLiteral("ReturnTab")});
        ini.setValue(QString::fromLatin1(AUTOSTARTMAPPING_CHECKED),
            group == QLatin1String(GROUPNAME_GLOBALSETTING) ? int(Qt::Checked) : int(Qt::Unchecked));
        ini.setValue(QStringLiteral("EnableSystemFilterKeyChecked"), false);
        ini.setValue(QStringLiteral("DisableFilterKeyClickSoundChecked"), false);
        ini.endGroup();
    }
    ini.sync();
    return ini.status() == QSettings::NoError;
}

#ifdef QKM_IBINPUT_OUTPUT_PROBE
bool prepareIbInputLifecycleFixture(const QString &mode)
{
    const bool foregroundProfiles = mode == QStringLiteral("ibinput_defer_load_preserves_stop_action")
        || mode == QStringLiteral("ibinput_direct_switch_uses_old_source")
        || mode == QStringLiteral("ibinput_abc_switch_preserves_old_source");
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    ini.setValue(QString::fromLatin1(SETTINGSELECT), QString::fromLatin1(GROUPNAME_GLOBALSETTING));
    ini.setValue(QStringLiteral("GlobalSettingSwitchTimeout"), foregroundProfiles ? 5000 : 0);
    ini.setValue(QStringLiteral("GlobalMappingDisableInFullscreen"), false);
    ini.setValue(QStringLiteral("MappingStartActionMode"), 0);
    ini.setValue(QStringLiteral("IbInputPreferredBackend"), QStringLiteral("auto"));
    ini.setValue(QStringLiteral("IbInputUnavailablePolicy"), QStringLiteral("block"));
    ini.setValue(QStringLiteral("StartupAutoMonitoring"), false);
    ini.setValue(QString::fromLatin1(CLOSETO_SYSTEMTRAY), false);
    ini.setValue(QString::fromLatin1(CLOSETO_SYSTEMTRAY_DECIDED), true);
    ini.setValue(QStringLiteral("NotShow_FilterKeysDisabled"), true);
    ini.setValue(QStringLiteral("NotShow_VersionUnmatched"), true);
    ini.beginGroup(QString::fromLatin1(GROUPNAME_GLOBALSETTING));
    ini.setValue(QString::fromLatin1(KEYMAPDATA_ORIGINALKEYS), QString());
    ini.setValue(QString::fromLatin1(KEYMAPDATA_MAPPINGKEYS), QString());
    ini.setValue(QStringLiteral("MappingTable_TabNameList"), QStringList{QStringLiteral("GlobalTab")});
    ini.setValue(QString::fromLatin1(AUTOSTARTMAPPING_CHECKED),
        foregroundProfiles ? int(Qt::Unchecked) : int(Qt::Checked));
    ini.setValue(QStringLiteral("EnableSystemFilterKeyChecked"), false);
    ini.setValue(QStringLiteral("DisableFilterKeyClickSoundChecked"), false);
    ini.endGroup();
    const auto writeAutoProfile = [&](const QString &group, const QString &tabName, const QString &windowTitle,
                                      const QString &oriKeys, const QString &mapKeys, const QString &methods) {
        ini.beginGroup(group);
        ini.setValue(QString::fromLatin1(PROCESSINFO_FILENAME), QStringLiteral("QKeyMapperSendInputLifecycleTest.exe"));
        ini.setValue(QString::fromLatin1(PROCESSINFO_FILENAME_MATCH_INDEX), WINDOWINFO_MATCH_INDEX_CONTAINS);
        ini.setValue(QString::fromLatin1(PROCESSINFO_WINDOWTITLE), windowTitle);
        ini.setValue(QString::fromLatin1(PROCESSINFO_WINDOWTITLE_MATCH_INDEX), WINDOWINFO_MATCH_INDEX_EQUALS);
        ini.setValue(QString::fromLatin1(AUTOSTARTMAPPING_CHECKED), int(Qt::Checked));
        ini.setValue(QStringLiteral("MappingTable_TabNameList"), QStringList{tabName});
        ini.setValue(QString::fromLatin1(KEYMAPDATA_ORIGINALKEYS), oriKeys);
        ini.setValue(QString::fromLatin1(KEYMAPDATA_MAPPINGKEYS), mapKeys);
        ini.setValue(QString::fromLatin1(KEYMAPDATA_SENDMAPPINGKEYMETHOD), methods);
        ini.setValue(QStringLiteral("EnableSystemFilterKeyChecked"), false);
        ini.setValue(QStringLiteral("DisableFilterKeyClickSoundChecked"), false);
        ini.endGroup();
    };
    if (mode == QStringLiteral("ibinput_defer_load_preserves_stop_action")) {
        writeAutoProfile(QStringLiteral("QkmIbProfileA"), QStringLiteral("TabA"), QStringLiteral("QkmIbTargetA"),
            QStringLiteral("W#SendOnMappingStop"), QStringLiteral("A#K"), QStringLiteral("3#3"));
        writeAutoProfile(QStringLiteral("QkmIbProfileB"), QStringLiteral("TabB"), QStringLiteral("QkmIbTargetB"),
            QStringLiteral("W#SendOnMappingStop"), QStringLiteral("B#L"), QStringLiteral("3#3"));
    } else if (mode == QStringLiteral("ibinput_direct_switch_uses_old_source")) {
        writeAutoProfile(QStringLiteral("QkmIbMixedA"), QStringLiteral("MixedTabA"), QStringLiteral("QkmIbMixedWinA"),
            QStringLiteral("Q#W"), QStringLiteral("X#Y"), QStringLiteral("0#3"));
        writeAutoProfile(QStringLiteral("QkmIbMixedB"), QStringLiteral("MixedTabB"), QStringLiteral("QkmIbMixedWinB"),
            QStringLiteral("Q#W"), QStringLiteral("T#Z"), QStringLiteral("0#3"));
    } else if (mode == QStringLiteral("ibinput_abc_switch_preserves_old_source")) {
        writeAutoProfile(QStringLiteral("QkmIbAbcA"), QStringLiteral("AbcTabA"), QStringLiteral("QkmIbAbcWinA"),
            QStringLiteral("Q#W#E"), QStringLiteral("X#Y#M"), QStringLiteral("0#3#0"));
        ini.beginGroup(QStringLiteral("QkmIbAbcA"));
        ini.setValue(QString::fromLatin1(KEYMAPDATA_BURST), QStringLiteral("OFF#OFF#ON"));
        ini.setValue(QString::fromLatin1(KEYMAPDATA_BURSTPRESS_TIME), QStringLiteral("40#40#5000"));
        ini.setValue(QString::fromLatin1(KEYMAPDATA_BURSTRELEASE_TIME), QStringLiteral("20#20#5000"));
        ini.endGroup();
        writeAutoProfile(QStringLiteral("QkmIbAbcB"), QStringLiteral("AbcTabB"), QStringLiteral("QkmIbAbcWinB"),
            QStringLiteral("Q#W"), QStringLiteral("T#Z"), QStringLiteral("0#3"));
        writeAutoProfile(QStringLiteral("QkmIbAbcC"), QStringLiteral("AbcTabC"), QStringLiteral("QkmIbAbcWinC"),
            QStringLiteral("Q#W#E"), QStringLiteral("U#V#N"), QStringLiteral("0#3#0"));
        ini.beginGroup(QStringLiteral("QkmIbAbcC"));
        ini.setValue(QString::fromLatin1(KEYMAPDATA_BURST), QStringLiteral("OFF#OFF#ON"));
        ini.setValue(QString::fromLatin1(KEYMAPDATA_BURSTPRESS_TIME), QStringLiteral("40#40#5000"));
        ini.setValue(QString::fromLatin1(KEYMAPDATA_BURSTRELEASE_TIME), QStringLiteral("20#20#5000"));
        ini.endGroup();
    }
    ini.sync();
    return ini.status() == QSettings::NoError;
}

MAP_KEYDATA makeIbInputLifecycleRow(const QString &oriKey, const QString &mapKey, int method)
{
    MAP_KEYDATA row;
    row.Original_Key = oriKey;
    row.Mapping_Keys = splitMappingKeyString(mapKey, SPLIT_WITH_NEXT);
    row.MappingKeys_KeyUp = row.Mapping_Keys;
    row.Pure_OriginalKeys = QStringList{oriKey};
    row.Pure_MappingKeys = row.Mapping_Keys;
    row.Pure_MappingKeys_KeyUp = row.Pure_MappingKeys;
    row.SendMappingKeyMethod = method;
    return row;
}

QList<MAP_KEYDATA> makeQInputReceiverIbRows()
{
    return {
        makeIbInputLifecycleRow(QStringLiteral("W"), QStringLiteral("Mouse-L:W(175,55)"), SENDMAPPINGKEY_METHOD_IBINPUT),
        makeIbInputLifecycleRow(QStringLiteral("S"), QStringLiteral("Mouse-L:W(166,192)"), SENDMAPPINGKEY_METHOD_IBINPUT),
        makeIbInputLifecycleRow(QStringLiteral("A"), QStringLiteral("Mouse-L:W(37,76)"), SENDMAPPINGKEY_METHOD_IBINPUT),
        makeIbInputLifecycleRow(QStringLiteral("D"), QStringLiteral("Mouse-L:W(252,103)"), SENDMAPPINGKEY_METHOD_IBINPUT),
    };
}

QString currentPopupMessageText()
{
    for (QWidget *widget : QApplication::topLevelWidgets()) {
        if (auto *label = qobject_cast<QPopupMessageLabel *>(widget)) {
            return label->text();
        }
    }
    return {};
}

void clearPopupMessageWidget()
{
    for (QWidget *widget : QApplication::topLevelWidgets()) {
        if (auto *label = qobject_cast<QPopupMessageLabel *>(widget)) {
            label->hide();
            label->clear();
        }
    }
}

void installIbInputLifecycleTest(QKeyMapper_Worker *worker, const QString &mode)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [worker, mode] {
        auto *mapper = QKeyMapper::getInstance();
        auto *button = mapper->findChild<QToolButton *>(QStringLiteral("keymapButton"));
        auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *combo = mapper->findChild<QComboBox *>(QStringLiteral("settingselectComboBox"));
        const int tab = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
        if (!button || !editor || !combo || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE
            || QkmMappingStopTestAccess::ibInputStopPending(mapper)
            || QkmIbInputClient::instance().busy()
            || tab < 0 || tab >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
            result->ibInputLifecycleEvidence.insert(QStringLiteral("precondition_failed"), true);
            finish(false);
            return;
        }
        auto *source = QKeyMapper::s_KeyMappingTabInfoList.at(tab).KeyMappingData;
        const auto backup = QSharedPointer<QList<MAP_KEYDATA>>::create(*source);
        auto *context = new QObject(mapper);
        const auto stage = QSharedPointer<int>::create(0);
        const auto gen1 = QSharedPointer<quint64>::create(0);
        const auto gen2 = QSharedPointer<quint64>::create(0);
        const auto gen3 = QSharedPointer<quint64>::create(0);
        const auto faults = QSharedPointer<QStringList>::create();
        const auto hold = QSharedPointer<QSemaphore>::create();
        const auto entered = QSharedPointer<QSemaphore>::create();
        const auto workerFenceDone = QSharedPointer<bool>::create(false);
        const auto deadline = QSharedPointer<QElapsedTimer>::create();
        deadline->start();

        QObject::connect(worker, &QKeyMapper_Worker::ibInputFault_Signal, context,
            [faults](const QString &detail, quint64 generation) {
                faults->append(QStringLiteral("g%1:%2").arg(generation).arg(detail));
            }, Qt::QueuedConnection);

        const auto finalize = [context, source, backup, faults](bool ok, QJsonObject info) {
            info.insert(QStringLiteral("faults"), QJsonArray::fromStringList(*faults));
            info.insert(QStringLiteral("passed"), ok);
            result->ibInputLifecycleEvidence = info;
            *source = *backup;
            QKeyMapper::restoreKeyMappingDataListPointer();
            context->deleteLater();
            finish(ok);
        };

        // Start initial IbInput run (Global Tab7, QInputReceiver Tab1, or Codex regression fixture).
        if (mode == QStringLiteral("ibinput_direct_switch_deadlock")
            || mode == QStringLiteral("ibinput_seamless_to_sendinput_leak")) {
            *source = QList<MAP_KEYDATA>{makeIbInputLifecycleRow(
                QStringLiteral("Q"), QStringLiteral("Mouse-L(564,335)"), SENDMAPPINGKEY_METHOD_IBINPUT)};
        } else if (mode == QStringLiteral("ibinput_duplicate_unhook_preserves_stop_action")) {
            *source = QList<MAP_KEYDATA>{
                makeIbInputLifecycleRow(QStringLiteral("W"), QStringLiteral("A"), SENDMAPPINGKEY_METHOD_IBINPUT),
                makeIbInputLifecycleRow(QString::fromLatin1(SENDON_MAPPINGSTOP_STR),
                    QStringLiteral("B⏱150»C"), SENDMAPPINGKEY_METHOD_IBINPUT),
            };
        } else if (mode == QStringLiteral("ibinput_mixed_switch_releases_outputs")) {
            *source = QList<MAP_KEYDATA>{
                makeIbInputLifecycleRow(QStringLiteral("Q"), QStringLiteral("X"), SENDMAPPINGKEY_METHOD_SENDINPUT),
                makeIbInputLifecycleRow(QStringLiteral("W"), QStringLiteral("Y"), SENDMAPPINGKEY_METHOD_IBINPUT),
            };
        } else {
            *source = makeQInputReceiverIbRows();
        }
        mapper->refreshKeyMappingDataTableByTabIndex(tab);
        clearPopupMessageWidget();
        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);

        auto *poll = new QTimer(context);
        QObject::connect(poll, &QTimer::timeout, context,
            [worker, mapper, button, editor, combo, source, tab, mode, stage, gen1, gen2, gen3, faults, hold, entered, workerFenceDone, deadline, poll, finalize] {
                auto &client = QkmIbInputClient::instance();
                const auto status = client.statusSnapshot();
                if (deadline->elapsed() > 10000) {
                    hold->release(2);
                    poll->stop();
                    finalize(false, QJsonObject{
                        {QStringLiteral("timeout_stage"), *stage},
                        {QStringLiteral("gui_status"), int(mapper->m_KeyMapStatus)},
                        {QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper)},
                        {QStringLiteral("connected"), status.connected},
                        {QStringLiteral("ib_gen"), QString::number(qkmCurrentIbInputGeneration())},
                        {QStringLiteral("requested_gen"), QString::number(client.requestedGeneration())},
                        {QStringLiteral("worker_state"), QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire()},
                    });
                    return;
                }

                if (*stage == 0) {
                    if (status.connected && qkmCurrentIbInputGeneration() != 0
                        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STARTED
                        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_MAPPING_GLOBAL) {
                        *gen1 = qkmCurrentIbInputGeneration();
                        *stage = 1;
                    }
                    return;
                }

                if (mode == QStringLiteral("ibinput_direct_switch_deadlock")) {
                    if (*stage == 1) {
                        // Simulate matchForegroundWindow() direct GLOBAL -> MATCHED setKeyHook without setKeyUnHook.
                        *source = makeQInputReceiverIbRows();
                        mapper->refreshKeyMappingDataTableByTabIndex(tab);
                        clearPopupMessageWidget();
                        QkmMappingStopTestAccess::callSetKeyHook(mapper, nullptr);
                        QkmMappingStopTestAccess::callSetKeyMapStatus(mapper, QKeyMapper::KEYMAP_MAPPING_MATCHED);
                        *gen2 = client.requestedGeneration();
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (!*workerFenceDone) return;
                        // If a fault triggered beginMappingStop(), wait until finishMappingStop() settles to KEYMAP_IDLE.
                        if (mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING) return;
                        if (mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE) {
                            // Unpatched bug path: observe exact Image-1 split-brain state & click popup!
                            QCoreApplication::processEvents();
                            const bool pendingBeforeClick = QkmMappingStopTestAccess::ibInputStopPending(mapper);
                            const bool btnEnabledBeforeClick = button->isEnabled();
                            const bool editorEnabledBeforeClick = editor->isEnabled();
                            const bool comboEnabledBeforeClick = combo->isEnabled();
                            const QString btnTextBeforeClick = button->text();
                            const QString faultPopup = currentPopupMessageText();
                            clearPopupMessageWidget();
                            mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                            const QString clickPopup = currentPopupMessageText();
                            poll->stop();
                            finalize(false, QJsonObject{
                                {QStringLiteral("reproduced_deadlock"), pendingBeforeClick && btnEnabledBeforeClick && !editorEnabledBeforeClick},
                                {QStringLiteral("gen1"), QString::number(*gen1)},
                                {QStringLiteral("gen2"), QString::number(*gen2)},
                                {QStringLiteral("requested_gen"), QString::number(client.requestedGeneration())},
                                {QStringLiteral("ib_gen"), QString::number(qkmCurrentIbInputGeneration())},
                                {QStringLiteral("client_connected"), status.connected},
                                {QStringLiteral("client_busy"), client.busy()},
                                {QStringLiteral("stop_pending"), pendingBeforeClick},
                                {QStringLiteral("keymap_button_enabled"), btnEnabledBeforeClick},
                                {QStringLiteral("keymap_button_text"), btnTextBeforeClick},
                                {QStringLiteral("editor_enabled"), editorEnabledBeforeClick},
                                {QStringLiteral("combo_enabled"), comboEnabledBeforeClick},
                                {QStringLiteral("fault_popup"), faultPopup},
                                {QStringLiteral("click_popup"), clickPopup},
                            });
                            return;
                        }
                        // Patched path: direct switch succeeded cleanly to G2, now stop mapping and verify restart!
                        const bool switchedCleanly = faults->isEmpty() && status.connected
                            && qkmCurrentIbInputGeneration() == *gen2 && *gen2 > *gen1
                            && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STARTED;
                        if (!switchedCleanly) {
                            poll->stop();
                            finalize(false, QJsonObject{
                                {QStringLiteral("switched_cleanly"), false},
                                {QStringLiteral("gen1"), QString::number(*gen1)},
                                {QStringLiteral("gen2"), QString::number(*gen2)},
                                {QStringLiteral("ib_gen"), QString::number(qkmCurrentIbInputGeneration())},
                                {QStringLiteral("connected"), status.connected},
                                {QStringLiteral("worker_state"), QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire()},
                            });
                            return;
                        }
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        const bool idleClean = !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && !status.connected && qkmCurrentIbInputGeneration() == 0
                            && button->isEnabled() && editor->isEnabled() && combo->isEnabled();
                        if (!idleClean) {
                            poll->stop();
                            finalize(false, QJsonObject{
                                {QStringLiteral("idle_clean"), false},
                                {QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper)},
                                {QStringLiteral("keymap_button_enabled"), button->isEnabled()},
                                {QStringLiteral("editor_enabled"), editor->isEnabled()},
                            });
                            return;
                        }
                        // Verify starting again works with zero popup/fault, then stop cleanly.
                        clearPopupMessageWidget();
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4) {
                        if (!status.connected || qkmCurrentIbInputGeneration() <= *gen2
                            || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STARTED) return;
                        *gen3 = qkmCurrentIbInputGeneration();
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 5;
                        return;
                    }
                    if (*stage == 5) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        const bool ok = faults->isEmpty() && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && !status.connected && qkmCurrentIbInputGeneration() == 0
                            && button->isEnabled() && editor->isEnabled() && combo->isEnabled()
                            && currentPopupMessageText().isEmpty();
                        poll->stop();
                        finalize(ok, QJsonObject{
                            {QStringLiteral("gen1"), QString::number(*gen1)},
                            {QStringLiteral("gen2"), QString::number(*gen2)},
                            {QStringLiteral("gen3"), QString::number(*gen3)},
                            {QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper)},
                            {QStringLiteral("keymap_button_enabled"), button->isEnabled()},
                            {QStringLiteral("editor_enabled"), editor->isEnabled()},
                            {QStringLiteral("click_popup"), currentPopupMessageText()},
                        });
                        return;
                    }
                } else if (mode == QStringLiteral("ibinput_restart_stop_deadlock")) {
                    if (*stage == 1) {
                        // Hold Worker while GUI queues setKeyMappingRestart() then immediately begins stop.
                        QMetaObject::invokeMethod(worker, [hold, entered] {
                            entered->release();
                            hold->tryAcquire(1, 5000);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (entered->available() == 0) return;
                        QkmMappingStopTestAccess::callSetKeyMappingRestart(mapper);
                        *gen2 = client.requestedGeneration();
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        hold->release();
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        const bool pending = QkmMappingStopTestAccess::ibInputStopPending(mapper);
                        const bool btnEnabled = button->isEnabled();
                        const bool editorEnabled = editor->isEnabled();
                        clearPopupMessageWidget();
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        const QString clickPopup = currentPopupMessageText();
                        if (pending || !btnEnabled || !editorEnabled || !clickPopup.isEmpty()) {
                            poll->stop();
                            finalize(false, QJsonObject{
                                {QStringLiteral("reproduced_deadlock"), pending || !btnEnabled || !editorEnabled},
                                {QStringLiteral("gen1"), QString::number(*gen1)},
                                {QStringLiteral("gen2"), QString::number(*gen2)},
                                {QStringLiteral("requested_gen"), QString::number(client.requestedGeneration())},
                                {QStringLiteral("ib_gen"), QString::number(qkmCurrentIbInputGeneration())},
                                {QStringLiteral("client_connected"), status.connected},
                                {QStringLiteral("client_busy"), client.busy()},
                                {QStringLiteral("stop_pending"), pending},
                                {QStringLiteral("keymap_button_enabled"), btnEnabled},
                                {QStringLiteral("editor_enabled"), editorEnabled},
                                {QStringLiteral("click_popup"), clickPopup},
                            });
                            return;
                        }
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4) {
                        if (!status.connected || qkmCurrentIbInputGeneration() <= *gen2
                            || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STARTED) return;
                        *gen3 = qkmCurrentIbInputGeneration();
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 5;
                        return;
                    }
                    if (*stage == 5) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        const bool ok = faults->isEmpty() && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && !status.connected && qkmCurrentIbInputGeneration() == 0
                            && button->isEnabled() && editor->isEnabled();
                        poll->stop();
                        finalize(ok, QJsonObject{
                            {QStringLiteral("gen1"), QString::number(*gen1)},
                            {QStringLiteral("gen2"), QString::number(*gen2)},
                            {QStringLiteral("gen3"), QString::number(*gen3)},
                            {QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper)},
                            {QStringLiteral("keymap_button_enabled"), button->isEnabled()},
                            {QStringLiteral("editor_enabled"), editor->isEnabled()},
                        });
                        return;
                    }
                } else if (mode == QStringLiteral("ibinput_seamless_to_sendinput_leak")) {
                    if (*stage == 1) {
                        // Direct setKeyHook from IbInput(G1) to SendInput-only profile(G2).
                        *source = QList<MAP_KEYDATA>{makeIbInputLifecycleRow(
                            QStringLiteral("A"), QStringLiteral("B"), SENDMAPPINGKEY_METHOD_SENDINPUT)};
                        mapper->refreshKeyMappingDataTableByTabIndex(tab);
                        QkmMappingStopTestAccess::callSetKeyHook(mapper, nullptr);
                        QkmMappingStopTestAccess::callSetKeyMapStatus(mapper, QKeyMapper::KEYMAP_MAPPING_MATCHED);
                        *gen2 = client.requestedGeneration();
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (!*workerFenceDone) return;
                        const bool leaked = status.connected;
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("connected_during_sendinput"), leaked);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_gen_during_sendinput"),
                            QString::number(qkmCurrentIbInputGeneration()));
                        // Now seamlessly switch back to IbInput(G3).
                        *source = makeQInputReceiverIbRows();
                        mapper->refreshKeyMappingDataTableByTabIndex(tab);
                        QkmMappingStopTestAccess::callSetKeyHook(mapper, nullptr);
                        *gen3 = client.requestedGeneration();
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (!*workerFenceDone) return;
                        if (mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING) return;
                        const bool leaked = result->ibInputLifecycleEvidence.value(QStringLiteral("connected_during_sendinput")).toBool();
                        if (leaked || !faults->isEmpty() || !status.connected || qkmCurrentIbInputGeneration() != *gen3) {
                            QCoreApplication::processEvents();
                            QJsonObject info = result->ibInputLifecycleEvidence;
                            info.insert(QStringLiteral("gen1"), QString::number(*gen1));
                            info.insert(QStringLiteral("gen2"), QString::number(*gen2));
                            info.insert(QStringLiteral("gen3"), QString::number(*gen3));
                            info.insert(QStringLiteral("connected_after_return"), status.connected);
                            info.insert(QStringLiteral("ib_gen_after_return"), QString::number(qkmCurrentIbInputGeneration()));
                            info.insert(QStringLiteral("gui_status"), int(mapper->m_KeyMapStatus));
                            info.insert(QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper));
                            if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) {
                                mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                                *stage = 99;
                                result->ibInputLifecycleEvidence = info;
                                return;
                            }
                            poll->stop();
                            finalize(false, info);
                            return;
                        }
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4 || *stage == 99) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        const bool ok = (*stage == 4) && faults->isEmpty()
                            && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && !status.connected && qkmCurrentIbInputGeneration() == 0
                            && button->isEnabled() && editor->isEnabled();
                        QJsonObject info = result->ibInputLifecycleEvidence;
                        info.insert(QStringLiteral("gen1"), QString::number(*gen1));
                        info.insert(QStringLiteral("gen2"), QString::number(*gen2));
                        info.insert(QStringLiteral("gen3"), QString::number(*gen3));
                        info.insert(QStringLiteral("stop_pending_final"), QkmMappingStopTestAccess::ibInputStopPending(mapper));
                        poll->stop();
                        finalize(ok, info);
                        return;
                    }
                } else if (mode == QStringLiteral("ibinput_zero_timeout_global_switch")) {
                    if (*stage == 1) {
                        // Treat active IbInput run as matched window, hold Worker, unhook, and run 0ms global switch.
                        QkmMappingStopTestAccess::callSetKeyMapStatus(mapper, QKeyMapper::KEYMAP_MAPPING_MATCHED);
                        QMetaObject::invokeMethod(worker, [hold, entered] {
                            entered->release();
                            hold->tryAcquire(1, 5000);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (entered->available() == 0) return;
                        QkmMappingStopTestAccess::callSetKeyUnHook(mapper);
                        QkmMappingStopTestAccess::callSetKeyMapStatus(mapper, QKeyMapper::KEYMAP_CHECKING);
                        QkmMappingStopTestAccess::callCheckGlobalSwitchTimeout(mapper);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("status_while_pending"), int(mapper->m_KeyMapStatus));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("stop_pending_during_switch"),
                            QkmMappingStopTestAccess::ibInputStopPending(mapper));
                        hold->release();
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (QkmMappingStopTestAccess::ibInputStopPending(mapper)) return;
                        // Wait one more Worker roundtrip for any deferred setKeyHook to finish.
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4) {
                        if (!*workerFenceDone) return;
                        // Allow one extra queued tick in case scheduleGlobalSettingSwitchCheck() fired with timeout=0.
                        if (mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_CHECKING) return;
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 5;
                        return;
                    }
                    if (*stage == 5) {
                        if (!*workerFenceDone) return;
                        const int guiStatus = int(mapper->m_KeyMapStatus);
                        const int workerState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("status_after_drain"), guiStatus);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("worker_state_after_drain"), workerState);
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 6;
                        return;
                    }
                    if (*stage == 6) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        QJsonObject info = result->ibInputLifecycleEvidence;
                        const bool ok = faults->isEmpty()
                            && info.value(QStringLiteral("status_while_pending")).toInt() == int(QKeyMapper::KEYMAP_CHECKING)
                            && info.value(QStringLiteral("status_after_drain")).toInt() == int(QKeyMapper::KEYMAP_MAPPING_GLOBAL)
                            && info.value(QStringLiteral("worker_state_after_drain")).toInt() == HOOKPROC_STATE_STARTED
                            && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && button->isEnabled() && editor->isEnabled();
                        poll->stop();
                        finalize(ok, info);
                        return;
                    }
                } else if (mode == QStringLiteral("ibinput_duplicate_unhook_preserves_stop_action")) {
                    if (*stage == 1) {
                        QkmNativeOutputProbe::reset();
                        QkmMappingStopTestAccess::callSetKeyUnHook(mapper);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (client.stopActionAllowed(*gen1)) {
                            // Fire a duplicate unhook while stop-action sequence B⏱150»C is active.
                            QkmMappingStopTestAccess::callSetKeyUnHook(mapper);
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("stop_action_allowed_after_duplicate"),
                                client.stopActionAllowed(*gen1));
                            *stage = 3;
                            return;
                        }
                        if (!status.connected && !QkmMappingStopTestAccess::ibInputStopPending(mapper)) {
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("stop_action_never_observed"), true);
                            *stage = 3;
                        }
                        return;
                    }
                    if (*stage == 3) {
                        if (status.connected || client.busy() || QkmMappingStopTestAccess::ibInputStopPending(mapper)) return;
                        const auto probeCounts = QkmNativeOutputProbe::counts();
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("probe_counts"), probeCounts);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen1"), QString::number(*gen1));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("requested_gen"),
                            QString::number(client.requestedGeneration()));
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        QJsonObject info = result->ibInputLifecycleEvidence;
                        const auto probeCounts = info.value(QStringLiteral("probe_counts")).toObject();
                        const bool allowedAfterDup = info.value(QStringLiteral("stop_action_allowed_after_duplicate")).toBool();
                        const int ibInputs = probeCounts.value(QStringLiteral("IbSendInput")).toInt();
                        const int ibDestroys = probeCounts.value(QStringLiteral("IbSendDestroy")).toInt();
                        const bool ok = faults->isEmpty() && allowedAfterDup && ibInputs >= 4 && ibDestroys >= 1
                            && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && button->isEnabled() && editor->isEnabled();
                        poll->stop();
                        finalize(ok, info);
                        return;
                    }
                } else if (mode == QStringLiteral("ibinput_mixed_switch_releases_outputs")) {
                    if (*stage == 1) {
                        // Seed held-down SendInput 'X' and held-down IbInput 'Y' on Worker before direct switch.
                        *workerFenceDone = false;
                        const quint64 activeGen = *gen1;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone, activeGen] {
                            QkmNativeOutputProbe::reset();
                            QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("X"));
                            INPUT downY{};
                            downY.type = INPUT_KEYBOARD;
                            downY.ki.wVk = 'Y';
                            const bool ibDownOk = QkmIbInputClient::instance().sendEvent(downY, activeGen);
                            QMetaObject::invokeMethod(mapper, [workerFenceDone, ibDownOk] {
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("seed_ib_down_ok"), ibDownOk);
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("before_counts"),
                                    QkmNativeOutputProbe::counts());
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("before_sendinput_up_x"),
                                    QkmNativeOutputProbe::sendInputUpCount('X'));
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (!*workerFenceDone) return;
                        // Directly switch via setKeyHook() to QInputReceiver IbInput table (G2).
                        *source = makeQInputReceiverIbRows();
                        mapper->refreshKeyMappingDataTableByTabIndex(tab);
                        QkmMappingStopTestAccess::callSetKeyHook(mapper, nullptr);
                        QkmMappingStopTestAccess::callSetKeyMapStatus(mapper, QKeyMapper::KEYMAP_MAPPING_MATCHED);
                        *gen2 = client.requestedGeneration();
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (!*workerFenceDone) return;
                        if (mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING) return;
                        const auto afterCounts = QkmNativeOutputProbe::counts();
                        const int upX = QkmNativeOutputProbe::sendInputUpCount('X');
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("after_counts"), afterCounts);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("after_sendinput_up_x"), upX);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen1"), QString::number(*gen1));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen2"), QString::number(*gen2));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_gen_after"),
                            QString::number(qkmCurrentIbInputGeneration()));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("connected_after"), status.connected);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gui_status_after"), int(mapper->m_KeyMapStatus));
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) {
                            mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                            *stage = 4;
                            return;
                        }
                        QCoreApplication::processEvents();
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("stop_pending_final"),
                            QkmMappingStopTestAccess::ibInputStopPending(mapper));
                        poll->stop();
                        finalize(false, result->ibInputLifecycleEvidence);
                        return;
                    }
                    if (*stage == 4) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        QJsonObject info = result->ibInputLifecycleEvidence;
                        const auto afterCounts = info.value(QStringLiteral("after_counts")).toObject();
                        const bool ok = faults->isEmpty()
                            && info.value(QStringLiteral("seed_ib_down_ok")).toBool()
                            && info.value(QStringLiteral("before_sendinput_up_x")).toInt() == 0
                            && info.value(QStringLiteral("after_sendinput_up_x")).toInt() >= 1
                            && afterCounts.value(QStringLiteral("IbSendInput")).toInt() >= 2
                            && afterCounts.value(QStringLiteral("IbSendDestroy")).toInt() >= 1
                            && afterCounts.value(QStringLiteral("IbSendInit")).toInt() >= 1
                            && info.value(QStringLiteral("connected_after")).toBool()
                            && info.value(QStringLiteral("ib_gen_after")).toString() == QString::number(*gen2)
                            && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && button->isEnabled() && editor->isEnabled();
                        info.insert(QStringLiteral("stop_pending_final"),
                            QkmMappingStopTestAccess::ibInputStopPending(mapper));
                        poll->stop();
                        finalize(ok, info);
                        return;
                    }
                }
            });
        poll->start(20);
    }, Qt::QueuedConnection);
}

void installIbInputForegroundMatchTest(QKeyMapper_Worker *worker, const QString &mode)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [worker, mode] {
        auto *mapper = QKeyMapper::getInstance();
        auto *button = mapper->findChild<QToolButton *>(QStringLiteral("keymapButton"));
        auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        if (!button || !editor || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE
            || QkmMappingStopTestAccess::ibInputStopPending(mapper)
            || QkmIbInputClient::instance().busy()) {
            result->ibInputLifecycleEvidence.insert(QStringLiteral("precondition_failed"), true);
            finish(false);
            return;
        }
        auto *context = new QObject(mapper);
        const bool deferCase = mode == QStringLiteral("ibinput_defer_load_preserves_stop_action");
        auto *winA = new QWidget();
        winA->setWindowTitle(deferCase ? QStringLiteral("QkmIbTargetA") : QStringLiteral("QkmIbMixedWinA"));
        winA->resize(200, 120);
        auto *winB = new QWidget();
        winB->setWindowTitle(deferCase ? QStringLiteral("QkmIbTargetB") : QStringLiteral("QkmIbMixedWinB"));
        winB->resize(200, 120);
        auto *winNeutral = deferCase ? new QWidget() : nullptr;
        if (winNeutral) {
            winNeutral->setWindowTitle(QStringLiteral("QkmIbNeutral"));
            winNeutral->resize(200, 120);
        }
        const auto activateTarget = [](QWidget *target) -> bool {
            target->show();
            target->raise();
            target->activateWindow();
            const HWND hwnd = reinterpret_cast<HWND>(target->winId());
            SetForegroundWindow(hwnd);
            QCoreApplication::processEvents();
            qkmSetLifecycleTestForegroundHwnd(hwnd);
            return IsWindow(hwnd) && IsWindowVisible(hwnd);
        };

        const auto stage = QSharedPointer<int>::create(0);
        const auto gen1 = QSharedPointer<quint64>::create(0);
        const auto gen2 = QSharedPointer<quint64>::create(0);
        const auto faults = QSharedPointer<QStringList>::create();
        const auto hold = QSharedPointer<QSemaphore>::create();
        const auto entered = QSharedPointer<QSemaphore>::create();
        const auto workerFenceDone = QSharedPointer<bool>::create(false);
        const auto savedRealKeys = QSharedPointer<QStringList>::create(QKeyMapper_Worker::pressedRealKeysList);
        const auto savedPureRealKeys = QSharedPointer<QStringList>::create(QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput);
        const auto deadline = QSharedPointer<QElapsedTimer>::create();
        deadline->start();

        QObject::connect(worker, &QKeyMapper_Worker::ibInputFault_Signal, context,
            [faults](const QString &detail, quint64 generation) {
                faults->append(QStringLiteral("g%1:%2").arg(generation).arg(detail));
            }, Qt::QueuedConnection);

        const auto finalize = [context, winA, winB, winNeutral, faults, savedRealKeys, savedPureRealKeys](bool ok, QJsonObject info) {
            qkmSetLifecycleTestForegroundHwnd(NULL);
            QKeyMapper_Worker::pressedRealKeysList = *savedRealKeys;
            QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = *savedPureRealKeys;
            info.insert(QStringLiteral("faults"), QJsonArray::fromStringList(*faults));
            info.insert(QStringLiteral("passed"), ok);
            result->ibInputLifecycleEvidence = info;
            if (winNeutral) { winNeutral->close(); winNeutral->deleteLater(); }
            winB->close(); winB->deleteLater();
            winA->close(); winA->deleteLater();
            context->deleteLater();
            finish(ok);
        };

        const bool fgA = activateTarget(winA);
        result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_winA"), fgA);
        clearPopupMessageWidget();
        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
        QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);

        auto *poll = new QTimer(context);
        QObject::connect(poll, &QTimer::timeout, context,
            [worker, mapper, button, editor, mode, deferCase, winA, winB, winNeutral, activateTarget, stage, gen1, gen2, faults, hold, entered, workerFenceDone, deadline, poll, finalize] {
                auto &client = QkmIbInputClient::instance();
                const auto status = client.statusSnapshot();
                if (deadline->elapsed() > 12000) {
                    hold->release(2);
                    poll->stop();
                    QJsonObject info = result->ibInputLifecycleEvidence;
                    info.insert(QStringLiteral("timeout_stage"), *stage);
                    info.insert(QStringLiteral("gui_status"), int(mapper->m_KeyMapStatus));
                    info.insert(QStringLiteral("loaded_group"), QkmMappingStopTestAccess::loadedGroup(mapper));
                    info.insert(QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper));
                    info.insert(QStringLiteral("connected"), status.connected);
                    info.insert(QStringLiteral("ib_gen"), QString::number(qkmCurrentIbInputGeneration()));
                    info.insert(QStringLiteral("worker_state"), QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire());
                    info.insert(QStringLiteral("event_trace"), QJsonArray::fromStringList(QkmNativeOutputProbe::eventTrace()));
                    finalize(false, info);
                    return;
                }

                const QString expectedGroupA = deferCase ? QStringLiteral("QkmIbProfileA") : QStringLiteral("QkmIbMixedA");
                const QString expectedGroupB = deferCase ? QStringLiteral("QkmIbProfileB") : QStringLiteral("QkmIbMixedB");

                if (*stage == 0) {
                    if (status.connected && qkmCurrentIbInputGeneration() != 0
                        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STARTED
                        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_MAPPING_MATCHED
                        && QkmMappingStopTestAccess::loadedGroup(mapper) == expectedGroupA) {
                        *gen1 = qkmCurrentIbInputGeneration();
                        *stage = 1;
                    }
                    return;
                }

                if (deferCase) {
                    if (*stage == 1) {
                        // Lock Worker while focus leaves A and immediately lands on B.
                        QMetaObject::invokeMethod(worker, [hold, entered] {
                            QkmNativeOutputProbe::reset();
                            entered->release();
                            hold->tryAcquire(1, 5000);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (entered->available() == 0) return;
                        const bool fgNeutral = activateTarget(winNeutral);
                        QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);
                        const bool pendingAfterLeave = QkmMappingStopTestAccess::ibInputStopPending(mapper);
                        const bool fgB = activateTarget(winB);
                        QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);
                        const QString groupWhilePending = QkmMappingStopTestAccess::loadedGroup(mapper);
                        const QString stopKeyWhilePending = (QKeyMapper::KeyMappingDataList && QKeyMapper::KeyMappingDataList->size() > 1)
                            ? QKeyMapper::KeyMappingDataList->at(1).Mapping_Keys.join(QStringLiteral(","))
                            : QString();
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_neutral"), fgNeutral);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_winB"), fgB);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("pending_after_leave"), pendingAfterLeave);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("status_while_pending"), int(mapper->m_KeyMapStatus));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("loaded_group_while_pending"), groupWhilePending);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("stop_key_while_pending"), stopKeyWhilePending);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("match_deferred_while_pending"),
                            QkmMappingStopTestAccess::ibInputMatchDeferred(mapper));
                        hold->release();
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (QkmMappingStopTestAccess::loadedGroup(mapper) != expectedGroupB
                            || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_MAPPING_MATCHED
                            || !status.connected
                            || qkmCurrentIbInputGeneration() <= *gen1
                            || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STARTED) {
                            return;
                        }
                        *gen2 = qkmCurrentIbInputGeneration();
                        const QStringList traceBeforeStopB = QkmNativeOutputProbe::eventTrace();
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen1"), QString::number(*gen1));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen2"), QString::number(*gen2));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_down_k_before_stop_b"),
                            QkmNativeOutputProbe::ibInputDownCount('K'));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_up_k_before_stop_b"),
                            QkmNativeOutputProbe::ibInputUpCount('K'));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_down_l_before_stop_b"),
                            QkmNativeOutputProbe::ibInputDownCount('L'));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_up_l_before_stop_b"),
                            QkmNativeOutputProbe::ibInputUpCount('L'));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("trace_before_stop_b"),
                            QJsonArray::fromStringList(traceBeforeStopB));
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        QJsonObject info = result->ibInputLifecycleEvidence;
                        info.insert(QStringLiteral("ib_down_l_after_stop_b"), QkmNativeOutputProbe::ibInputDownCount('L'));
                        info.insert(QStringLiteral("trace_final"), QJsonArray::fromStringList(QkmNativeOutputProbe::eventTrace()));
                        const QJsonArray traceArr = info.value(QStringLiteral("trace_before_stop_b")).toArray();
                        QStringList trace;
                        for (const auto &v : traceArr) trace.append(v.toString());
                        const int idxDownK = trace.indexOf(QStringLiteral("IbInput:DOWN:K"));
                        const int idxUpK = trace.indexOf(QStringLiteral("IbInput:UP:K"));
                        const int idxDestroy = trace.indexOf(QStringLiteral("IbDestroy"));
                        const int idxInit = trace.indexOf(QStringLiteral("IbInit"));
                        const bool orderOk = idxDownK >= 0 && idxUpK > idxDownK && idxDestroy > idxUpK && idxInit > idxDestroy;
                        info.insert(QStringLiteral("order_ok"), orderOk);
                        const bool ok = faults->isEmpty()
                            && info.value(QStringLiteral("foreground_winA")).toBool()
                            && info.value(QStringLiteral("foreground_neutral")).toBool()
                            && info.value(QStringLiteral("foreground_winB")).toBool()
                            && info.value(QStringLiteral("pending_after_leave")).toBool()
                            && info.value(QStringLiteral("status_while_pending")).toInt() == int(QKeyMapper::KEYMAP_CHECKING)
                            && info.value(QStringLiteral("loaded_group_while_pending")).toString() == expectedGroupA
                            && info.value(QStringLiteral("stop_key_while_pending")).toString() == QStringLiteral("K")
                            && info.value(QStringLiteral("match_deferred_while_pending")).toBool()
                            && info.value(QStringLiteral("ib_down_k_before_stop_b")).toInt() == 1
                            && info.value(QStringLiteral("ib_up_k_before_stop_b")).toInt() == 1
                            && info.value(QStringLiteral("ib_down_l_before_stop_b")).toInt() == 0
                            && info.value(QStringLiteral("ib_up_l_before_stop_b")).toInt() == 0
                            && info.value(QStringLiteral("ib_down_l_after_stop_b")).toInt() == 1
                            && orderOk
                            && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && button->isEnabled() && editor->isEnabled();
                        poll->stop();
                        finalize(ok, info);
                        return;
                    }
                } else {
                    if (*stage == 1) {
                        // Seed Profile A held state: Q->X (SendInput), W->Y (IbInput), and real keys Q + T held.
                        *workerFenceDone = false;
                        const quint64 activeGen = *gen1;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone, activeGen] {
                            QkmNativeOutputProbe::reset();
                            const bool hasQController = SendInputTask::s_SendInputTaskControllerMap.contains(QStringLiteral("Q"));
                            {
                                QMutexLocker locker(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                                QKeyMapper_Worker::pressedMappingKeysMap.insert(QStringLiteral("Q"), QStringList{QStringLiteral("X")});
                            }
                            QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("X"));
                            QKeyMapper_Worker::pressedRealKeysList = QStringList{QStringLiteral("Q"), QStringLiteral("T")};
                            QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QStringList{QStringLiteral("Q"), QStringLiteral("T")};
                            INPUT downY{};
                            downY.type = INPUT_KEYBOARD;
                            downY.ki.wVk = 'Y';
                            const bool ibDownY = QkmIbInputClient::instance().sendEvent(downY, activeGen);
                            QMetaObject::invokeMethod(mapper, [workerFenceDone, hasQController, ibDownY] {
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("has_q_controller"), hasQController);
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("seed_ib_down_y"), ibDownY);
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 2;
                        return;
                    }
                    if (*stage == 2) {
                        if (!*workerFenceDone) return;
                        // Trigger real foreground switch from QkmIbMixedA (Q->X, W->Y) to QkmIbMixedB (Q->T, W->Z).
                        const bool fgB = activateTarget(winB);
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_winB"), fgB);
                        QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);
                        *gen2 = client.requestedGeneration();
                        *workerFenceDone = false;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                            QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 3;
                        return;
                    }
                    if (*stage == 3) {
                        if (!*workerFenceDone) return;
                        if (mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING) return;
                        // Exercise Profile B's IbInput key 'Z' under G2 to confirm clean new-generation ownership.
                        *workerFenceDone = false;
                        const quint64 nextGen = *gen2;
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone, nextGen] {
                            INPUT downZ{};
                            downZ.type = INPUT_KEYBOARD;
                            downZ.ki.wVk = 'Z';
                            const bool ibDownZ = QkmIbInputClient::instance().sendEvent(downZ, nextGen);
                            QMetaObject::invokeMethod(mapper, [workerFenceDone, ibDownZ] {
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("send_ib_down_z"), ibDownZ);
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("trace_after_switch"),
                                    QJsonArray::fromStringList(QkmNativeOutputProbe::eventTrace()));
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_up_x"),
                                    QkmNativeOutputProbe::sendInputUpCount('X'));
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_down_t"),
                                    QkmNativeOutputProbe::sendInputDownCount('T'));
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_down_q"),
                                    QkmNativeOutputProbe::sendInputDownCount('Q'));
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_up_y"),
                                    QkmNativeOutputProbe::ibInputUpCount('Y'));
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_down_z"),
                                    QkmNativeOutputProbe::ibInputDownCount('Z'));
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                        *stage = 4;
                        return;
                    }
                    if (*stage == 4) {
                        if (!*workerFenceDone) return;
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("loaded_group_after_switch"),
                            QkmMappingStopTestAccess::loadedGroup(mapper));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen1"), QString::number(*gen1));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("gen2"), QString::number(*gen2));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_gen_after_switch"),
                            QString::number(qkmCurrentIbInputGeneration()));
                        result->ibInputLifecycleEvidence.insert(QStringLiteral("connected_after_switch"), status.connected);
                        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                        *stage = 5;
                        return;
                    }
                    if (*stage == 5) {
                        if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                        QCoreApplication::processEvents();
                        QJsonObject info = result->ibInputLifecycleEvidence;
                        info.insert(QStringLiteral("ib_up_z_after_stop"), QkmNativeOutputProbe::ibInputUpCount('Z'));
                        const QJsonArray traceArr = info.value(QStringLiteral("trace_after_switch")).toArray();
                        QStringList trace;
                        for (const auto &v : traceArr) trace.append(v.toString());
                        const int idxUpX = trace.indexOf(QStringLiteral("SendInput:UP:X"));
                        const int idxUpY = trace.indexOf(QStringLiteral("IbInput:UP:Y"));
                        const int idxDestroy = trace.indexOf(QStringLiteral("IbDestroy"));
                        const int idxInit = trace.indexOf(QStringLiteral("IbInit"));
                        const int idxDownZ = trace.indexOf(QStringLiteral("IbInput:DOWN:Z"));
                        const bool orderOk = idxUpX >= 0 && idxUpY >= 0 && idxDestroy > idxUpX && idxDestroy > idxUpY
                            && idxInit > idxDestroy && idxDownZ > idxInit;
                        info.insert(QStringLiteral("order_ok"), orderOk);
                        const bool ok = faults->isEmpty()
                            && info.value(QStringLiteral("foreground_winA")).toBool()
                            && info.value(QStringLiteral("foreground_winB")).toBool()
                            && info.value(QStringLiteral("has_q_controller")).toBool()
                            && info.value(QStringLiteral("seed_ib_down_y")).toBool()
                            && info.value(QStringLiteral("send_ib_down_z")).toBool()
                            && info.value(QStringLiteral("loaded_group_after_switch")).toString() == expectedGroupB
                            && info.value(QStringLiteral("connected_after_switch")).toBool()
                            && info.value(QStringLiteral("ib_gen_after_switch")).toString() == QString::number(*gen2)
                            && info.value(QStringLiteral("sendinput_up_x")).toInt() == 1
                            && info.value(QStringLiteral("sendinput_down_t")).toInt() == 0
                            && info.value(QStringLiteral("sendinput_down_q")).toInt() == 0
                            && info.value(QStringLiteral("ib_up_y")).toInt() == 1
                            && info.value(QStringLiteral("ib_down_z")).toInt() == 1
                            && info.value(QStringLiteral("ib_up_z_after_stop")).toInt() == 1
                            && orderOk
                            && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                            && !client.busy() && button->isEnabled() && editor->isEnabled();
                        poll->stop();
                        finalize(ok, info);
                        return;
                    }
                }
            });
        poll->start(20);
    }, Qt::QueuedConnection);
}

namespace {
struct AbcCleanupBarrierState {
    QSemaphore entered;
    QSemaphore release;
};
AbcCleanupBarrierState &abcCleanupBarrierState()
{
    static AbcCleanupBarrierState state;
    return state;
}
void abcDirectSwitchCleanupBarrierCallback()
{
    auto &state = abcCleanupBarrierState();
    state.entered.release();
    state.release.tryAcquire(1, 5000);
}
}

void installIbInputAbcSwitchTest(QKeyMapper_Worker *worker)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [worker] {
        auto *mapper = QKeyMapper::getInstance();
        auto *button = mapper->findChild<QToolButton *>(QStringLiteral("keymapButton"));
        auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        if (!button || !editor || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE
            || QkmMappingStopTestAccess::ibInputStopPending(mapper)
            || QkmIbInputClient::instance().busy()) {
            result->ibInputLifecycleEvidence.insert(QStringLiteral("precondition_failed"), true);
            finish(false);
            return;
        }
        auto &barrier = abcCleanupBarrierState();
        while (barrier.entered.tryAcquire()) {}
        while (barrier.release.tryAcquire()) {}
        auto *context = new QObject(mapper);
        auto *winA = new QWidget();
        winA->setWindowTitle(QStringLiteral("QkmIbAbcWinA"));
        winA->resize(200, 120);
        auto *winB = new QWidget();
        winB->setWindowTitle(QStringLiteral("QkmIbAbcWinB"));
        winB->resize(200, 120);
        auto *winC = new QWidget();
        winC->setWindowTitle(QStringLiteral("QkmIbAbcWinC"));
        winC->resize(200, 120);
        const auto activateTarget = [](QWidget *target) -> bool {
            target->show();
            target->raise();
            target->activateWindow();
            const HWND hwnd = reinterpret_cast<HWND>(target->winId());
            SetForegroundWindow(hwnd);
            QCoreApplication::processEvents();
            qkmSetLifecycleTestForegroundHwnd(hwnd);
            return IsWindow(hwnd) && IsWindowVisible(hwnd);
        };

        const auto stage = QSharedPointer<int>::create(0);
        const auto gen1 = QSharedPointer<quint64>::create(0);
        const auto gen2 = QSharedPointer<quint64>::create(0);
        const auto gen3 = QSharedPointer<quint64>::create(0);
        const auto faults = QSharedPointer<QStringList>::create();
        const auto burstStopEKeys = QSharedPointer<QStringList>::create();
        const auto workerFenceDone = QSharedPointer<bool>::create(false);
        const auto savedRealKeys = QSharedPointer<QStringList>::create(QKeyMapper_Worker::pressedRealKeysList);
        const auto savedPureRealKeys = QSharedPointer<QStringList>::create(QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput);
        const auto deadline = QSharedPointer<QElapsedTimer>::create();
        deadline->start();

        QObject::connect(worker, &QKeyMapper_Worker::ibInputFault_Signal, context,
            [faults](const QString &detail, quint64 generation) {
                faults->append(QStringLiteral("g%1:%2").arg(generation).arg(detail));
            }, Qt::QueuedConnection);
        QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, context,
            [burstStopEKeys](int, const QStringList &inputKeys, int direction, const QString &original, int sendmode, int, QList<MAP_KEYDATA> *) {
                if (original == QStringLiteral("E") && direction == KEY_UP
                    && sendmode == SENDMODE_BURSTKEY_STOP_ON_HOOKRESTART) {
                    burstStopEKeys->append(inputKeys.join(QStringLiteral(",")));
                }
            }, Qt::DirectConnection);

        const auto finalize = [context, winA, winB, winC, faults, savedRealKeys, savedPureRealKeys](bool ok, QJsonObject info) {
            qkmSetDirectSwitchCleanupBarrierHook(nullptr);
            abcCleanupBarrierState().release.release(2);
            qkmSetLifecycleTestForegroundHwnd(NULL);
            QKeyMapper_Worker::pressedRealKeysList = *savedRealKeys;
            QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = *savedPureRealKeys;
            info.insert(QStringLiteral("faults"), QJsonArray::fromStringList(*faults));
            info.insert(QStringLiteral("passed"), ok);
            result->ibInputLifecycleEvidence = info;
            winC->close(); winC->deleteLater();
            winB->close(); winB->deleteLater();
            winA->close(); winA->deleteLater();
            context->deleteLater();
            finish(ok);
        };

        const bool fgA = activateTarget(winA);
        result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_winA"), fgA);
        clearPopupMessageWidget();
        mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
        QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);

        auto *poll = new QTimer(context);
        QObject::connect(poll, &QTimer::timeout, context,
            [worker, mapper, button, editor, winB, winC, activateTarget, stage, gen1, gen2, gen3, faults, burstStopEKeys, workerFenceDone, deadline, poll, finalize] {
                auto &client = QkmIbInputClient::instance();
                const auto status = client.statusSnapshot();
                if (deadline->elapsed() > 12000) {
                    qkmSetDirectSwitchCleanupBarrierHook(nullptr);
                    abcCleanupBarrierState().release.release(2);
                    poll->stop();
                    QJsonObject info = result->ibInputLifecycleEvidence;
                    info.insert(QStringLiteral("timeout_stage"), *stage);
                    info.insert(QStringLiteral("gui_status"), int(mapper->m_KeyMapStatus));
                    info.insert(QStringLiteral("loaded_group"), QkmMappingStopTestAccess::loadedGroup(mapper));
                    info.insert(QStringLiteral("stop_pending"), QkmMappingStopTestAccess::ibInputStopPending(mapper));
                    info.insert(QStringLiteral("connected"), status.connected);
                    info.insert(QStringLiteral("ib_gen"), QString::number(qkmCurrentIbInputGeneration()));
                    info.insert(QStringLiteral("worker_state"), QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire());
                    info.insert(QStringLiteral("event_trace"), QJsonArray::fromStringList(QkmNativeOutputProbe::eventTrace()));
                    finalize(false, info);
                    return;
                }

                if (*stage == 0) {
                    if (status.connected && qkmCurrentIbInputGeneration() != 0
                        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STARTED
                        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_MAPPING_MATCHED
                        && QkmMappingStopTestAccess::loadedGroup(mapper) == QStringLiteral("QkmIbAbcA")) {
                        *gen1 = qkmCurrentIbInputGeneration();
                        *stage = 1;
                    }
                    return;
                }

                if (*stage == 1) {
                    // Seed A's active outputs: burst E->M (SendInput), normal Q->X (SendInput), W->Y (IbInput),
                    // plus real physical keys Q, U (C's Q target, unblocked in B), and N (C's E target).
                    *workerFenceDone = false;
                    const quint64 activeGen = *gen1;
                    QMetaObject::invokeMethod(worker, [worker, mapper, workerFenceDone, activeGen] {
                        const bool hasQController = SendInputTask::s_SendInputTaskControllerMap.contains(QStringLiteral("Q"));
                        const bool hasEController = SendInputTask::s_SendInputTaskControllerMap.contains(QStringLiteral("E"));
                        const int burstRow = QKeyMapper::findOriKeyInKeyMappingDataList(
                            QStringLiteral("E"), &QKeyMapper::s_ActiveKeyMappingDataList);
                        bool burstStarted = false;
                        if (burstRow >= 0 && QKeyMapper::s_ActiveKeyMappingDataList.at(burstRow).Burst) {
                            worker->startBurstKeyTimer(QStringLiteral("E"), burstRow, &QKeyMapper::s_ActiveKeyMappingDataList);
                            burstStarted = QKeyMapper_Worker::s_BurstKeyTimerMap.contains(QStringLiteral("E"));
                        }
                        // Yield once on Worker so queued sendInputKeys_Signal for burst DOWN 'M' dispatches before reset().
                        QMetaObject::invokeMethod(worker, [mapper, workerFenceDone, activeGen, hasQController, hasEController, burstStarted] {
                            if (hasEController) {
                                SendInputTask::s_SendInputTaskControllerMap[QStringLiteral("E")].task_threadpool->waitForDone(2000);
                            }
                            QkmNativeOutputProbe::reset();
                            {
                                QMutexLocker locker(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                                QKeyMapper_Worker::pressedMappingKeysMap.insert(QStringLiteral("Q"), QStringList{QStringLiteral("X")});
                            }
                            QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("X"));
                            QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("M"));
                            QKeyMapper_Worker::pressedRealKeysList = QStringList{QStringLiteral("Q"), QStringLiteral("U"), QStringLiteral("N")};
                            QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QStringList{QStringLiteral("Q"), QStringLiteral("U"), QStringLiteral("N")};
                            INPUT downY{};
                            downY.type = INPUT_KEYBOARD;
                            downY.ki.wVk = 'Y';
                            const bool ibDownY = QkmIbInputClient::instance().sendEvent(downY, activeGen);
                            QMetaObject::invokeMethod(mapper, [workerFenceDone, hasQController, hasEController, burstStarted, ibDownY] {
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("has_q_controller"), hasQController);
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("has_e_controller"), hasEController);
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("burst_started_e"), burstStarted);
                                result->ibInputLifecycleEvidence.insert(QStringLiteral("seed_ib_down_y"), ibDownY);
                                *workerFenceDone = true;
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                    }, Qt::QueuedConnection);
                    *stage = 2;
                    return;
                }

                if (*stage == 2) {
                    if (!*workerFenceDone) return;
                    // Arm barrier right after G2 snapshots A & B and right before burst/normal cleanup reads rows.
                    qkmSetDirectSwitchCleanupBarrierHook(&abcDirectSwitchCleanupBarrierCallback);
                    const bool fgB = activateTarget(winB);
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_winB"), fgB);
                    QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);
                    *gen2 = client.requestedGeneration();
                    *stage = 3;
                    return;
                }

                if (*stage == 3) {
                    if (!abcCleanupBarrierState().entered.tryAcquire()) return;
                    // While Worker G2 is paused before cleanup, foreground jumps to C and rebinds KeyMappingDataList to C.
                    const bool fgC = activateTarget(winC);
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("foreground_winC"), fgC);
                    QkmMappingStopTestAccess::callMatchForegroundWindow(mapper);
                    *gen3 = client.requestedGeneration();
                    const QString groupAtBarrier = QkmMappingStopTestAccess::loadedGroup(mapper);
                    const QString row0MapAtBarrier = (QKeyMapper::KeyMappingDataList && !QKeyMapper::KeyMappingDataList->isEmpty())
                        ? QKeyMapper::KeyMappingDataList->at(0).Mapping_Keys.join(QStringLiteral(","))
                        : QString();
                    const QString row2MapAtBarrier = (QKeyMapper::KeyMappingDataList && QKeyMapper::KeyMappingDataList->size() > 2)
                        ? QKeyMapper::KeyMappingDataList->at(2).Mapping_Keys.join(QStringLiteral(","))
                        : QString();
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("loaded_group_at_barrier"), groupAtBarrier);
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("row0_mapping_at_barrier"), row0MapAtBarrier);
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("row2_mapping_at_barrier"), row2MapAtBarrier);
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("keymapping_list_rebound_to_c_at_barrier"),
                        groupAtBarrier == QStringLiteral("QkmIbAbcC")
                        && row0MapAtBarrier == QStringLiteral("U")
                        && row2MapAtBarrier == QStringLiteral("N"));
                    abcCleanupBarrierState().release.release();
                    *workerFenceDone = false;
                    QMetaObject::invokeMethod(worker, [mapper, workerFenceDone] {
                        QMetaObject::invokeMethod(mapper, [workerFenceDone] {
                            *workerFenceDone = true;
                        }, Qt::QueuedConnection);
                    }, Qt::QueuedConnection);
                    *stage = 4;
                    return;
                }

                if (*stage == 4) {
                    if (!*workerFenceDone) return;
                    if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_MAPPING_MATCHED
                        || !status.connected
                        || qkmCurrentIbInputGeneration() != *gen3
                        || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STARTED) {
                        return;
                    }
                    // Exercise C's IbInput key 'V' under G3 and snapshot full ordered output trace.
                    *workerFenceDone = false;
                    const quint64 targetGen = *gen3;
                    QMetaObject::invokeMethod(worker, [mapper, workerFenceDone, targetGen] {
                        INPUT downV{};
                        downV.type = INPUT_KEYBOARD;
                        downV.ki.wVk = 'V';
                        const bool ibDownV = QkmIbInputClient::instance().sendEvent(downV, targetGen);
                        QMetaObject::invokeMethod(mapper, [workerFenceDone, ibDownV] {
                            const auto counts = QkmNativeOutputProbe::counts();
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("send_ib_down_v"), ibDownV);
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_init_count"),
                                counts.value(QStringLiteral("IbSendInit")).toInt());
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("trace_after_switch"),
                                QJsonArray::fromStringList(QkmNativeOutputProbe::eventTrace()));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_up_x"),
                                QkmNativeOutputProbe::sendInputUpCount('X'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_up_m"),
                                QkmNativeOutputProbe::sendInputUpCount('M'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_up_n"),
                                QkmNativeOutputProbe::sendInputUpCount('N'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_down_n"),
                                QkmNativeOutputProbe::sendInputDownCount('N'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_down_u"),
                                QkmNativeOutputProbe::sendInputDownCount('U'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_up_u"),
                                QkmNativeOutputProbe::sendInputUpCount('U'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_down_t"),
                                QkmNativeOutputProbe::sendInputDownCount('T'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("sendinput_down_q"),
                                QkmNativeOutputProbe::sendInputDownCount('Q'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_up_y"),
                                QkmNativeOutputProbe::ibInputUpCount('Y'));
                            result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_down_v"),
                                QkmNativeOutputProbe::ibInputDownCount('V'));
                            *workerFenceDone = true;
                        }, Qt::QueuedConnection);
                    }, Qt::QueuedConnection);
                    *stage = 5;
                    return;
                }

                if (*stage == 5) {
                    if (!*workerFenceDone) return;
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("loaded_group_after_switch"),
                        QkmMappingStopTestAccess::loadedGroup(mapper));
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("gen1"), QString::number(*gen1));
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("gen2"), QString::number(*gen2));
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("gen3"), QString::number(*gen3));
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("ib_gen_after_switch"),
                        QString::number(qkmCurrentIbInputGeneration()));
                    result->ibInputLifecycleEvidence.insert(QStringLiteral("connected_after_switch"), status.connected);
                    mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                    *stage = 6;
                    return;
                }

                if (*stage == 6) {
                    if (mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE) return;
                    QCoreApplication::processEvents();
                    QJsonObject info = result->ibInputLifecycleEvidence;
                    info.insert(QStringLiteral("burst_stop_e_keys"), QJsonArray::fromStringList(*burstStopEKeys));
                    info.insert(QStringLiteral("ib_up_v_after_stop"), QkmNativeOutputProbe::ibInputUpCount('V'));
                    const QJsonArray traceArr = info.value(QStringLiteral("trace_after_switch")).toArray();
                    QStringList trace;
                    for (const auto &v : traceArr) trace.append(v.toString());
                    const int idxUpX = trace.indexOf(QStringLiteral("SendInput:UP:X"));
                    const int idxUpM = trace.indexOf(QStringLiteral("SendInput:UP:M"));
                    const int idxUpY = trace.indexOf(QStringLiteral("IbInput:UP:Y"));
                    const int idxDestroy = trace.indexOf(QStringLiteral("IbDestroy"));
                    const int idxInit = trace.indexOf(QStringLiteral("IbInit"));
                    const int idxDownV = trace.indexOf(QStringLiteral("IbInput:DOWN:V"));
                    const bool orderOk = idxUpX >= 0 && idxUpM >= 0 && idxUpY >= 0
                        && idxDestroy > idxUpX && idxDestroy > idxUpM && idxDestroy > idxUpY
                        && idxInit > idxDestroy && idxDownV > idxInit;
                    info.insert(QStringLiteral("order_ok"), orderOk);
                    const bool ok = faults->isEmpty()
                        && info.value(QStringLiteral("foreground_winA")).toBool()
                        && info.value(QStringLiteral("foreground_winB")).toBool()
                        && info.value(QStringLiteral("foreground_winC")).toBool()
                        && info.value(QStringLiteral("has_q_controller")).toBool()
                        && info.value(QStringLiteral("has_e_controller")).toBool()
                        && info.value(QStringLiteral("burst_started_e")).toBool()
                        && *burstStopEKeys == QStringList{QStringLiteral("M")}
                        && info.value(QStringLiteral("seed_ib_down_y")).toBool()
                        && info.value(QStringLiteral("keymapping_list_rebound_to_c_at_barrier")).toBool()
                        && info.value(QStringLiteral("send_ib_down_v")).toBool()
                        && info.value(QStringLiteral("loaded_group_after_switch")).toString() == QStringLiteral("QkmIbAbcC")
                        && info.value(QStringLiteral("connected_after_switch")).toBool()
                        && info.value(QStringLiteral("ib_gen_after_switch")).toString() == QString::number(*gen3)
                        && info.value(QStringLiteral("ib_init_count")).toInt() == 1
                        && info.value(QStringLiteral("sendinput_up_x")).toInt() == 1
                        && info.value(QStringLiteral("sendinput_up_m")).toInt() == 1
                        && info.value(QStringLiteral("sendinput_up_n")).toInt() == 0
                        && info.value(QStringLiteral("sendinput_down_n")).toInt() == 0
                        && info.value(QStringLiteral("sendinput_down_u")).toInt() == 0
                        && info.value(QStringLiteral("sendinput_up_u")).toInt() == 0
                        && info.value(QStringLiteral("sendinput_down_t")).toInt() == 0
                        && info.value(QStringLiteral("sendinput_down_q")).toInt() == 0
                        && info.value(QStringLiteral("ib_up_y")).toInt() == 1
                        && info.value(QStringLiteral("ib_down_v")).toInt() == 1
                        && info.value(QStringLiteral("ib_up_v_after_stop")).toInt() == 1
                        && orderOk
                        && !QkmMappingStopTestAccess::ibInputStopPending(mapper)
                        && !client.busy() && button->isEnabled() && editor->isEnabled();
                    poll->stop();
                    finalize(ok, info);
                    return;
                }
            });
        poll->start(20);
    }, Qt::QueuedConnection);
}
#endif

void installGuiStopTest(QKeyMapper_Worker *worker, const QString &mode, int cycle = 1)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [worker, mode, cycle] {
        auto *mapper = QKeyMapper::getInstance();
        auto *button = mapper->findChild<QToolButton *>(QStringLiteral("keymapButton"));
        auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        const bool restore = mode == QStringLiteral("gui_stop_restore") || mode == QStringLiteral("gui_stop_restore_timeout");
        const bool expectTimeout = mode == QStringLiteral("gui_stop_timeout")
            || ((mode == QStringLiteral("gui_stop_after_timeout") || mode == QStringLiteral("gui_stop_restore_timeout")) && cycle == 1);
        const quint64 loadGeneration = QkmMappingStopTestAccess::loadGeneration(mapper);
        const int tab = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
        if (!button || !editor || !button->isEnabled() || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE
            || tab < 0 || tab >= QKeyMapper::s_KeyMappingTabInfoList.size()
            || QKeyMapper::isCommonMappingTabIndex(tab)
            || (restore && (!QKeyMapper::checkGlobalSettingAutoStart()
                || QkmMappingStopTestAccess::loadedGroup(mapper) != QLatin1String(GROUPNAME_GLOBALSETTING)))) { finish(false); return; }
        if (auto *timer = mapper->findChild<QTimer *>(QStringLiteral("mappingStopDeadline"))) { timer->setInterval(30000); }
        auto *source = QKeyMapper::s_KeyMappingTabInfoList.at(tab).KeyMappingData;
        const auto backup = QSharedPointer<QList<MAP_KEYDATA>>::create(*source);
        MAP_KEYDATA row;
        row.Original_Key = SENDON_MAPPINGSTOP_STR;
        row.Mapping_Keys = QStringList{QStringLiteral("QkmProbeNoOp⏱250")};
        // Product startup expects the same derived fields and table rows as a loaded mapping.
        row.MappingKeys_KeyUp = row.Mapping_Keys;
        row.Pure_OriginalKeys = QStringList{row.Original_Key};
        row.Pure_MappingKeys = QStringList{QStringLiteral("QkmProbeNoOp")};
        row.Pure_MappingKeys_KeyUp = row.Pure_MappingKeys;
        *source = QList<MAP_KEYDATA>{row};
        mapper->refreshKeyMappingDataTableByTabIndex(tab);
        auto *table = QKeyMapper::s_KeyMappingTabInfoList.at(tab).KeyMappingDataTable;
        if (!table || !table->item(0, LOCK_COLUMN)) { *source = *backup; finish(false); return; }
        const QPointer<QTableWidget> sourceTable = table;
        auto *context = new QObject(mapper);
        const auto hold = QSharedPointer<QSemaphore>::create();
        const auto entered = QSharedPointer<QSemaphore>::create();
        const auto stage = QSharedPointer<int>::create(0);
        const auto deadline = QSharedPointer<QElapsedTimer>::create();
        deadline->start();
        QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, context,
            [](int, const QStringList &, int direction, const QString &original, int, int, QList<MAP_KEYDATA> *) {
                if (original != SENDON_MAPPINGSTOP_STR) { return; }
                if (direction == KEY_DOWN) { result->guiStopDowns.fetchAndAddRelease(1); }
                else { result->guiStopUps.fetchAndAddRelease(1); }
            }, Qt::DirectConnection);
        QObject::connect(worker, &QKeyMapper_Worker::setKeyUnHook_Signal, context,
            [] { ++result->guiStopUnhooks; }, Qt::DirectConnection);
        QObject::connect(mapper, &QKeyMapper::mappingCleanupTimedOut_Signal, context,
            [mapper, button, editor, hold, cycle, restore, loadGeneration](quint64 operation) {
                ++result->guiStopTimeouts;
                result->guiStopTrace.append(QStringLiteral("%1:timeout").arg(operation));
                result->guiStopBlockedAtTimeout = mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING
                    && !QkmMappingStopTestAccess::windowGeometryAllowed(mapper)
                    && QkmMappingStopTestAccess::idleBusyMessage(mapper, QStringLiteral("fallback")).contains(QStringLiteral("stopping"))
                    && QKeyMapper_Worker::s_MappingInputClosed.loadAcquire()
                    && !button->isEnabled() && !editor->isEnabled() && result->guiStopUnhooks == cycle - 1
                    && result->guiStopCompletions == cycle - 1
                    && (!restore || (QkmMappingStopTestAccess::returnCaptured(mapper)
                        && QkmMappingStopTestAccess::loadGeneration(mapper) == loadGeneration));
                result->passed = result->passed && result->guiStopBlockedAtTimeout;
                QTimer::singleShot(20, mapper, [hold] { hold->release(); });
            });
        QObject::connect(mapper, &QKeyMapper::mappingCleanupCompleted_Signal, context,
            [worker, mapper, button, editor, context, source, backup, mode, cycle, restore, expectTimeout, loadGeneration]
            (quint64 operation, bool timedOut) {
                ++result->guiStopCompletions;
                result->guiStopTrace.append(QStringLiteral("%1:completed:%2").arg(operation).arg(timedOut));
                result->passed = result->passed && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
                    && QkmMappingStopTestAccess::windowGeometryAllowed(mapper)
                    && QkmMappingStopTestAccess::idleBusyMessage(mapper, QStringLiteral("fallback")) == QStringLiteral("fallback")
                    && !QKeyMapper_Worker::s_MappingInputClosed.loadAcquire() && button->isEnabled() && editor->isEnabled()
                    && result->guiStopUnhooks == cycle && result->guiStopDowns.loadAcquire() == cycle
                    && result->guiStopUps.loadAcquire() == cycle && result->guiStopCompletions == cycle
                    && result->guiStopBlockedBeforeUnhook && result->guiStopAdmissionRejected
                    && result->guiStopTimeouts == ((expectTimeout || mode == QStringLiteral("gui_stop_after_timeout")) ? 1 : 0)
                    && timedOut == expectTimeout && operation > result->guiStopLastOperation
                    && (cycle == 1 || result->guiStopStaleIgnored)
                    && SendInputWorkItem::outstanding() == 0 && InputProducerWorkItem::outstanding() == 0
                    && SendInputTask::poolsFinished() && result->guiStopTurns > 1;
                result->guiStopLastOperation = operation;
                result->guiStopLastFence = QkmMappingStopTestAccess::fenceGeneration(mapper);
                if (restore) {
                    const int restoredTab = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
                    result->guiStopReturnLoaded = QkmMappingStopTestAccess::loadAccepted(mapper)
                        && QkmMappingStopTestAccess::loadedGroup(mapper) == QStringLiteral("McpReturn")
                        && QkmMappingStopTestAccess::loadGeneration(mapper) > loadGeneration
                        && editor->text() == QStringLiteral("McpReturn") && QKeyMapper::KeyMappingDataList->isEmpty()
                        && restoredTab >= 0 && restoredTab < QKeyMapper::s_KeyMappingTabInfoList.size()
                        && QKeyMapper::s_KeyMappingTabInfoList.at(restoredTab).TabName == QStringLiteral("ReturnTab");
                    result->passed = result->passed && result->guiStopReturnCaptured && result->guiStopReturnLoaded
                        && result->guiStopBusySourceChecks > 0;
                }
                else {
                    *source = *backup;
                    QKeyMapper::restoreKeyMappingDataListPointer();
                }
                context->deleteLater();
                if (result->passed && cycle == 1
                    && (mode == QStringLiteral("gui_stop_repeat") || mode == QStringLiteral("gui_stop_after_timeout"))) {
                    QTimer::singleShot(0, mapper, [worker, mode] { installGuiStopTest(worker, mode, 2); });
                }
                else { finish(result->passed); }
            });
        // Use widget mouse events for the normal GUI entry, without injecting system input.
        clickMappingButton(button);
        auto *poll = new QTimer(context);
        QObject::connect(poll, &QTimer::timeout, context,
            [worker, mapper, button, editor, context, hold, entered, stage, source, sourceTable, backup, mode, cycle, restore, expectTimeout, loadGeneration, deadline] {
                ++result->guiStopTurns;
                if (deadline->elapsed() > 5000) { hold->release(); finish(false); return; }
                if (restore && *stage == 2 && SendInputWorkItem::outstanding() > 0) {
                    ++result->guiStopBusySourceChecks;
                    result->passed = result->passed && QkmMappingStopTestAccess::loadGeneration(mapper) == loadGeneration
                        && QkmMappingStopTestAccess::loadedGroup(mapper) == QLatin1String(GROUPNAME_GLOBALSETTING)
                        && sourceTable && sourceTable->rowCount() > 0;
                }
                if (*stage == 0) {
                    if (QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STARTED) { return; }
                    *stage = 1;
                    result->guiStopTrace.append(QStringLiteral("started:%1").arg(cycle));
                    QMetaObject::invokeMethod(QKeyMapper_Hook_Proc::getInstance(), [hold, entered] {
                        const InputProducerWorkItem inputWork;
                        entered->release();
                        hold->acquire();
                    }, Qt::QueuedConnection);
                    return;
                }
                if (*stage != 1 || entered->available() == 0) { return; }
                *stage = 2;
                result->guiStopTrace.append(QStringLiteral("stopping:%1").arg(cycle));
                if (restore) { QkmMappingStopTestAccess::armReturn(mapper); }
                clickMappingButton(button);
                result->guiStopBlockedBeforeUnhook = mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING
                    && QKeyMapper_Worker::s_MappingInputClosed.loadAcquire()
                    && !button->isEnabled() && !editor->isEnabled() && result->guiStopUnhooks == cycle - 1;
                if (restore) {
                    result->guiStopReturnCaptured = QkmMappingStopTestAccess::returnCaptured(mapper)
                        && QkmMappingStopTestAccess::loadGeneration(mapper) == loadGeneration;
                }
                // A queued repeat request must neither restart mapping nor duplicate stop actions.
                mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
                result->guiStopAdmissionRejected = !worker->queueVButtonKey(QStringLiteral("VButton1"), true);
                if (cycle > 1) {
                    QkmMappingStopTestAccess::deliverOldTail(mapper, result->guiStopLastOperation, result->guiStopLastFence);
                    emit worker->sendInputDrainObserved_Signal(result->guiStopLastFence, QStringLiteral("drained"));
                    result->guiStopStaleIgnored = mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING
                        && QKeyMapper_Worker::s_MappingInputClosed.loadAcquire() && !button->isEnabled()
                        && result->guiStopCompletions == cycle - 1 && result->guiStopUnhooks == cycle - 1;
                }
                if (mode == QStringLiteral("gui_stop_exit")) {
                    result->passed = result->passed && result->guiStopBlockedBeforeUnhook
                        && result->guiStopAdmissionRejected && result->guiStopCompletions == 0;
                    *source = *backup;
                    // The pending operation has not submitted Worker stop or borrowed the synthetic row.
                    hold->release();
                    finish(result->passed);
                }
                else if (expectTimeout) {
                    auto *timer = mapper->findChild<QTimer *>(QStringLiteral("mappingStopDeadline"));
                    if (!timer) { hold->release(); finish(false); return; }
                    timer->start(30);
                }
                else { QTimer::singleShot(50, context, [hold] { hold->release(); }); }
            });
        poll->start(5);
    }, Qt::QueuedConnection);
}

void installRuntimeRevisionTest(QKeyMapper_Worker *worker)
{
    auto &access = QKeyMapper_Worker::s_SourceReadAccess;
    const auto record = [&access] { result->sourceRevisionTrace.append(QString::number(access.runtimeRevision())); };
    result->passed = !access.runtimeObserved() && access.runtimeRevision() == 0;
    record();
    const QString original = QStringLiteral("QkmRuntimeRevision");
    const QStringList keys{QStringLiteral("QkmProbeNoOp")};
    for (int i = 0; i < 2; ++i) {
        auto *task = new SendInputTask(-1, keys, KEY_DOWN, original, SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL);
        record();
        delete task;
    }
    worker->sendInputKeys(-1, keys, KEY_DOWN, original, SENDMODE_NORMAL, SendInputTask::s_GlobalSendInputTaskController);
    record();
    worker->sendInputKeys(-1, keys, KEY_UP, original, SENDMODE_NORMAL, SendInputTask::s_GlobalSendInputTaskController);
    record();
    QString queuedOriginal = QStringLiteral("QkmQueuedRevision");
    QStringList queuedKeys = keys;
    worker->emit_sendInputKeysSignal_Wrapper(-1, queuedKeys, KEY_DOWN, queuedOriginal, SENDMODE_NORMAL);
    record();
    worker->emit_sendInputKeysSignal_Wrapper(-1, queuedKeys, KEY_UP, queuedOriginal, SENDMODE_NORMAL);
    record();
    result->workAtSubmission = SendInputWorkItem::outstanding();
    QMetaObject::invokeMethod(worker, [] {
        for (const auto &controller : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
            controller.task_threadpool->waitForDone();
        }
        result->sourceRevisionTrace.append(QString::number(QKeyMapper_Worker::s_SourceReadAccess.runtimeRevision()));
        for (int i = 1; i < result->sourceRevisionTrace.size(); ++i) {
            result->passed = result->passed && result->sourceRevisionTrace.at(i).toULongLong()
                > result->sourceRevisionTrace.at(i - 1).toULongLong();
        }
        SendInputTask::clearSendInputTaskControllerMap();
        finish(result->passed && result->sourceRevisionTrace.size() == 8 && result->workAtSubmission == 2
            && SendInputWorkItem::outstanding() == 0 && InputProducerWorkItem::outstanding() == 0
            && QKeyMapper_Worker::pressedMappingKeysMap.isEmpty());
    }, Qt::QueuedConnection);
}

void installBurstTimerCleanupTest(QKeyMapper_Worker *worker, const QString &mode)
{
    if (!QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty() || !QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
        || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STOPPED) { finish(false); return; }
    auto *previousData = QKeyMapper::KeyMappingDataList;
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto *otherData = new QList<MAP_KEYDATA>;
    const QString original = QStringLiteral("VButton1");
    const QStringList keys{QStringLiteral("QkmProbeNoOp")};
    auto &row = data->first();
    row.Original_Key = original;
    row.Mapping_Keys = keys;
    row.Pure_OriginalKeys = QStringList{original};
    row.BurstPressTime = 10000;
    row.BurstReleaseTime = 10000;
    QKeyMapper::KeyMappingDataList = data;
    worker->startBurstKeyTimer(original, 0, data);
    QPointer<QTimer> cycleTimer = QKeyMapper_Worker::s_BurstKeyTimerMap.value(original);
    QPointer<QTimer> pressTimer = QKeyMapper_Worker::s_BurstKeyPressTimerMap.value(original);
    result->passed = cycleTimer && pressTimer && cycleTimer->isActive() && pressTimer->isActive();
    if (mode == QStringLiteral("burst_timer_missing_source")) { QKeyMapper::KeyMappingDataList = otherData; }
    if (mode == QStringLiteral("burst_timer_removed_source")) { data->clear(); }
    result->burstSourceContainsKeyAtCleanup = QKeyMapper::findOriKeyInKeyMappingDataList(original) >= 0;
    worker->setWorkerKeyUnHook();
    result->burstCycleTimerDestroyed = cycleTimer.isNull();
    result->burstPressTimerDestroyed = pressTimer.isNull();
    result->passed = result->passed && result->burstCycleTimerDestroyed && result->burstPressTimerDestroyed
        && QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty() && QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty();
    // Reclaim a failing baseline's orphan before any timeout can touch the synthetic source.
    if (cycleTimer) { cycleTimer->stop(); delete cycleTimer.data(); }
    if (pressTimer) { pressTimer->stop(); delete pressTimer.data(); }
    QMetaObject::invokeMethod(worker, [worker, previousData, data, otherData, original, keys] {
        SendInputTask::clearSendInputTaskControllerMap();
        worker->sendInputKeys(-1, keys, KEY_UP, original, SENDMODE_FORCE_STOP,
            SendInputTask::s_GlobalSendInputTaskController);
        QKeyMapper::KeyMappingDataList = previousData;
        delete data;
        delete otherData;
        finish(result->passed && SendInputWorkItem::outstanding() == 0
            && QKeyMapper_Worker::pressedMappingKeysMap.isEmpty());
    }, Qt::QueuedConnection);
}

#ifdef QKM_IBINPUT_OUTPUT_PROBE
void installBurstStopEpochReleaseTest(QKeyMapper_Worker *worker)
{
    using namespace QKeyMapperConstants;
    if (!QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty() || !QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
        || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STOPPED) {
        finish(false);
        return;
    }

    auto *previousData = QKeyMapper::KeyMappingDataList;
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto &row = data->first();
    row.Original_Key = QStringLiteral("W");
    row.Mapping_Keys = QStringList{QStringLiteral("B")};
    row.MappingKeys_KeyUp = row.Mapping_Keys;
    row.Pure_OriginalKeys = QStringList{QStringLiteral("W")};
    row.Pure_MappingKeys = QStringList{QStringLiteral("B")};
    row.Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("B")};
    row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
    row.Burst = true;
    row.BurstPressTime = 10000;
    row.BurstReleaseTime = 10000;

    QKeyMapper::KeyMappingDataList = data;
    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
    const quint64 epoch1 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
    QkmNativeOutputProbe::reset();

    // Start burst W->B in epoch1; B stays held down inside its 10s press window.
    QKeyMapper_Worker::startBurstKeyTimer(QStringLiteral("W"), 0, data, epoch1);

    // Step 2: wait for B's KEY_DOWN to be actually received by native output probe, then stop mapping.
    QMetaObject::invokeMethod(worker, [worker, previousData, data, epoch1] {
        {
            QList<QThreadPool *> pools;
            {
                QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                    if (ctrl.task_threadpool != Q_NULLPTR) {
                        pools.append(ctrl.task_threadpool);
                    }
                }
            }
            for (QThreadPool *pool : pools) {
                pool->waitForDone(3000);
            }
        }

        const bool downObserved = (QkmNativeOutputProbe::sendInputDownCount('B') == 1
            && QkmNativeOutputProbe::sendInputUpCount('B') == 0);
        bool rowTrackedBeforeStop = false;
        {
            QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
            rowTrackedBeforeStop = QKeyMapper_Worker::pressedMappingKeysMap.contains(QStringLiteral("W"));
        }
        const bool timersActiveBeforeStop = QKeyMapper_Worker::s_BurstKeyTimerMap.contains(QStringLiteral("W"))
            && QKeyMapper_Worker::s_BurstKeyPressTimerMap.contains(QStringLiteral("W"));

        // Keep real physical W pressed so resendRealKeyCodeOnStop() also executes on stop.
        QKeyMapper_Worker::pressedRealKeysList = QStringList{QStringLiteral("W")};
        QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QStringList{QStringLiteral("W")};

        // Trigger the real production stop path while B is still held down.
        worker->setWorkerKeyUnHook();
        const quint64 epoch2 = QKeyMapper_Worker::currentKey2MouseSessionEpoch();
        const bool timersClearedOnStop = QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty()
            && QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
            && (epoch2 > epoch1);

        // Step 3: drain the queued SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED task carrying epoch1.
        QMetaObject::invokeMethod(worker, [worker, previousData, data, epoch1, downObserved, rowTrackedBeforeStop, timersActiveBeforeStop, timersClearedOnStop] {
            {
                QList<QThreadPool *> pools;
                {
                    QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                    for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                        if (ctrl.task_threadpool != Q_NULLPTR) {
                            pools.append(ctrl.task_threadpool);
                        }
                    }
                }
                for (QThreadPool *pool : pools) {
                    pool->waitForDone(3000);
                }
            }

            // Step 4: drain allMappingKeysReleased_Signal() and verify stale epoch1 events cannot leak to a new session.
            QMetaObject::invokeMethod(worker, [worker, previousData, data, epoch1, downObserved, rowTrackedBeforeStop, timersActiveBeforeStop, timersClearedOnStop] {
                const bool pairedUpSent = (QkmNativeOutputProbe::sendInputUpCount('B') == 1);
                const int downWAtStep4 = QkmNativeOutputProbe::sendInputDownCount('W');
                const bool realKeyRestored = (downWAtStep4 >= 1);
                const QStringList traceAtStep4 = QkmNativeOutputProbe::eventTrace();
                bool bookkeepingCleared = false;
                {
                    QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                    bookkeepingCleared = QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
                }

                // Start a fresh session (epoch3) with row 0 = W->C and replay stale epoch1 KEY_DOWN and KEY_UP.
                (*data)[0].Mapping_Keys = QStringList{QStringLiteral("C")};
                (*data)[0].MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
                (*data)[0].Pure_MappingKeys = QStringList{QStringLiteral("C")};
                (*data)[0].Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
                QKeyMapper::KeyMappingDataList = data;
                QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
                const quint64 epoch3 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
                QStringList staleKeys{QStringLiteral("C")};
                QString staleOri = QStringLiteral("W");
                worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_DOWN, staleOri,
                    SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data, {}, epoch1);
                worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_UP, staleOri,
                    SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED, SENDVIRTUALKEY_STATE_BURST_STOP, data, {}, epoch1);
                emit worker->sendInputKeys_Signal(0, staleKeys, KEY_UP, staleOri,
                    SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED, SENDVIRTUALKEY_STATE_BURST_STOP, data,
                    qkmCurrentIbInputGeneration(), QSharedPointer<SendInputWorkItem>::create(QSharedPointer<KeySequenceContext>(), epoch1));

                QMetaObject::invokeMethod(worker, [previousData, data, epoch1, epoch3, downObserved, rowTrackedBeforeStop, timersActiveBeforeStop, timersClearedOnStop, pairedUpSent, realKeyRestored, downWAtStep4, traceAtStep4, bookkeepingCleared] {
                    {
                        QList<QThreadPool *> pools;
                        {
                            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                            for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                                if (ctrl.task_threadpool != Q_NULLPTR) {
                                    pools.append(ctrl.task_threadpool);
                                }
                            }
                        }
                        for (QThreadPool *pool : pools) {
                            pool->waitForDone(3000);
                        }
                    }

                    const int downB = QkmNativeOutputProbe::sendInputDownCount('B');
                    const int upB = QkmNativeOutputProbe::sendInputUpCount('B');
                    const int downW = QkmNativeOutputProbe::sendInputDownCount('W');
                    const int downC = QkmNativeOutputProbe::sendInputDownCount('C');
                    const int upC = QkmNativeOutputProbe::sendInputUpCount('C');
                    const quint64 outstandingWork = SendInputWorkItem::outstanding();
                    const QStringList traceAtStep5 = QkmNativeOutputProbe::eventTrace();
                    const bool noNewSessionLeak = (epoch3 > epoch1)
                        && (downB == 1)
                        && (upB == 1)
                        && (downW == downWAtStep4)
                        && (downC == 0)
                        && (upC == 0);

                    QKeyMapper_Worker::pressedRealKeysList.clear();
                    QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.clear();
                    SendInputTask::clearSendInputTaskControllerMap();
                    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
                    QKeyMapper::KeyMappingDataList = previousData;
                    delete data;
                    QkmNativeOutputProbe::reset();

                    const bool ok = downObserved && rowTrackedBeforeStop && timersActiveBeforeStop
                        && timersClearedOnStop && pairedUpSent && realKeyRestored
                        && bookkeepingCleared && noNewSessionLeak
                        && outstandingWork == 0;
                    result->ibInputLifecycleEvidence = QJsonObject{
                        {QStringLiteral("downObserved"), downObserved},
                        {QStringLiteral("rowTrackedBeforeStop"), rowTrackedBeforeStop},
                        {QStringLiteral("timersActiveBeforeStop"), timersActiveBeforeStop},
                        {QStringLiteral("timersClearedOnStop"), timersClearedOnStop},
                        {QStringLiteral("pairedUpSent"), pairedUpSent},
                        {QStringLiteral("realKeyRestored"), realKeyRestored},
                        {QStringLiteral("downWAtStep4"), downWAtStep4},
                        {QStringLiteral("bookkeepingCleared"), bookkeepingCleared},
                        {QStringLiteral("noNewSessionLeak"), noNewSessionLeak},
                        {QStringLiteral("downB"), downB},
                        {QStringLiteral("upB"), upB},
                        {QStringLiteral("downW"), downW},
                        {QStringLiteral("downC"), downC},
                        {QStringLiteral("upC"), upC},
                        {QStringLiteral("traceAtStep4"), QJsonArray::fromStringList(traceAtStep4)},
                        {QStringLiteral("traceAtStep5"), QJsonArray::fromStringList(traceAtStep5)},
                        {QStringLiteral("outstandingWork"), QString::number(outstandingWork)},
                    };
                    result->passed = ok;
                    finish(ok);
                }, Qt::QueuedConnection);
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void installBurstStopReleaseIntervalTest(QKeyMapper_Worker *worker)
{
    using namespace QKeyMapperConstants;
    if (!QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty() || !QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
        || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STOPPED) {
        finish(false);
        return;
    }

    auto *previousData = QKeyMapper::KeyMappingDataList;
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto &row = data->first();
    row.Original_Key = QStringLiteral("W");
    row.Mapping_Keys = QStringList{QStringLiteral("B")};
    row.MappingKeys_KeyUp = row.Mapping_Keys;
    row.Pure_OriginalKeys = QStringList{QStringLiteral("W")};
    row.Pure_MappingKeys = QStringList{QStringLiteral("B")};
    row.Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("B")};
    row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
    row.PassThrough = false;
    row.Burst = true;
    row.BurstPressTime = 60;
    row.BurstReleaseTime = 10000;

    QKeyMapper::KeyMappingDataList = data;
    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
    const quint64 epoch1 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
    QKeyMapper_Worker::clearPressedVirtualKeysList();
    QkmNativeOutputProbe::reset();

    // Hold physical W throughout the burst press + release interval.
    QKeyMapper_Worker::pressedRealKeysList = QStringList{QStringLiteral("W")};
    QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QStringList{QStringLiteral("W")};
    QKeyMapper_Worker::startBurstKeyTimer(QStringLiteral("W"), 0, data, epoch1);

    auto *pollTimer = new QTimer(worker);
    QObject::connect(pollTimer, &QTimer::timeout, worker,
        [worker, pollTimer, previousData, data, epoch1, attempts = 0, virtualKeySeeded = false, virtualKeyCleared = false]() mutable {
            ++attempts;
            const bool bDownSeen = (QkmNativeOutputProbe::sendInputDownCount('B') == 1);
            if (bDownSeen && !virtualKeySeeded) {
                // Mirror LowLevelKeyboardProc tracking the injected VIRTUAL_KEY_SEND KEY_DOWN so
                // onBurstKeyPressTimeOut's SendInput KEY_UP (SENDVIRTUALKEY_STATE_BURST_TIMEOUT) executes.
                QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("B"));
                virtualKeySeeded = true;
            }
            const bool bUpSeen = (QkmNativeOutputProbe::sendInputUpCount('B') == 1);
            if (bUpSeen && !virtualKeyCleared) {
                // Mirror LowLevelKeyboardProc releasing B from pressedVirtualKeysList on injected KEY_UP.
                QKeyMapper_Worker::removePressedVirtualKey(QStringLiteral("B"));
                virtualKeyCleared = true;
            }
            bool mappingMapEmpty = false;
            {
                QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                mappingMapEmpty = QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
            }
            const bool pressTimerCleared = !QKeyMapper_Worker::s_BurstKeyPressTimerMap.contains(QStringLiteral("W"));
            const bool cycleTimerActive = QKeyMapper_Worker::s_BurstKeyTimerMap.contains(QStringLiteral("W"));

            if (!(bDownSeen && bUpSeen && mappingMapEmpty && pressTimerCleared && cycleTimerActive)) {
                if (attempts < 400) {
                    return;
                }
            }
            pollTimer->stop();
            pollTimer->deleteLater();

            const bool releaseIntervalObserved = bDownSeen && bUpSeen && mappingMapEmpty
                && pressTimerCleared && cycleTimerActive;

            // MSO-01-R1: stop mapping during the release interval (after B already lifted, while W is held).
            worker->setWorkerKeyUnHook();
            const quint64 epoch2 = QKeyMapper_Worker::currentKey2MouseSessionEpoch();
            const bool timersClearedOnStop = QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty()
                && QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
                && (epoch2 > epoch1);

            QMetaObject::invokeMethod(worker, [worker, previousData, data, epoch1, releaseIntervalObserved, timersClearedOnStop] {
                {
                    QList<QThreadPool *> pools;
                    {
                        QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                        for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                            if (ctrl.task_threadpool != Q_NULLPTR) {
                                pools.append(ctrl.task_threadpool);
                            }
                        }
                    }
                    for (QThreadPool *pool : pools) {
                        pool->waitForDone(3000);
                    }
                }

                const int downBAfterStop = QkmNativeOutputProbe::sendInputDownCount('B');
                const int upBAfterStop = QkmNativeOutputProbe::sendInputUpCount('B');
                const int downWAfterStop = QkmNativeOutputProbe::sendInputDownCount('W');
                const bool realKeyRestoredOnReleaseIntervalStop = (downWAfterStop == 1);
                const bool noSpuriousExtraBUp = (downBAfterStop == 1 && upBAfterStop == 1);
                const QStringList traceAfterStop = QkmNativeOutputProbe::eventTrace();

                // Start a fresh session (epoch3) with row 0 = W->C and replay stale epoch1 events.
                (*data)[0].Mapping_Keys = QStringList{QStringLiteral("C")};
                (*data)[0].MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
                (*data)[0].Pure_MappingKeys = QStringList{QStringLiteral("C")};
                (*data)[0].Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
                QKeyMapper::KeyMappingDataList = data;
                QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
                const quint64 epoch3 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
                QStringList staleKeys{QStringLiteral("C")};
                QString staleOri = QStringLiteral("W");
                worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_DOWN, staleOri,
                    SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data, {}, epoch1);
                worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_UP, staleOri,
                    SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED, SENDVIRTUALKEY_STATE_BURST_STOP, data, {}, epoch1);
                emit worker->sendInputKeys_Signal(0, staleKeys, KEY_UP, staleOri,
                    SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED, SENDVIRTUALKEY_STATE_BURST_STOP, data,
                    qkmCurrentIbInputGeneration(), QSharedPointer<SendInputWorkItem>::create(QSharedPointer<KeySequenceContext>(), epoch1));

                QMetaObject::invokeMethod(worker, [previousData, data, epoch1, epoch3, releaseIntervalObserved, timersClearedOnStop,
                    realKeyRestoredOnReleaseIntervalStop, noSpuriousExtraBUp, downWAfterStop, traceAfterStop] {
                    {
                        QList<QThreadPool *> pools;
                        {
                            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                            for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                                if (ctrl.task_threadpool != Q_NULLPTR) {
                                    pools.append(ctrl.task_threadpool);
                                }
                            }
                        }
                        for (QThreadPool *pool : pools) {
                            pool->waitForDone(3000);
                        }
                    }

                    const int downBFinal = QkmNativeOutputProbe::sendInputDownCount('B');
                    const int upBFinal = QkmNativeOutputProbe::sendInputUpCount('B');
                    const int downWFinal = QkmNativeOutputProbe::sendInputDownCount('W');
                    const int downCFinal = QkmNativeOutputProbe::sendInputDownCount('C');
                    const int upCFinal = QkmNativeOutputProbe::sendInputUpCount('C');
                    const quint64 outstandingWork = SendInputWorkItem::outstanding();
                    const bool noNewSessionLeak = (epoch3 > epoch1)
                        && (downBFinal == 1)
                        && (upBFinal == 1)
                        && (downWFinal == downWAfterStop)
                        && (downCFinal == 0)
                        && (upCFinal == 0);
                    bool bookkeepingCleared = false;
                    {
                        QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                        bookkeepingCleared = QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
                    }

                    QKeyMapper_Worker::pressedRealKeysList.clear();
                    QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.clear();
                    QKeyMapper_Worker::clearPressedVirtualKeysList();
                    SendInputTask::clearSendInputTaskControllerMap();
                    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
                    QKeyMapper::KeyMappingDataList = previousData;
                    delete data;
                    QkmNativeOutputProbe::reset();

                    const bool ok = releaseIntervalObserved && timersClearedOnStop
                        && realKeyRestoredOnReleaseIntervalStop && noSpuriousExtraBUp
                        && bookkeepingCleared && noNewSessionLeak && outstandingWork == 0;
                    result->ibInputLifecycleEvidence = QJsonObject{
                        {QStringLiteral("releaseIntervalObserved"), releaseIntervalObserved},
                        {QStringLiteral("timersClearedOnStop"), timersClearedOnStop},
                        {QStringLiteral("realKeyRestoredOnReleaseIntervalStop"), realKeyRestoredOnReleaseIntervalStop},
                        {QStringLiteral("noSpuriousExtraBUp"), noSpuriousExtraBUp},
                        {QStringLiteral("bookkeepingCleared"), bookkeepingCleared},
                        {QStringLiteral("noNewSessionLeak"), noNewSessionLeak},
                        {QStringLiteral("downBFinal"), downBFinal},
                        {QStringLiteral("upBFinal"), upBFinal},
                        {QStringLiteral("downWFinal"), downWFinal},
                        {QStringLiteral("downCFinal"), downCFinal},
                        {QStringLiteral("upCFinal"), upCFinal},
                        {QStringLiteral("traceAfterStop"), QJsonArray::fromStringList(traceAfterStop)},
                        {QStringLiteral("outstandingWork"), QString::number(outstandingWork)},
                    };
                    result->passed = ok;
                    finish(ok);
                }, Qt::QueuedConnection);
            }, Qt::QueuedConnection);
        });
    pollTimer->start(5);
}

void installBurstStopMultiInputAliasTest(QKeyMapper_Worker *worker)
{
    using namespace QKeyMapperConstants;
    if (!QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty() || !QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
        || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STOPPED) {
        finish(false);
        return;
    }

    auto waitAllPools = []() {
        QList<QThreadPool *> pools;
        {
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                if (ctrl.task_threadpool != Q_NULLPTR) {
                    pools.append(ctrl.task_threadpool);
                }
            }
        }
        for (QThreadPool *pool : pools) {
            pool->waitForDone(3000);
        }
    };

    const QString aliasBurstKey = QStringLiteral("W@1");
    auto *previousData = QKeyMapper::KeyMappingDataList;
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto &row = data->first();
    row.Original_Key = QStringLiteral("W");
    row.Mapping_Keys = QStringList{QStringLiteral("B")};
    row.MappingKeys_KeyUp = row.Mapping_Keys;
    row.Pure_OriginalKeys = QStringList{QStringLiteral("W")};
    row.Pure_MappingKeys = QStringList{QStringLiteral("B")};
    row.Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("B")};
    row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
    row.PassThrough = false;
    row.Burst = true;
    row.BurstPressTime = 10000;
    row.BurstReleaseTime = 10000;

    QKeyMapper::KeyMappingDataList = data;
    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
    const quint64 epoch1 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
    QKeyMapper_Worker::clearPressedVirtualKeysList();
    QkmNativeOutputProbe::reset();

    // Phase 1 (MSO-01-R2): Multi-keyboard timer key "W@1" resolves to universal row "W" -> "B".
    // Global stop during press phase MUST emit paired B UP, restore held physical W, and clear W bookkeeping.
    QKeyMapper_Worker::pressedRealKeysList = QStringList{aliasBurstKey};
    QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QStringList{QStringLiteral("W")};
    QKeyMapper_Worker::startBurstKeyTimer(aliasBurstKey, 0, data, epoch1);

    QMetaObject::invokeMethod(worker, [worker, waitAllPools, previousData, data, aliasBurstKey, epoch1] {
        waitAllPools();

        const bool phase1DownObserved = (QkmNativeOutputProbe::sendInputDownCount('B') == 1
            && QkmNativeOutputProbe::sendInputUpCount('B') == 0);
        bool phase1RowTrackedAsCanonicalW = false;
        {
            QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
            phase1RowTrackedAsCanonicalW = QKeyMapper_Worker::pressedMappingKeysMap.contains(QStringLiteral("W"))
                && !QKeyMapper_Worker::pressedMappingKeysMap.contains(aliasBurstKey);
        }
        const bool phase1AliasTimersActive = QKeyMapper_Worker::s_BurstKeyTimerMap.contains(aliasBurstKey)
            && QKeyMapper_Worker::s_BurstKeyPressTimerMap.contains(aliasBurstKey);

        worker->setWorkerKeyUnHook();
        const quint64 epoch2 = QKeyMapper_Worker::currentKey2MouseSessionEpoch();
        const bool phase1TimersClearedOnStop = QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty()
            && QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
            && (epoch2 > epoch1);

        QMetaObject::invokeMethod(worker, [worker, waitAllPools, previousData, data, aliasBurstKey, epoch1,
            phase1DownObserved, phase1RowTrackedAsCanonicalW, phase1AliasTimersActive, phase1TimersClearedOnStop] {
            waitAllPools();

            QMetaObject::invokeMethod(worker, [worker, waitAllPools, previousData, data, aliasBurstKey, epoch1,
                phase1DownObserved, phase1RowTrackedAsCanonicalW, phase1AliasTimersActive, phase1TimersClearedOnStop] {
                const int p1DownB = QkmNativeOutputProbe::sendInputDownCount('B');
                const int p1UpB = QkmNativeOutputProbe::sendInputUpCount('B');
                const int p1DownW = QkmNativeOutputProbe::sendInputDownCount('W');
                bool p1BookkeepingCleared = false;
                {
                    QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                    p1BookkeepingCleared = QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
                }
                const bool phase1Passed = phase1DownObserved && phase1RowTrackedAsCanonicalW
                    && phase1AliasTimersActive && phase1TimersClearedOnStop
                    && (p1DownB == 1) && (p1UpB == 1) && (p1DownW >= 1)
                    && p1BookkeepingCleared && (SendInputWorkItem::outstanding() == 0);

                // Phase 2: Same multi-keyboard alias "W@1" -> row "W" -> "B" stopped during release interval.
                // Must restore held physical W synchronously without extra B UP.
                (*data)[0].BurstPressTime = 60;
                (*data)[0].BurstReleaseTime = 10000;
                QKeyMapper::KeyMappingDataList = data;
                QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
                const quint64 epoch3 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
                QKeyMapper_Worker::clearPressedVirtualKeysList();
                QkmNativeOutputProbe::reset();
                QKeyMapper_Worker::pressedRealKeysList = QStringList{aliasBurstKey};
                QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QStringList{QStringLiteral("W")};
                QKeyMapper_Worker::startBurstKeyTimer(aliasBurstKey, 0, data, epoch3);

                auto *pollTimer = new QTimer(worker);
                QObject::connect(pollTimer, &QTimer::timeout, worker,
                    [worker, pollTimer, waitAllPools, previousData, data, aliasBurstKey, epoch1, epoch3,
                     phase1Passed, p1DownB, p1UpB, p1DownW, p1BookkeepingCleared,
                     attempts = 0, virtualKeySeeded = false, virtualKeyCleared = false]() mutable {
                        ++attempts;
                        const bool bDownSeen = (QkmNativeOutputProbe::sendInputDownCount('B') == 1);
                        if (bDownSeen && !virtualKeySeeded) {
                            QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("B"));
                            virtualKeySeeded = true;
                        }
                        const bool bUpSeen = (QkmNativeOutputProbe::sendInputUpCount('B') == 1);
                        if (bUpSeen && !virtualKeyCleared) {
                            QKeyMapper_Worker::removePressedVirtualKey(QStringLiteral("B"));
                            virtualKeyCleared = true;
                        }
                        bool mappingMapEmpty = false;
                        {
                            QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                            mappingMapEmpty = QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
                        }
                        const bool pressTimerCleared = !QKeyMapper_Worker::s_BurstKeyPressTimerMap.contains(aliasBurstKey);
                        const bool cycleTimerActive = QKeyMapper_Worker::s_BurstKeyTimerMap.contains(aliasBurstKey);
                        if (!(bDownSeen && bUpSeen && mappingMapEmpty && pressTimerCleared && cycleTimerActive)) {
                            if (attempts < 400) {
                                return;
                            }
                        }
                        pollTimer->stop();
                        pollTimer->deleteLater();

                        const bool phase2ReleaseIntervalObserved = bDownSeen && bUpSeen && mappingMapEmpty
                            && pressTimerCleared && cycleTimerActive;

                        worker->setWorkerKeyUnHook();
                        const quint64 epoch4 = QKeyMapper_Worker::currentKey2MouseSessionEpoch();
                        const bool phase2TimersCleared = QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty()
                            && QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty()
                            && (epoch4 > epoch3);

                        QMetaObject::invokeMethod(worker, [worker, waitAllPools, previousData, data, aliasBurstKey, epoch1, epoch3,
                            phase1Passed, p1DownB, p1UpB, p1DownW, p1BookkeepingCleared,
                            phase2ReleaseIntervalObserved, phase2TimersCleared] {
                            waitAllPools();

                            const int p2DownB = QkmNativeOutputProbe::sendInputDownCount('B');
                            const int p2UpB = QkmNativeOutputProbe::sendInputUpCount('B');
                            const int p2DownW = QkmNativeOutputProbe::sendInputDownCount('W');
                            const bool phase2Passed = phase2ReleaseIntervalObserved && phase2TimersCleared
                                && (p2DownB == 1) && (p2UpB == 1) && (p2DownW == 1);

                            // Phase 3: New session (epoch5) with row 0 = W->C; replay stale W@1 / W work from epoch1/epoch3.
                            (*data)[0].Mapping_Keys = QStringList{QStringLiteral("C")};
                            (*data)[0].MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
                            (*data)[0].Pure_MappingKeys = QStringList{QStringLiteral("C")};
                            (*data)[0].Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
                            QKeyMapper::KeyMappingDataList = data;
                            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
                            const quint64 epoch5 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);

                            QKeyMapper_Worker::stopBurstKeyTimer(aliasBurstKey, 0, data, epoch1);
                            QStringList staleKeys{QStringLiteral("C")};
                            QString staleOri = QStringLiteral("W");
                            worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_DOWN, staleOri,
                                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data, {}, epoch3);
                            worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_UP, staleOri,
                                SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED, SENDVIRTUALKEY_STATE_BURST_STOP, data, {}, epoch3);
                            emit worker->sendInputKeys_Signal(0, staleKeys, KEY_UP, staleOri,
                                SENDMODE_BURSTKEY_STOP_ON_HOOKSTOPPED, SENDVIRTUALKEY_STATE_BURST_STOP, data,
                                qkmCurrentIbInputGeneration(),
                                QSharedPointer<SendInputWorkItem>::create(QSharedPointer<KeySequenceContext>(), epoch3));

                            QMetaObject::invokeMethod(worker, [waitAllPools, previousData, data, epoch3, epoch5,
                                phase1Passed, p1DownB, p1UpB, p1DownW, p1BookkeepingCleared,
                                phase2Passed, p2DownB, p2UpB, p2DownW] {
                                waitAllPools();

                                const int finalDownB = QkmNativeOutputProbe::sendInputDownCount('B');
                                const int finalUpB = QkmNativeOutputProbe::sendInputUpCount('B');
                                const int finalDownW = QkmNativeOutputProbe::sendInputDownCount('W');
                                const int finalDownC = QkmNativeOutputProbe::sendInputDownCount('C');
                                const int finalUpC = QkmNativeOutputProbe::sendInputUpCount('C');
                                bool finalBookkeepingCleared = false;
                                {
                                    QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                                    finalBookkeepingCleared = QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
                                }
                                const quint64 outstandingWork = SendInputWorkItem::outstanding();
                                const bool phase3NoNewSessionLeak = (epoch5 > epoch3)
                                    && (finalDownB == p2DownB) && (finalUpB == p2UpB)
                                    && (finalDownW == p2DownW)
                                    && (finalDownC == 0) && (finalUpC == 0)
                                    && finalBookkeepingCleared && (outstandingWork == 0);

                                QKeyMapper_Worker::pressedRealKeysList.clear();
                                QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.clear();
                                QKeyMapper_Worker::clearPressedVirtualKeysList();
                                SendInputTask::clearSendInputTaskControllerMap();
                                QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
                                QKeyMapper::KeyMappingDataList = previousData;
                                delete data;
                                QkmNativeOutputProbe::reset();

                                const bool ok = phase1Passed && phase2Passed && phase3NoNewSessionLeak;
                                result->ibInputLifecycleEvidence = QJsonObject{
                                    {QStringLiteral("phase1Passed"), phase1Passed},
                                    {QStringLiteral("p1DownB"), p1DownB},
                                    {QStringLiteral("p1UpB"), p1UpB},
                                    {QStringLiteral("p1DownW"), p1DownW},
                                    {QStringLiteral("p1BookkeepingCleared"), p1BookkeepingCleared},
                                    {QStringLiteral("phase2Passed"), phase2Passed},
                                    {QStringLiteral("p2DownB"), p2DownB},
                                    {QStringLiteral("p2UpB"), p2UpB},
                                    {QStringLiteral("p2DownW"), p2DownW},
                                    {QStringLiteral("phase3NoNewSessionLeak"), phase3NoNewSessionLeak},
                                    {QStringLiteral("finalDownC"), finalDownC},
                                    {QStringLiteral("finalUpC"), finalUpC},
                                    {QStringLiteral("outstandingWork"), QString::number(outstandingWork)},
                                };
                                result->passed = ok;
                                finish(ok);
                            }, Qt::QueuedConnection);
                        }, Qt::QueuedConnection);
                    });
                pollTimer->start(5);
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

namespace {
struct FnSwitchBarrierState {
    int targetStage = 0;
    bool triggered = false;
    std::function<void()> action;
};

FnSwitchBarrierState &fnSwitchBarrierState()
{
    static FnSwitchBarrierState state;
    return state;
}

void fnSwitchBurstStopBarrierCallback(int stage)
{
    auto &state = fnSwitchBarrierState();
    if (stage == state.targetStage && !state.triggered && state.action) {
        state.triggered = true;
        state.action();
    }
}
} // namespace

void runFnBurstStopEpochGuardTest(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    auto *worker = QKeyMapper_Worker::getInstance();
    auto *previousData = QKeyMapper::KeyMappingDataList;
    const HWND previousHwnd = QKeyMapper::s_CurrentMappingHWND;
    const int previousHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
    const int normalTab = 0;
    QList<MAP_KEYDATA> savedTabRows;
    if (normalTab >= 0 && normalTab < QKeyMapper::s_KeyMappingTabInfoList.size()
        && QKeyMapper::s_KeyMappingTabInfoList.at(normalTab).KeyMappingData != Q_NULLPTR) {
        savedTabRows = *QKeyMapper::s_KeyMappingTabInfoList.at(normalTab).KeyMappingData;
    }

    const HWND liveHwnd = reinterpret_cast<HWND>(mapper->winId());
    auto drainWorkerAndPools = [worker]() {
        for (int pass = 0; pass < 2; ++pass) {
            QMetaObject::invokeMethod(worker, [] {
                QList<QThreadPool *> pools;
                {
                    QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                    for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                        if (ctrl.task_threadpool != Q_NULLPTR) {
                            pools.append(ctrl.task_threadpool);
                        }
                    }
                }
                for (QThreadPool *pool : pools) {
                    pool->waitForDone(3000);
                }
            }, Qt::BlockingQueuedConnection);
        }
    };

    auto makeRowW = []() {
        MAP_KEYDATA row;
        row.Original_Key = QStringLiteral("W");
        row.Mapping_Keys = QStringList{QStringLiteral("B")};
        row.MappingKeys_KeyUp = row.Mapping_Keys;
        row.Pure_OriginalKeys = QStringList{QStringLiteral("W")};
        row.Pure_MappingKeys = QStringList{QStringLiteral("B")};
        row.Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("B")};
        row.Burst = true;
        row.Lock = true;
        row.BurstPressTime = 10000;
        row.BurstReleaseTime = 10000;
        row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        return row;
    };
    auto makeRowESendMessage = []() {
        MAP_KEYDATA row;
        row.Original_Key = QStringLiteral("E");
        row.Mapping_Keys = QStringList{QStringLiteral("C")};
        row.MappingKeys_KeyUp = row.Mapping_Keys;
        row.Pure_OriginalKeys = QStringList{QStringLiteral("E")};
        row.Pure_MappingKeys = QStringList{QStringLiteral("C")};
        row.Pure_MappingKeys_KeyUp = QStringList{QStringLiteral("C")};
        row.Burst = true;
        row.Lock = true;
        row.BurstPressTime = 10000;
        row.BurstReleaseTime = 10000;
        row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDMESSAGE;
        return row;
    };

    auto setupActiveRowW = [&](quint64 &epochOut) {
        QKeyMapper::s_CurrentMappingHWND = NULL;
        *QKeyMapper::s_KeyMappingTabInfoList[normalTab].KeyMappingData = QList<MAP_KEYDATA>{makeRowW()};
        QKeyMapper::KeyMappingDataList = QKeyMapper::s_KeyMappingTabInfoList[normalTab].KeyMappingData;
        mapper->refreshTabsForSourceTabChange(normalTab);
        QKeyMapper::buildActiveKeyMappingDataList();
        QMetaObject::invokeMethod(worker, [&epochOut] {
            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
            QKeyMapper_Worker::pressedLockKeysMap.clear();
            epochOut = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper::s_ActiveKeyMappingDataList[0].LockState = LOCK_STATE_LOCKON;
            QKeyMapper_Worker::pressedLockKeysMap.insert(QStringLiteral("W"), 0);
            QKeyMapper_Worker::startBurstKeyTimer(QStringLiteral("W"), 0, &QKeyMapper::s_ActiveKeyMappingDataList, epochOut);
        }, Qt::BlockingQueuedConnection);
        drainWorkerAndPools();
    };

    auto switchActiveTableInPlaceToE = [&](quint64 &epochOut) {
        // Simulate setKeyMappingRestart clearing epoch1 outputs/timers on the worker thread
        // and reusing s_ActiveKeyMappingDataList[0] for E->C (SendMessage).
        auto runOnWorker = [&]() {
            QKeyMapper_Worker::pressedLockKeysMap.clear();
            {
                QMutexLocker locker(&QKeyMapper_Worker::s_BurstKeyTimerMutex);
                qDeleteAll(QKeyMapper_Worker::s_BurstKeyPressTimerMap);
                QKeyMapper_Worker::s_BurstKeyPressTimerMap.clear();
                qDeleteAll(QKeyMapper_Worker::s_BurstKeyTimerMap);
                QKeyMapper_Worker::s_BurstKeyTimerMap.clear();
            }
            {
                QMutexLocker locker(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                QKeyMapper_Worker::pressedMappingKeysMap.clear();
            }
            QKeyMapper::s_ActiveKeyMappingDataList[0] = makeRowESendMessage();
            QKeyMapper::KeyMappingDataList = &QKeyMapper::s_ActiveKeyMappingDataList;
            QKeyMapper::s_CurrentMappingHWND = liveHwnd;
            epochOut = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        };
        if (QThread::currentThread() == worker->thread()) {
            runOnWorker();
        } else {
            QMetaObject::invokeMethod(worker, runOnWorker, Qt::BlockingQueuedConnection);
        }
    };

    // Phase 0: Positive control — verify probe observes genuine SendMessage WM_KEYUP for E->C.
    QkmNativeOutputProbe::reset();
    QList<MAP_KEYDATA> controlList{makeRowESendMessage()};
    QKeyMapper::s_CurrentMappingHWND = liveHwnd;
    QMetaObject::invokeMethod(worker, [worker, &controlList] {
        const quint64 ctrlEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        worker->sendInputKeys(0, controlList.at(0).Mapping_Keys, KEY_UP, QStringLiteral("E"),
            SENDMODE_BURSTKEY_STOP, SendInputTask::s_GlobalSendInputTaskController, &controlList, 0, ctrlEpoch);
    }, Qt::BlockingQueuedConnection);
    const bool positiveControlObserved = (QkmNativeOutputProbe::postedKeyUpCount('C') == 1);

    // Observe stopBurstKeyTimer_Signal emissions with DirectConnection to verify emitted epoch tags.
    QList<quint64> emittedEpochs;
    const QMetaObject::Connection spyConn = QObject::connect(worker, &QKeyMapper_Worker::stopBurstKeyTimer_Signal,
        mapper, [&emittedEpochs](const QString &, int, QList<MAP_KEYDATA> *, quint64 ep) {
            emittedEpochs.append(ep);
        }, Qt::DirectConnection);

    // Phase 1 (Window C): Production Fn switchBurstAndLockState emits stopBurstKeyTimer_Signal in epoch1,
    // then active table switches in place to E->C (SendMessage, liveHwnd, epoch2) BEFORE Worker consumes the queued slot.
    quint64 phase1Epoch1 = 0;
    quint64 phase1Epoch2 = 0;
    setupActiveRowW(phase1Epoch1);
    QkmNativeOutputProbe::reset();
    emittedEpochs.clear();
    {
        QSemaphore workerPaused;
        QSemaphore resumeWorker;
        QMetaObject::invokeMethod(worker, [&]() {
            workerPaused.release();
            resumeWorker.acquire();
            switchActiveTableInPlaceToE(phase1Epoch2);
        }, Qt::QueuedConnection);
        workerPaused.acquire();
        // Production Fn emit site: queues stopBurstKeyTimer_Signal("W", 0, &s_ActiveKeyMappingDataList, phase1Epoch1)
        // behind the currently paused Worker lambda.
        QKeyMapper::switchBurstAndLockState(0, phase1Epoch1, &QKeyMapper::s_ActiveKeyMappingDataList, QStringLiteral("W"));
        resumeWorker.release();
    }
    drainWorkerAndPools();
    const bool phase1Ok = (emittedEpochs == QList<quint64>{phase1Epoch1})
        && (phase1Epoch2 > phase1Epoch1)
        && (QkmNativeOutputProbe::postedKeyUpCount('C') == 0)
        && (QkmNativeOutputProbe::sendInputUpCount('C') == 0)
        && (QKeyMapper::s_ActiveKeyMappingDataList.at(0).Original_Key == QStringLiteral("E"))
        && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Burst
        && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Lock;

    // Phase 2 (Window B): Exact mid-function race — tab switches in place to E->C (epoch2) AFTER switchBurstAndLockState
    // reads old row W and BEFORE it mutates row 0 or emits stopBurstKeyTimer_Signal.
    quint64 phase2Epoch1 = 0;
    quint64 phase2Epoch2 = 0;
    setupActiveRowW(phase2Epoch1);
    QkmNativeOutputProbe::reset();
    emittedEpochs.clear();
    fnSwitchBarrierState() = FnSwitchBarrierState{1, false, [&]() {
        switchActiveTableInPlaceToE(phase2Epoch2);
    }};
    qkmSetFnSwitchBurstStopBarrierHook(&fnSwitchBurstStopBarrierCallback);
    QKeyMapper::switchBurstAndLockState(0, phase2Epoch1, &QKeyMapper::s_ActiveKeyMappingDataList, QStringLiteral("W"));
    qkmSetFnSwitchBurstStopBarrierHook(nullptr);
    const bool phase2BarrierHit = fnSwitchBarrierState().triggered;
    drainWorkerAndPools();
    const bool phase2Ok = phase2BarrierHit
        && (phase2Epoch2 > phase2Epoch1)
        && emittedEpochs.isEmpty()
        && (QkmNativeOutputProbe::postedKeyUpCount('C') == 0)
        && (QkmNativeOutputProbe::sendInputUpCount('C') == 0)
        && (QKeyMapper::s_ActiveKeyMappingDataList.at(0).Original_Key == QStringLiteral("E"))
        && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Burst
        && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Lock;

    // Phase 3 (Window D): Tab switches in place to E->C (epoch2) RIGHT BEFORE stopBurstKeyTimer_Signal emit line.
    quint64 phase3Epoch1 = 0;
    quint64 phase3Epoch2 = 0;
    setupActiveRowW(phase3Epoch1);
    QkmNativeOutputProbe::reset();
    emittedEpochs.clear();
    fnSwitchBarrierState() = FnSwitchBarrierState{2, false, [&]() {
        switchActiveTableInPlaceToE(phase3Epoch2);
    }};
    qkmSetFnSwitchBurstStopBarrierHook(&fnSwitchBurstStopBarrierCallback);
    QKeyMapper::switchBurstAndLockState(0, phase3Epoch1, &QKeyMapper::s_ActiveKeyMappingDataList, QStringLiteral("W"));
    qkmSetFnSwitchBurstStopBarrierHook(nullptr);
    const bool phase3BarrierHit = fnSwitchBarrierState().triggered;
    drainWorkerAndPools();
    const bool phase3Ok = phase3BarrierHit
        && (phase3Epoch2 > phase3Epoch1)
        && emittedEpochs.isEmpty()
        && (QkmNativeOutputProbe::postedKeyUpCount('C') == 0)
        && (QkmNativeOutputProbe::sendInputUpCount('C') == 0)
        && (QKeyMapper::s_ActiveKeyMappingDataList.at(0).Original_Key == QStringLiteral("E"))
        && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Burst
        && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Lock;

    // Phase 4 (Row-identity defense-in-depth): Direct stopBurstKeyTimer("W", 0, &s_ActiveKeyMappingDataList, currentEpoch)
    // when index 0 belongs to E->C (SendMessage) must NOT touch timers or post WM_KEYUP for C.
    QkmNativeOutputProbe::reset();
    QMetaObject::invokeMethod(worker, [phase3Epoch2] {
        QKeyMapper_Worker::stopBurstKeyTimer(QStringLiteral("W"), 0, &QKeyMapper::s_ActiveKeyMappingDataList, phase3Epoch2);
    }, Qt::BlockingQueuedConnection);
    drainWorkerAndPools();
    const bool phase4Ok = (QkmNativeOutputProbe::postedKeyUpCount('C') == 0)
        && (QkmNativeOutputProbe::sendInputUpCount('C') == 0);

    QObject::disconnect(spyConn);
    fnSwitchBarrierState() = FnSwitchBarrierState{};
    QMetaObject::invokeMethod(worker, [previousHookState] {
        {
            QMutexLocker locker(&QKeyMapper_Worker::s_BurstKeyTimerMutex);
            qDeleteAll(QKeyMapper_Worker::s_BurstKeyPressTimerMap);
            QKeyMapper_Worker::s_BurstKeyPressTimerMap.clear();
            qDeleteAll(QKeyMapper_Worker::s_BurstKeyTimerMap);
            QKeyMapper_Worker::s_BurstKeyTimerMap.clear();
        }
        {
            QMutexLocker locker(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
            QKeyMapper_Worker::pressedMappingKeysMap.clear();
        }
        QKeyMapper_Worker::pressedLockKeysMap.clear();
        SendInputTask::clearSendInputTaskControllerMap();
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(previousHookState);
    }, Qt::BlockingQueuedConnection);
    QKeyMapper::s_CurrentMappingHWND = previousHwnd;
    if (normalTab >= 0 && normalTab < QKeyMapper::s_KeyMappingTabInfoList.size()
        && QKeyMapper::s_KeyMappingTabInfoList.at(normalTab).KeyMappingData != Q_NULLPTR) {
        *QKeyMapper::s_KeyMappingTabInfoList[normalTab].KeyMappingData = savedTabRows;
        mapper->refreshTabsForSourceTabChange(normalTab);
    }
    QKeyMapper::KeyMappingDataList = previousData;
    QkmNativeOutputProbe::reset();

    const bool ok = positiveControlObserved && phase1Ok && phase2Ok && phase3Ok && phase4Ok
        && SendInputWorkItem::outstanding() == 0;
    result->ibInputLifecycleEvidence = QJsonObject{
        {QStringLiteral("positiveControlObserved"), positiveControlObserved},
        {QStringLiteral("phase1Ok"), phase1Ok},
        {QStringLiteral("phase2Ok"), phase2Ok},
        {QStringLiteral("phase3Ok"), phase3Ok},
        {QStringLiteral("phase4Ok"), phase4Ok},
        {QStringLiteral("phase2BarrierHit"), phase2BarrierHit},
        {QStringLiteral("phase3BarrierHit"), phase3BarrierHit},
    };
    result->passed = ok;
    finish(ok);
}
#endif

void installQueuedStopActionTest(QKeyMapper_Worker *worker, const QString &mode)
{
    const bool reject = mode == QStringLiteral("queued_admission");
    const bool discard = mode == QStringLiteral("discard_dispatch");
    if (reject) {
        result->passed = QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);
    }
    QObject *receiver = nullptr;
    if (discard) {
        QObject::disconnect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker, &QKeyMapper_Worker::onSendInputKeys);
        receiver = new QObject(worker);
        QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, receiver, [] {}, Qt::QueuedConnection);
    }
    auto *previousData = QKeyMapper::KeyMappingDataList;
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto &row = data->first();
    row.Original_Key = SENDON_MAPPINGSTOP_STR;
    row.Mapping_Keys = QStringList{QStringLiteral("QkmProbeNoOp⏱5000")};
    row.Pure_OriginalKeys = QStringList{row.Original_Key};
    QKeyMapper::KeyMappingDataList = data;
    result->stoppedBeforeSubmission = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED;
    const auto observation = QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker,
        [](int, const QStringList &, int direction, const QString &, int, int, QList<MAP_KEYDATA> *) {
            if (direction == KEY_DOWN) { ++result->stopDownQueued; }
            else { ++result->stopUpQueued; }
            if (InputProducerWorkItem::outstanding() > 0) { ++result->producerSubmissions; }
        }, Qt::DirectConnection);
    // Use the real stop-action submissions without invoking Hook or native device cleanup.
    worker->emit_sendInputKeysSignal_Wrapper(0, row.Mapping_Keys, KEY_DOWN, row.Original_Key,
        SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
    worker->emit_sendInputKeysSignal_Wrapper(0, row.Mapping_Keys, KEY_UP, row.Original_Key,
        SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
    QObject::disconnect(observation);
    result->workAtSubmission = SendInputWorkItem::outstanding();
    result->controllersEmptyBeforeDispatch = SendInputTask::s_SendInputTaskControllerMap.isEmpty();
    delete receiver;
    QMetaObject::invokeMethod(worker, [data, previousData, reject, discard]() {
        const auto found = SendInputTask::s_SendInputTaskControllerMap.constFind(SENDON_MAPPINGSTOP_STR);
        result->pendingAfterDispatch = found != SendInputTask::s_SendInputTaskControllerMap.cend()
            && !found->task_threadpool->waitForDone(0);
        result->workAtBarrier = SendInputWorkItem::outstanding();
        if (!reject && !discard) {
            QElapsedTimer started;
            started.start();
            while (InputProducerWorkItem::outstanding() == 0 && started.elapsed() < 1000) {
                QThread::msleep(1);
            }
        }
        result->producersWhileTaskWaiting = InputProducerWorkItem::outstanding();
        result->passed = result->passed && result->stoppedBeforeSubmission && result->controllersEmptyBeforeDispatch
            && result->workAtSubmission == 2
            && ((reject || discard) ? (!result->pendingAfterDispatch && result->workAtBarrier == 0)
                                    : (result->pendingAfterDispatch && result->workAtBarrier > 0))
            && result->stopDownQueued == 1 && result->stopUpQueued == 1
            && result->producerSubmissions == 2
            && result->producersWhileTaskWaiting == ((reject || discard) ? 0 : 1)
            && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED;
        QElapsedTimer elapsed;
        elapsed.start();
        SendInputTask::clearSendInputTaskControllerMap();
        result->cleanupMs = elapsed.elapsed();
        result->workAfterJoin = SendInputWorkItem::outstanding();
        result->passed = result->passed && SendInputTask::s_SendInputTaskControllerMap.isEmpty()
            && result->workAfterJoin == 0;
        QKeyMapper::KeyMappingDataList = previousData;
        delete data;
        finish(result->passed);
    }, Qt::QueuedConnection);
}

void installQueuedButtonTest(QKeyMapper_Worker *worker, bool reject)
{
    result->sourceGateBefore = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
    result->passed = !result->sourceGateBefore && SendInputWorkItem::outstanding() == 0;
    if (reject) {
        result->passed = result->passed && QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);
    }
    auto *previousData = QKeyMapper::KeyMappingDataList;
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto &row = data->first();
    row.Original_Key = QStringLiteral("VButton1");
    row.Mapping_Keys = QStringList{QStringLiteral("QkmProbeNoOp⏱5000")};
    row.Pure_OriginalKeys = QStringList{row.Original_Key};
    row.Lock = reject;
    QKeyMapper::KeyMappingDataList = data;
    const bool downQueued = worker->queueVButtonKey(row.Original_Key, true);
    const bool upQueued = worker->queueVButtonKey(row.Original_Key, false);
    result->sourceGateAfter = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
    result->workAtSubmission = SendInputWorkItem::outstanding();
    result->passed = result->passed && downQueued && upQueued && result->sourceGateAfter
        && result->workAtSubmission == 2 && SendInputTask::s_SendInputTaskControllerMap.isEmpty();
    QMetaObject::invokeMethod(worker, [worker, data, previousData, reject] {
        result->workAtBarrier = SendInputWorkItem::outstanding();
        result->buttonLockAfterDispatch = data->first().LockState;
        result->passed = result->passed && result->workAtBarrier == (reject ? 0 : 2)
            && SendInputTask::s_SendInputTaskControllerMap.isEmpty()
            && result->buttonLockAfterDispatch == LOCK_STATE_LOCKOFF;
        // The button callbacks post sends behind this first queue barrier.
        QMetaObject::invokeMethod(worker, [data, previousData, reject] {
            const auto found = SendInputTask::s_SendInputTaskControllerMap.constFind(data->first().Original_Key);
            result->pendingAfterDispatch = found != SendInputTask::s_SendInputTaskControllerMap.cend()
                && !found->task_threadpool->waitForDone(0);
            result->workAtSecondBarrier = SendInputWorkItem::outstanding();
            result->passed = result->passed && (reject ? (!result->pendingAfterDispatch && result->workAtSecondBarrier == 0)
                : (result->pendingAfterDispatch && result->workAtSecondBarrier > 0));
            SendInputTask::clearSendInputTaskControllerMap();
            result->workAfterJoin = SendInputWorkItem::outstanding();
            result->passed = result->passed && result->workAfterJoin == 0
                && QKeyMapper_Worker::pressedVButtonKeysList.isEmpty()
                && QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
            QKeyMapper::KeyMappingDataList = previousData;
            delete data;
            finish(result->passed);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void installQueuedLifecycleWorkTest(QKeyMapper_Worker *worker, bool discard)
{
    auto *hook = QKeyMapper_Hook_Proc::getInstance();
    auto *workerReceiver = new QObject(worker);
    auto *hookReceiver = new QObject(worker);
    result->sourceGateBefore = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
    result->passed = !result->sourceGateBefore && SendInputWorkItem::outstanding() == 0;
    // Exercise the real signal envelopes without executing native start/stop actions.
    const auto replace = [](auto *sender, auto signal, auto slot, QObject *receiver) {
        result->passed = QObject::disconnect(sender, signal, sender, slot) && result->passed;
        QObject::connect(sender, signal, receiver, [] {
            result->lifecycleDispatchTrace.append(QString::number(SendInputWorkItem::outstanding()));
        }, Qt::QueuedConnection);
    };
    replace(worker, &QKeyMapper_Worker::setKeyHook_Signal, &QKeyMapper_Worker::setWorkerKeyHook, workerReceiver);
    replace(worker, &QKeyMapper_Worker::setKeyUnHook_Signal, &QKeyMapper_Worker::setWorkerKeyUnHook, workerReceiver);
    replace(worker, &QKeyMapper_Worker::setKeyMappingRestart_Signal, &QKeyMapper_Worker::setKeyMappingRestart, workerReceiver);
    replace(hook, &QKeyMapper_Hook_Proc::setKeyHook_Signal, &QKeyMapper_Hook_Proc::onSetHookProcKeyHook, hookReceiver);
    replace(hook, &QKeyMapper_Hook_Proc::setKeyUnHook_Signal, &QKeyMapper_Hook_Proc::onSetHookProcKeyUnHook, hookReceiver);
    replace(hook, &QKeyMapper_Hook_Proc::setKeyMappingRestart_Signal, &QKeyMapper_Hook_Proc::onSetHookProcKeyMappingRestart, hookReceiver);
    {
        const auto work = QSharedPointer<SendInputWorkItem>::create();
        emit worker->setKeyHook_Signal(QkmIbInputClient::instance().requestRun(), work);
        emit hook->setKeyHook_Signal(work);
    }
    {
        const auto work = QSharedPointer<SendInputWorkItem>::create();
        emit worker->setKeyUnHook_Signal(QkmIbInputClient::instance().requestedGeneration(), work);
        emit hook->setKeyUnHook_Signal(work);
    }
    {
        const auto work = QSharedPointer<SendInputWorkItem>::create();
        emit worker->setKeyMappingRestart_Signal(QkmIbInputClient::instance().requestRun(), work);
        emit hook->setKeyMappingRestart_Signal(work);
    }
    result->workAtSubmission = SendInputWorkItem::outstanding();
    result->sourceGateAfter = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
    result->passed = result->passed && result->workAtSubmission == 3 && result->sourceGateAfter
        && SendInputTask::s_SendInputTaskControllerMap.isEmpty();
    if (discard) {
        delete workerReceiver;
        workerReceiver = nullptr;
        result->workAfterQueueClear = SendInputWorkItem::outstanding();
        result->passed = result->passed && result->workAfterQueueClear == 3;
        delete hookReceiver;
        hookReceiver = nullptr;
        result->passed = result->passed && SendInputWorkItem::outstanding() == 0;
    }
    QMetaObject::invokeMethod(worker, [worker, hook, workerReceiver, hookReceiver, discard] {
        result->workAtBarrier = SendInputWorkItem::outstanding();
        const QStringList expected{QStringLiteral("3"), QStringLiteral("3"), QStringLiteral("2"),
            QStringLiteral("2"), QStringLiteral("1"), QStringLiteral("1")};
        result->passed = result->passed && result->workAtBarrier == 0
            && result->lifecycleDispatchTrace == (discard ? QStringList{} : expected)
            && SendInputTask::s_SendInputTaskControllerMap.isEmpty();
        delete workerReceiver;
        delete hookReceiver;
        QObject::connect(worker, &QKeyMapper_Worker::setKeyHook_Signal, worker, &QKeyMapper_Worker::setWorkerKeyHook, Qt::QueuedConnection);
        QObject::connect(worker, &QKeyMapper_Worker::setKeyUnHook_Signal, worker, &QKeyMapper_Worker::setWorkerKeyUnHook, Qt::QueuedConnection);
        QObject::connect(worker, &QKeyMapper_Worker::setKeyMappingRestart_Signal, worker, &QKeyMapper_Worker::setKeyMappingRestart, Qt::QueuedConnection);
        QObject::connect(hook, &QKeyMapper_Hook_Proc::setKeyHook_Signal, hook, &QKeyMapper_Hook_Proc::onSetHookProcKeyHook, Qt::QueuedConnection);
        QObject::connect(hook, &QKeyMapper_Hook_Proc::setKeyUnHook_Signal, hook, &QKeyMapper_Hook_Proc::onSetHookProcKeyUnHook, Qt::QueuedConnection);
        QObject::connect(hook, &QKeyMapper_Hook_Proc::setKeyMappingRestart_Signal, hook, &QKeyMapper_Hook_Proc::onSetHookProcKeyMappingRestart, Qt::QueuedConnection);
        finish(result->passed);
    }, Qt::QueuedConnection);
}

struct RepeatSpec {
    QString name, mapping, macro, first, following;
    int repeatMode = REPEAT_MODE_BYTIMES;
    int times = 3;
    int cycles = 3;
    QString action;
    int seedCount = 0;
    bool unbreakable = false;
};

QList<RepeatSpec> repeatSpecs()
{
    const QString macro = QStringLiteral("Macro(测试宏1)");
    const QString twice = macro + QStringLiteral("x2");
    const QString a = QStringLiteral("QkmProbeA⏱2");
    const QString b = QStringLiteral("QkmProbeB⏱3");
    const QString body = a + QStringLiteral("+") + b + QStringLiteral("»QkmProbeC»QkmProbeD⏱4");
    const QString pair = body + QStringLiteral("»") + body;
    const QString once = QStringLiteral("OnlyOnce{") + a + QStringLiteral("}»") + b;
    const QString ab = a + QStringLiteral("»") + b;
    const QString abab = ab + QStringLiteral("»") + ab;
    const QString bb = b + QStringLiteral("»") + b;
    return {
        {QStringLiteral("repeat_macro_3"), macro, body, body, body},
        {QStringLiteral("repeat_source_context"), macro, body, body, body},
        {QStringLiteral("repeat_macro_x2_off"), twice, body, pair, pair, REPEAT_MODE_NONE, 1, 1},
        {QStringLiteral("repeat_macro_x2_1"), twice, body, pair, pair, REPEAT_MODE_BYTIMES, 1, 1},
        {QStringLiteral("repeat_macro_x2_3"), twice, body, pair, pair},
        {QStringLiteral("repeat_macro_x2_unlimited"), twice, body, pair, pair, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("break")},
        {QStringLiteral("repeat_universal"), QStringLiteral("UniversalMacro(测试宏1)x2"), body, pair, pair},
        {QStringLiteral("repeat_single"), macro, a, a, a},
        {QStringLiteral("repeat_single_unlimited"), macro, a, a, a, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("retrigger")},
        {QStringLiteral("repeat_single_off"), macro, a, a, a, REPEAT_MODE_NONE, 1, 1},
        {QStringLiteral("repeat_max"), macro, body, body, body, REPEAT_MODE_BYTIMES, REPEAT_TIMES_MAX, 1, {}, REPEAT_TIMES_MAX - 1},
        {QStringLiteral("repeat_onlyonce"), twice, once, abab, bb},
        {QStringLiteral("repeat_onlyonce_unlimited"), macro, once, ab, b, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("break")},
        {QStringLiteral("repeat_nested_onlyonce"), twice, QStringLiteral("Macro(内层)"), abab, bb},
        {QStringLiteral("repeat_nested_repeat"), macro, QStringLiteral("Repeat{") + once + QStringLiteral("}x2"), abab, bb},
        {QStringLiteral("repeat_filtered_single"), once, body, ab, b},
        {QStringLiteral("repeat_all_onlyonce"), twice, QStringLiteral("OnlyOnce{") + a + QStringLiteral("}"), a + QStringLiteral("»") + a, {}, REPEAT_MODE_BYTIMES, 0, 1},
        {QStringLiteral("repeat_top_onlyonce"), QStringLiteral("OnlyOnce{") + ab + QStringLiteral("}"), body, ab, {}, REPEAT_MODE_BYTIMES, 0, 1},
        {QStringLiteral("repeat_missing"), QStringLiteral("Macro(不存在)"), body, {}, {}, REPEAT_MODE_BYTIMES, 0, 0},
        {QStringLiteral("repeat_empty"), macro, {}, {}, {}, REPEAT_MODE_BYTIMES, 0, 0},
        {QStringLiteral("repeat_recursive"), macro, macro, {}, {}, REPEAT_MODE_BYTIMES, 0, 0},
        {QStringLiteral("repeat_overflow"), macro, QStringLiteral("Repeat{Repeat{QkmProbeA}x%1}x%2").arg(REPEAT_COUNT_MAX).arg(KEY_SEQUENCE_MAX / REPEAT_COUNT_MAX + 1), {}, {}, REPEAT_MODE_BYTIMES, 0, 0},
        {QStringLiteral("repeat_direct"), body, body, body, body},
        {QStringLiteral("repeat_bykey"), twice, body, pair, pair, REPEAT_MODE_BYKEY, 0, 5, QStringLiteral("release")},
        {QStringLiteral("repeat_retrigger"), twice, body, pair, pair, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("retrigger")},
        {QStringLiteral("repeat_stop"), twice, body, pair, pair, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("stop")},
        {QStringLiteral("repeat_restart"), twice, body, pair, pair, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("restart")},
        {QStringLiteral("repeat_unbreakable"), twice, body, pair, pair, REPEAT_MODE_BYTIMES, 0, 5, QStringLiteral("unbreakable"), 0, true}
    };
}

void installRepeatTest(QKeyMapper_Worker *worker, const QString &mode)
{
    RepeatSpec spec;
    for (const auto &candidate : repeatSpecs()) {
        if (candidate.name == mode) { spec = candidate; break; }
    }
    auto *previousData = QKeyMapper::KeyMappingDataList;
    const int previousHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
    // Exercise running mappings without installing hardware hooks.
    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
    auto *data = new QList<MAP_KEYDATA>{MAP_KEYDATA()};
    auto &row = data->first();
    row.Original_Key = QStringLiteral("QkmRepeatProbe");
    row.Mapping_Keys = splitMappingKeyString(spec.mapping, SPLIT_WITH_NEXT);
    row.Pure_OriginalKeys = QStringList{row.Original_Key};
    row.RepeatMode = spec.repeatMode;
    row.RepeatTimes = spec.times;
    row.Unbreakable = spec.unbreakable;
    auto *decoy = mode == QStringLiteral("repeat_source_context") ? new QList<MAP_KEYDATA>(*data) : nullptr;
    if (decoy) { decoy->first().RepeatMode = REPEAT_MODE_NONE; }
    QKeyMapper::KeyMappingDataList = decoy ? decoy : data;
    MappingMacroData macro;
    macro.MappingMacro = spec.macro;
    QKeyMapper::s_MappingMacroList.insert(QStringLiteral("测试宏1"), macro);
    QKeyMapper::s_UniversalMappingMacroList.insert(QStringLiteral("测试宏1"), macro);
    macro.MappingMacro = QStringLiteral("OnlyOnce{QkmProbeA⏱2}»QkmProbeB⏱3");
    QKeyMapper::s_MappingMacroList.insert(QStringLiteral("内层"), macro);
    result->observeRepeats = true;
    result->observeSingleRoot = mode == QStringLiteral("repeat_single_off");
    // Observe the real runnable, including sequence tasks generated by other tasks.
    QObject::disconnect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker, &QKeyMapper_Worker::onSendInputKeys);
    const auto dispatcher = QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker,
        [data, decoy](int index, const QStringList &keys, int direction, const QString &original, int sendmode, int state, QList<MAP_KEYDATA> *mappingData, quint64 generation, QSharedPointer<SendInputWorkItem> work) {
            if (decoy) {
                const bool matches = mappingData == data;
                result->sourceContextTrace.append(QStringLiteral("%1:%2:%3").arg(original).arg(direction).arg(matches));
                result->passed = result->passed && matches;
            }
            if (direction == KEY_DOWN && sendmode == SENDMODE_NORMAL && isKeySequence(keys)) {
                QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                result->passed = result->passed && work && work->sequence
                    && SendInputTask::s_SendInputTaskControllerMap.value(original).sequence == work->sequence;
            }
            auto *task = new ObservedTask(index, keys, direction, original, sendmode, state, mappingData, generation,
                work ? work->sequence : QSharedPointer<KeySequenceContext>());
            SendInputTask::s_SendInputTaskControllerMap[task->m_real_originalkey].task_threadpool->start(task);
        }, Qt::QueuedConnection);
    auto trigger = [worker, data](bool release) {
        auto &mapping = data->first();
        worker->emit_sendInputKeysSignal_Wrapper(0, mapping.Mapping_Keys, KEY_DOWN, mapping.Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
        if (release) {
            worker->emit_sendInputKeysSignal_Wrapper(0, mapping.Mapping_Keys, KEY_UP, mapping.Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
        }
    };
    if (spec.repeatMode == REPEAT_MODE_BYKEY) {
        QKeyMapper_Worker::pressedRealKeysList.append(row.Original_Key);
    }
    trigger(spec.repeatMode != REPEAT_MODE_BYKEY);
    if (spec.seedCount > 0) {
        QKeyMapper_Worker::s_KeySequenceRepeatCount[row.Original_Key] = spec.seedCount;
    }
    auto *timer = new QTimer(worker);
    QObject::connect(timer, &QTimer::timeout, worker,
        [worker, timer, data, decoy, dispatcher, previousData, previousHookState, spec, trigger, attempts = 0, quiet = 0, phase = 0, extraRounds = 0]() mutable {
            const QString original = data->first().Original_Key;
            const int rounds = result->repeatRounds.loadAcquire();
            ++attempts;
            bool idle = !QKeyMapper_Worker::s_runningKeySequenceOrikeyList.contains(original);
            for (const auto &entry : SendInputTask::s_SendInputTaskControllerMap) {
                idle = idle && entry.task_threadpool->activeThreadCount() == 0;
            }
            quiet = idle ? quiet + 1 : 0;
            if (phase == 0 && !spec.action.isEmpty() && rounds >= spec.cycles) {
                QStringList trace;
                { QMutexLocker locker(&result->traceMutex); trace = result->repeatTrace; }
                QString expected = spec.first;
                for (int cycle = 1; cycle < spec.cycles; ++cycle) { expected += QStringLiteral("»") + spec.following; }
                const auto prefix = splitMappingKeyString(expected, SPLIT_WITH_NEXT);
                result->passed = result->passed && trace.mid(0, prefix.size()) == prefix;
                if (spec.repeatMode == REPEAT_MODE_BYTIMES) {
                    result->passed = result->passed && QKeyMapper_Worker::s_KeySequenceRepeatCount.value(original, -2) == 0;
                }
                if (spec.action == QStringLiteral("unbreakable")) {
                    trigger(true);
                    extraRounds = rounds + 2;
                    phase = 1;
                    return;
                }
                if (spec.action == QStringLiteral("retrigger")) { trigger(true); }
                else if (spec.action == QStringLiteral("stop")) { worker->setWorkerKeyUnHook(); }
                else if (spec.action == QStringLiteral("restart")) { worker->setKeyMappingRestart(QkmIbInputClient::instance().requestRun()); }
                else if (spec.action == QStringLiteral("release")) {
                    QKeyMapper_Worker::pressedRealKeysList.removeAll(original);
                    worker->emit_sendInputKeysSignal_Wrapper(0, data->first().Mapping_Keys, KEY_UP, data->first().Original_Key,
                        SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, data);
                } else { QKeyMapper_Worker::breakRunningKeySequence(original); }
                phase = 2;
                quiet = 0;
                return;
            }
            if (phase == 1 && rounds >= extraRounds) {
                QKeyMapper_Worker::breakRunningKeySequence(original);
                phase = 2;
                quiet = 0;
                return;
            }
            if (phase == 4) {
                if (qkmCurrentIbInputGeneration() != 0 || QkmIbInputClient::instance().busy()
                    || SendInputWorkItem::outstanding() != 0 || InputProducerWorkItem::outstanding() != 0
                    || !SendInputTask::poolsFinished()) {
                    if (attempts < 600) return;
                }
                phase = 2;
                quiet = 3;
            }
            if (phase == 2 && quiet >= 3) {
                // The next control changes its source; finish the restarted frozen run before editing it.
                if (spec.action == QStringLiteral("restart") && qkmCurrentIbInputGeneration() != 0) {
                    worker->setWorkerKeyUnHook(); phase = 4; quiet = 0; return;
                }
                result->passed = result->passed && !QKeyMapper_Worker::s_KeySequenceRepeatCount.contains(original)
                    && QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
                QKeyMapper::KeyMappingDataList = data;
                QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
                data->first().RepeatMode = REPEAT_MODE_BYTIMES;
                data->first().RepeatTimes = 3;
                data->first().Unbreakable = false;
                { QMutexLocker locker(&result->traceMutex); result->repeatTrace.clear(); }
                result->repeatRounds.storeRelease(0);
                ++result->repeatRuns;
                phase = 3;
                quiet = 0;
                trigger(true);
                return;
            }
            if (quiet < 3 && attempts < 600) { return; }
            timer->stop();
            const bool timedOut = attempts >= 600;
            QString expected = spec.first;
            const int cycles = phase == 3 ? 3 : spec.cycles;
            for (int cycle = 1; cycle < cycles; ++cycle) {
                if (!spec.following.isEmpty()) { expected += QStringLiteral("»") + spec.following; }
            }
            if (phase < 2 && !spec.action.isEmpty()) { result->passed = false; }
            QKeyMapper_Worker::breakAllRunningKeySequence();
            SendInputTask::clearSendInputTaskControllerMap();
            {
                QMutexLocker locker(&result->traceMutex);
                result->passed = result->passed && !timedOut
                    && result->repeatTrace == splitMappingKeyString(expected, SPLIT_WITH_NEXT);
            }
            result->passed = result->passed && !QKeyMapper_Worker::s_KeySequenceRepeatCount.contains(original)
                && !QKeyMapper_Worker::s_runningKeySequenceOrikeyList.contains(original)
                && QKeyMapper_Worker::pressedMappingKeysMap.isEmpty();
            QKeyMapper_Worker::pressedRealKeysList.removeAll(original);
            QObject::disconnect(dispatcher);
            QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker,
                &QKeyMapper_Worker::onSendInputKeys, Qt::QueuedConnection);
            QKeyMapper::KeyMappingDataList = previousData;
            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(previousHookState);
            delete data;
            delete decoy;
            timer->deleteLater();
            finish(result->passed);
        });
    timer->start(20);
}

void installSourceContextTest(QKeyMapper_Worker *worker, bool holdSequence)
{
    auto *previous = QKeyMapper::KeyMappingDataList;
    QList<MAP_KEYDATA> source{MAP_KEYDATA(), MAP_KEYDATA()};
    source[0].Original_Key = QStringLiteral("QkmContextSource");
    source[0].Mapping_Keys = QStringList{QStringLiteral("QkmProbeNoOp")};
    source[0].Lock = !holdSequence;
    source[0].LockState = LOCK_STATE_LOCKON;
    source[1].Original_Key = QStringLiteral("QkmContextUnlock");
    source[1].Mapping_Keys = QStringList{QStringLiteral("Unlock(QkmContextSource)")};
    QList<MAP_KEYDATA> decoy = source;
    decoy[0].Original_Key = QStringLiteral("QkmContextDecoy");
    decoy[0].Mapping_Keys = QStringList{QStringLiteral("QkmDecoyNoOp")};
    QKeyMapper::KeyMappingDataList = &decoy;
    int submissions = 0;
    if (!QObject::disconnect(worker, &QKeyMapper_Worker::sendInputKeys_Signal,
        worker, &QKeyMapper_Worker::onSendInputKeys)) {
        QKeyMapper::KeyMappingDataList = previous;
        finish(false);
        return;
    }
    const auto observer = QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker,
        [&source, &submissions](int index, const QStringList &keys, int direction, const QString &original,
            int, int, QList<MAP_KEYDATA> *mappingData) {
            ++submissions;
            const bool matches = mappingData == &source && index == 0
                && original.startsWith(source.first().Original_Key)
                && !keys.isEmpty() && keys.first().startsWith(QStringLiteral("QkmProbeNoOp"));
            result->sourceContextTrace.append(QStringLiteral("%1:%2:%3").arg(original).arg(direction).arg(matches));
            result->passed = result->passed && matches && InputProducerWorkItem::outstanding() > 0;
        }, Qt::DirectConnection);
    if (holdSequence) {
        QStringList keys{QStringLiteral("QkmProbeNoOpA"), QStringLiteral("QkmProbeNoOpB")};
        worker->sendInputKeys(0, keys, KEY_DOWN, source.first().Original_Key, SENDMODE_KEYSEQ_HOLDDOWN,
            SendInputTask::s_GlobalSendInputTaskController, &source);
        const QString finalOriginal = source.first().Original_Key + QLatin1Char(':') + KEYSEQUENCE_STR + HOLDDOWN_STR;
        QKeyMapper_Worker::pressedMappingKeysMap.insert(finalOriginal, keys);
        worker->sendInputKeys(0, keys, KEY_UP, source.first().Original_Key, SENDMODE_KEYSEQ_HOLDDOWN,
            SendInputTask::s_GlobalSendInputTaskController, &source);
        QKeyMapper_Worker::pressedMappingKeysMap.remove(finalOriginal);
    } else {
        QKeyMapper_Worker::pressedLockKeysMap.insert(source.first().Original_Key, 0);
        worker->sendInputKeys(1, source.at(1).Mapping_Keys, KEY_DOWN, source.at(1).Original_Key, SENDMODE_NORMAL,
            SendInputTask::s_GlobalSendInputTaskController, &source);
        result->passed = result->passed && source.first().LockState == LOCK_STATE_LOCKOFF
            && !QKeyMapper_Worker::pressedLockKeysMap.contains(source.first().Original_Key)
            && decoy.first().LockState == LOCK_STATE_LOCKON;
    }
    QObject::disconnect(observer);
    QObject::connect(worker, &QKeyMapper_Worker::sendInputKeys_Signal, worker,
        &QKeyMapper_Worker::onSendInputKeys, Qt::QueuedConnection);
    QKeyMapper::KeyMappingDataList = previous;
    finish(result->passed && submissions == (holdSequence ? 5 : 1)
        && SendInputWorkItem::outstanding() == 0 && InputProducerWorkItem::outstanding() == 0);
}

void installInactiveVirtualReleaseTest()
{
    auto *mapper = QKeyMapper::getInstance();
    auto *previousSource = QKeyMapper::KeyMappingDataList;
    const auto previousStatus = mapper->m_KeyMapStatus;
    const int previousHook = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
    const bool previousClosed = QKeyMapper_Worker::s_MappingInputClosed.loadAcquire();
    const auto previousReal = QKeyMapper_Worker::pressedRealKeysList;
    const auto previousPure = QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput;
    const auto previousVirtual = QKeyMapper_Worker::pressedVirtualKeysList;
    const auto previousBlocked = QKeyMapper_Worker::blockedKeysList;
    QList<MAP_KEYDATA> source{MAP_KEYDATA(), MAP_KEYDATA()}, empty;
    const auto restore = qScopeGuard([=] {
        QKeyMapper::KeyMappingDataList = previousSource;
        mapper->m_KeyMapStatus = previousStatus;
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(previousHook);
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(previousClosed);
        QKeyMapper_Worker::pressedRealKeysList = previousReal;
        QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = previousPure;
        QKeyMapper_Worker::pressedVirtualKeysList = previousVirtual;
        QKeyMapper_Worker::blockedKeysList = previousBlocked;
    });
    source[0].Original_Key = QStringLiteral("A");
    source[1].Original_Key = QStringLiteral("Mouse-L");
    QKeyMapper_Worker::pressedRealKeysList = QStringList{QStringLiteral("A"), QStringLiteral("Mouse-L")};
    QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput = QKeyMapper_Worker::pressedRealKeysList;
    QKeyMapper_Worker::blockedKeysList.clear();
    // Replay both callbacks without injecting system input, including the late cleanup tail.
    for (int phase : {0, 1, 2}) {
        const bool stopped = phase == 0;
        mapper->m_KeyMapStatus = stopped ? QKeyMapper::KEYMAP_IDLE : QKeyMapper::KEYMAP_STOPPING;
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(phase == 1 ? HOOKPROC_STATE_STARTED : HOOKPROC_STATE_STOPPED);
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(!stopped);
        for (bool present : {true, false}) {
            QKeyMapper::KeyMappingDataList = present ? &source : &empty;
            for (int state : {SENDVIRTUALKEY_STATE_FORCE, SENDVIRTUALKEY_STATE_BURST_STOP,
                SENDVIRTUALKEY_STATE_FORCE_KEYUP_BYPASS_REALKEY}) {
                QKeyMapper_Worker::pressedVirtualKeysList = QKeyMapper_Worker::pressedRealKeysList;
                KBDLLHOOKSTRUCT key{};
                key.vkCode = 0x41;
                key.scanCode = 0x1e;
                key.flags = LLKHF_INJECTED | LLKHF_UP;
                key.dwExtraInfo = QKeyMapper_Worker::VIRTUAL_KEY_SEND | ULONG_PTR(state);
                MSLLHOOKSTRUCT mouse{};
                mouse.flags = LLMHF_INJECTED;
                mouse.dwExtraInfo = key.dwExtraInfo;
                const LRESULT keyboardResult = QKeyMapper_Worker::LowLevelKeyboardHookProc(HC_ACTION, WM_KEYUP, LPARAM(&key));
                const LRESULT mouseResult = QKeyMapper_Worker::LowLevelMouseHookProc(HC_ACTION, WM_LBUTTONUP, LPARAM(&mouse));
                const bool block = state != SENDVIRTUALKEY_STATE_FORCE_KEYUP_BYPASS_REALKEY && (stopped || !present);
                result->virtualReleaseTrace.append(QStringLiteral("%1:%2:%3:%4:%5")
                    .arg(phase).arg(present).arg(state).arg(keyboardResult).arg(mouseResult));
                result->passed = result->passed && (keyboardResult != 0) == block && (mouseResult != 0) == block
                    && QKeyMapper_Worker::pressedVirtualKeysList.isEmpty()
                    && InputProducerWorkItem::outstanding() == 0 && SendInputWorkItem::outstanding() == 0;
            }
        }
    }
    finish(result->passed && result->virtualReleaseTrace.size() == 18);
}

void installLifecycleTest()
{
    if (!demoHostFixturePath.isEmpty()) {
        auto *poll = new QTimer(QCoreApplication::instance());
        QObject::connect(poll, &QTimer::timeout, poll, [poll] {
            using namespace QkmAutomation;
            DemoHostDialog *host = nullptr;
            for (auto *window : QApplication::topLevelWidgets())
                if ((host = qobject_cast<DemoHostDialog *>(window))) break;
            if (!host) return;
            const auto write = [](const QString &path, const QJsonObject &object) {
                QSaveFile file(path);
                const QByteArray bytes = QJsonDocument(object).toJson();
                return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
            };
            auto &owner = host->process();
            const QString childResult = QFileInfo(demoHostFixturePath).absolutePath() + QStringLiteral("/child/case.json");
            const QJsonObject target{{QStringLiteral("pid"), QString::number(owner.target().processId)},
                {QStringLiteral("created"), QString::number(owner.target().creationTime)},
                {QStringLiteral("session"), QString::number(owner.target().sessionId)},
                {QStringLiteral("executable"), owner.executable()}, {QStringLiteral("desktop"), owner.desktop()},
                {QStringLiteral("child_result"), childResult}};
            if (!QFileInfo::exists(demoHostFixturePath + QStringLiteral(".owner"))) {
                if (!owner.target().isValid()) {
                    poll->stop();
                    write(demoHostFixturePath, {{QStringLiteral("passed"), false}, {QStringLiteral("failure"), owner.failure()}});
                    host->close();
                    return;
                }
                if (!write(demoHostFixturePath + QStringLiteral(".owner"), target)) { poll->stop(); host->close(); return; }
            }
            const QString requested = childResult + QStringLiteral(".management-requested");
            if (demoManagementProbe && !QFileInfo::exists(requested) && QFileInfo::exists(childResult + QStringLiteral(".ready"))
                && QFileInfo::exists(demoHostFixturePath + QStringLiteral(".controller-ready"))) {
                const auto first = owner.requestManagement(), second = first.ok() ? owner.requestManagement() : first;
                write(requested, {{QStringLiteral("passed"), first.ok() && second.ok()},
                    {QStringLiteral("failure"), first.ok() ? second.failure : first.failure},
                    {QStringLiteral("native_error"), second.nativeError ? QJsonValue(int(second.nativeError.value())) : QJsonValue(QJsonValue::Null)}});
            }
            if (!QFileInfo::exists(childResult + QStringLiteral(".owner-close-ready"))) return;
            poll->stop();
            const bool wasRunning = owner.running();
            const bool noProduct = QkmMappingAdditionTestAccess::hostHasNoProduct();
            const bool closed = host->close();
            const bool passed = wasRunning && closed && owner.exitCode() && owner.exitCode().value() == 0 && noProduct;
            write(demoHostFixturePath, {{QStringLiteral("passed"), passed}, {QStringLiteral("target"), target},
                {QStringLiteral("owner_parent_pid"), QString::number(GetCurrentProcessId())},
                {QStringLiteral("child_exit"), owner.exitCode() ? QJsonValue(int(owner.exitCode().value())) : QJsonValue(QJsonValue::Null)},
                {QStringLiteral("child_exited_before_close"), !wasRunning}, {QStringLiteral("closed"), closed},
                {QStringLiteral("failure"), owner.failure()}, {QStringLiteral("native_error"), owner.nativeError()
                    ? QJsonValue(int(owner.nativeError().value())) : QJsonValue(QJsonValue::Null)},
                {QStringLiteral("parent_application_created"), QCoreApplication::instance() != nullptr},
                {QStringLiteral("parent_product_absent"), noProduct}});
        });
        poll->start(20);
        return;
    }
    QTimer::singleShot(0, QCoreApplication::instance(), []() {
        const QString guiMode = qEnvironmentVariable("QKM_LIFECYCLE_CASE");
        if (guiMode == QStringLiteral("demo_management_probe")) {
            QkmMappingAdditionTestAccess::managementProbe(QKeyMapper::getInstance());
            return;
        }
        if (guiMode == QStringLiteral("ui_localization")) {
            // Capture separately: the advanced dialog closes on deactivation when MCP opens.
            QTimer::singleShot(1000, QCoreApplication::instance(), [] {
                result->uiLocalizationEvidence = QkmMappingAdditionTestAccess::uiLocalization(QKeyMapper::getInstance());
                QTimer::singleShot(500, QCoreApplication::instance(), [] {
                    auto *mapper = QKeyMapper::getInstance();
                    QkmMappingAdditionTestAccess::uiLocalizationWindows(mapper, result->uiLocalizationEvidence);
                    QSaveFile ready(qEnvironmentVariable("QKM_UI_CAPTURE_STATE"));
                    const QByteArray payload = QJsonDocument(result->uiLocalizationEvidence).toJson();
                    const bool written = ready.open(QIODevice::WriteOnly) && ready.write(payload) == payload.size() && ready.commit();
                    if (!written) { finish(false); return; }
                    auto *stage = new QTimer(QCoreApplication::instance());
                    QObject::connect(stage, &QTimer::timeout, stage, [stage] {
                        const QString path = qEnvironmentVariable("QKM_UI_CAPTURE_STATE");
                        if (!QFileInfo::exists(path + QStringLiteral(".request"))) return;
                        stage->stop();
                        QkmMappingAdditionTestAccess::uiLocalizationAdvanced(QKeyMapper::getInstance());
                        QTimer::singleShot(500, QCoreApplication::instance(), [path] {
                            QkmMappingAdditionTestAccess::uiLocalizationWindows(QKeyMapper::getInstance(), result->uiLocalizationEvidence);
                            QSaveFile advanced(path + QStringLiteral(".advanced"));
                            const QByteArray data = QJsonDocument(result->uiLocalizationEvidence).toJson();
                            if (!advanced.open(QIODevice::WriteOnly) || advanced.write(data) != data.size() || !advanced.commit()) finish(false);
                        });
                    });
                    stage->start(50);
                    QTimer::singleShot(20000, QCoreApplication::instance(), [] {
                        finish(result->uiLocalizationEvidence.value(QStringLiteral("passed")).toBool());
                    });
                });
            });
            return;
        }
        if (guiMode.startsWith(QStringLiteral("common_comments"))) {
            result->commonCommentsEvidence = QkmMappingAdditionTestAccess::commonComments(QKeyMapper::getInstance(), guiMode);
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->commonCommentsEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("sequence_context150") || guiMode == QStringLiteral("sequence_release150")) {
            result->settingsGeneralEvidence = guiMode == QStringLiteral("sequence_context150")
                ? QkmMappingAdditionTestAccess::sequenceContext150(QKeyMapper::getInstance())
                : QkmMappingAdditionTestAccess::sequenceRelease150();
            QTimer::singleShot(500, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("pressed_state149")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::pressedState149(QKeyMapper::getInstance());
            QTimer::singleShot(500, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("phase2_sequence_history_preview")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::phase2SequenceHistoryPreview(QKeyMapper::getInstance());
            QTimer::singleShot(500, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_original_conflict_gui")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::mappingOriginalConflictGui(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_disabled_gui")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::mappingDisabledGui(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_edit_gui")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::mappingEditGui(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_remove_gui") || guiMode == QStringLiteral("settings_remove_shared")) {
            result->settingsGeneralEvidence = guiMode == QStringLiteral("settings_remove_gui")
                ? QkmMappingAdditionTestAccess::mappingRemovalGui(QKeyMapper::getInstance())
                : QkmMappingAdditionTestAccess::mappingRemovalShared(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_save_context") || guiMode == QStringLiteral("settings_prepared_save")
            || guiMode == QStringLiteral("settings_save_execution")
            || guiMode == QStringLiteral("settings_save_preview") || guiMode == QStringLiteral("settings_save_apply")) {
            QkmMappingAdditionTestAccess::startSaveContext(QKeyMapper::getInstance());
            return;
        }
        if (guiMode == QStringLiteral("settings_result_save") || guiMode == QStringLiteral("settings_result_cold")
            || guiMode == QStringLiteral("settings_save_gui")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::saveResult(QKeyMapper::getInstance(),
                guiMode.endsWith(QStringLiteral("_cold")), guiMode == QStringLiteral("settings_save_gui"));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_save_snapshot")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::saveSnapshot(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_save_dependencies")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::saveDependencies(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_payload_save") || guiMode == QStringLiteral("settings_payload_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::fullSavePayload(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_hotkey_save") || guiMode == QStringLiteral("settings_hotkey_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::hotKeyPreparation(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_prepare_save") || guiMode == QStringLiteral("settings_prepare_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::mappingPreparation(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_target_save") || guiMode == QStringLiteral("settings_target_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::saveTarget(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_rename_gui")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::renameSettingsGui(QKeyMapper::getInstance());
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_rename_ui_capture")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::renameUiCapture(QKeyMapper::getInstance());
            QTimer::singleShot(500, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("item_setup_mouse_speed_ui_capture")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::itemSetupMouseSpeedUiCapture(QKeyMapper::getInstance());
            QTimer::singleShot(500, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_options_save") || guiMode == QStringLiteral("settings_options_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::profileOptionSave(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_notification_save") || guiMode == QStringLiteral("settings_notification_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::notificationSave(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_common_save") || guiMode == QStringLiteral("settings_common_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::commonSave(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_match_save") || guiMode == QStringLiteral("settings_match_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::windowMatchSave(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_profile_save") || guiMode == QStringLiteral("settings_profile_cold")) {
            result->settingsGeneralEvidence = QkmMappingAdditionTestAccess::profileSave(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("settings_general_save") || guiMode == QStringLiteral("settings_table_save")
            || guiMode == QStringLiteral("settings_table_cold")) {
            result->settingsGeneralEvidence = guiMode == QStringLiteral("settings_table_cold")
                ? QkmMappingAdditionTestAccess::tableState(QKeyMapper::getInstance())
                : QkmMappingAdditionTestAccess::generalSave(QKeyMapper::getInstance(), guiMode == QStringLiteral("settings_table_save"));
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode.startsWith(QStringLiteral("settings_serialization"))) {
            result->settingsSerializationEvidence = QkmMappingAdditionTestAccess::serialization(
                QKeyMapper::getInstance(), guiMode.endsWith(QStringLiteral("_cold")));
            // Keep the process observable by the owned launcher before normal exit.
            QTimer::singleShot(2000, QCoreApplication::instance(), [] {
                finish(result->settingsSerializationEvidence.value(QStringLiteral("passed")).toBool());
            });
            return;
        }
        if (guiMode == QStringLiteral("mapping_config_equality")) {
            result->mappingEqualityEvidence = QkmMappingAdditionTestAccess::equality(QKeyMapper::getInstance());
            finish(result->mappingEqualityEvidence.value(QStringLiteral("passed")).toBool());
            return;
        }
#ifdef QKM_IBINPUT_OUTPUT_PROBE
        if (guiMode == QStringLiteral("fn_burst_stop_epoch_guard")) {
            runFnBurstStopEpochGuardTest(QKeyMapper::getInstance());
            return;
        }
#endif
        if (guiMode.startsWith(QStringLiteral("mapping_add_"))) {
            result->mappingAdditionEvidence = QkmMappingAdditionTestAccess::run(QKeyMapper::getInstance(), guiMode);
            finish(result->mappingAdditionEvidence.value(QStringLiteral("passed")).toBool());
            return;
        }
        auto *worker = QKeyMapper_Worker::getInstance();
        QMetaObject::invokeMethod(worker, [worker]() {
            const QString mode = qEnvironmentVariable("QKM_LIFECYCLE_CASE");
            if (mode == QStringLiteral("inactive_virtual_release")) {
                QMetaObject::invokeMethod(QCoreApplication::instance(), installInactiveVirtualReleaseTest, Qt::QueuedConnection);
                return;
            }
            if (mode == QStringLiteral("hold_source_context") || mode == QStringLiteral("unlock_source_context")) {
                installSourceContextTest(worker, mode == QStringLiteral("hold_source_context"));
                return;
            }
            if (mode == QStringLiteral("runtime_revision")) {
                installRuntimeRevisionTest(worker);
                return;
            }
            if (mode.startsWith(QStringLiteral("gui_stop_"))) {
                installGuiStopTest(worker, mode);
                return;
            }
#ifdef QKM_IBINPUT_OUTPUT_PROBE
            if (mode == QStringLiteral("burst_stop_epoch_release")) {
                installBurstStopEpochReleaseTest(worker);
                return;
            }
            if (mode == QStringLiteral("burst_stop_release_interval")) {
                installBurstStopReleaseIntervalTest(worker);
                return;
            }
            if (mode == QStringLiteral("burst_stop_multiinput_alias")) {
                installBurstStopMultiInputAliasTest(worker);
                return;
            }
            if (mode == QStringLiteral("ibinput_abc_switch_preserves_old_source")) {
                installIbInputAbcSwitchTest(worker);
                return;
            }
            if (mode == QStringLiteral("ibinput_defer_load_preserves_stop_action")
                || mode == QStringLiteral("ibinput_direct_switch_uses_old_source")) {
                installIbInputForegroundMatchTest(worker, mode);
                return;
            }
            if (mode.startsWith(QStringLiteral("ibinput_"))) {
                installIbInputLifecycleTest(worker, mode);
                return;
            }
#endif
            if (mode.startsWith(QStringLiteral("drain_"))) {
                installSendInputDrainTest(worker, mode);
                return;
            }
            if (mode.startsWith(QStringLiteral("burst_timer_"))) {
                installBurstTimerCleanupTest(worker, mode);
                return;
            }
            if (mode == QStringLiteral("owner_fence") || mode == QStringLiteral("owner_fence_cancel")) {
                installOwnerFenceTest(mode == QStringLiteral("owner_fence_cancel"));
                return;
            }
            if (mode == QStringLiteral("session_lock_queue")) {
                installSessionLockQueueTest(worker);
                return;
            }
            if (mode == QStringLiteral("queued_button") || mode == QStringLiteral("button_admission")) {
                installQueuedButtonTest(worker, mode == QStringLiteral("button_admission"));
                return;
            }
            if (mode == QStringLiteral("lifecycle_dispatch") || mode == QStringLiteral("lifecycle_discard")) {
                installQueuedLifecycleWorkTest(worker, mode == QStringLiteral("lifecycle_discard"));
                return;
            }
            if (mode == QStringLiteral("idle_input_tracking") || mode == QStringLiteral("closed_input_tracking")) {
                QMetaObject::invokeMethod(QCoreApplication::instance(), [mode] {
                    auto *mapper = QKeyMapper::getInstance();
                    const auto previousStatus = mapper->m_KeyMapStatus;
                    const int previousTab = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
                    const QString rawKey = QStringLiteral("A@0");
                    const QString pureKey = QStringLiteral("A");
                    if (!QKeyMapper::isInitialized() || previousStatus != QKeyMapper::KEYMAP_IDLE
                        || QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() != HOOKPROC_STATE_STOPPED
                        || !QKeyMapper_Worker::pressedRealKeysList.isEmpty()
                        || !QKeyMapper_Worker::pressedMultiKeyboardVKeyCodeList[0].isEmpty()
                        || QKeyMapper::s_MappingStartKeyString.contains(pureKey)
                        || QKeyMapper::s_MappingStopKeyString.contains(pureKey)
                        || QKeyMapper::s_WindowSwitchKeyString.contains(pureKey)) {
                        finish(false);
                        return;
                    }
                    const auto observation = QObject::connect(mapper,
                        &QKeyMapper::updateKeyLineEditWithRealKeyListChanged_Signal, mapper,
                        [pureKey](const QString &key, int) {
                            result->passed = result->passed && key == pureKey;
                            result->inputProducerTrace.append(QString::number(InputProducerWorkItem::outstanding()));
                        }, Qt::DirectConnection);
                    // Run on the GUI owner lane so the synthetic missing Tab cannot leak into UI work.
                    const bool closed = mode == QStringLiteral("closed_input_tracking");
                    const QList<QKeyMapper::KeyMapStatus> states = closed
                        ? QList<QKeyMapper::KeyMapStatus>{QKeyMapper::KEYMAP_STOPPING}
                        : QList<QKeyMapper::KeyMapStatus>{QKeyMapper::KEYMAP_IDLE, QKeyMapper::KEYMAP_CHECKING};
                    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(closed);
                    if (closed) { QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED); }
                    for (auto status : states) {
                        mapper->m_KeyMapStatus = status;
                        QKeyMapper::s_KeyMappingTabWidgetCurrentIndex = -1;
                        const int down = QKeyMapper_Worker::InterceptionKeyboardHookProc(0x1e, KEY_DOWN, 0, false, false, 0);
                        result->passed = result->passed && InputProducerWorkItem::outstanding() == 0;
                        if (QKeyMapper_Worker::pressedRealKeysList.contains(rawKey)
                            && QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.contains(pureKey)
                            && QKeyMapper_Worker::pressedMultiKeyboardVKeyCodeList[0].contains(0x41)) {
                            ++result->callbackDownsTracked;
                        }
                        const int up = QKeyMapper_Worker::InterceptionKeyboardHookProc(0x1e, KEY_UP, 0, false, false, 0);
                        result->passed = result->passed && InputProducerWorkItem::outstanding() == 0;
                        if (!QKeyMapper_Worker::pressedRealKeysList.contains(rawKey)
                            && !QKeyMapper_Worker::pressedRealKeysListRemoveMultiInput.contains(pureKey)
                            && !QKeyMapper_Worker::pressedMultiKeyboardVKeyCodeList[0].contains(0x41)) {
                            ++result->callbackUpsTracked;
                        }
                        result->passed = result->passed && down == INTERCEPTION_RETURN_NORMALSEND
                            && up == INTERCEPTION_RETURN_NORMALSEND;
                        ++result->idleStatesChecked;
                    }
                    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
                    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
                    QKeyMapper::s_KeyMappingTabWidgetCurrentIndex = previousTab;
                    mapper->m_KeyMapStatus = previousStatus;
                    QObject::disconnect(observation);
                    finish(result->passed && result->idleStatesChecked == states.size()
                        && result->callbackDownsTracked == states.size() && result->callbackUpsTracked == states.size()
                        && result->inputProducerTrace == (closed ? QStringList{}
                            : QStringList{QStringLiteral("1"), QStringLiteral("1")})
                        && SendInputWorkItem::outstanding() == 0);
                }, Qt::QueuedConnection);
                return;
            }
            if (mode == QStringLiteral("queued_stop_action") || mode == QStringLiteral("queued_admission")
                || mode == QStringLiteral("discard_dispatch")) {
                installQueuedStopActionTest(worker, mode);
                return;
            }
            if (mode.startsWith(QStringLiteral("repeat_"))) {
                installRepeatTest(worker, mode);
                return;
            }
            if (mode == QStringLiteral("direct_task_gate")) {
                result->sourceGateBefore = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
                auto *task = new SendInputTask(-1, {QStringLiteral("QkmProbeNoOp")}, KEY_DOWN,
                    QStringLiteral("QkmDirect"), SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL);
                result->workAtSubmission = SendInputWorkItem::outstanding();
                result->sourceGateAfter = QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved();
                delete task;
                SendInputTask::clearSendInputTaskControllerMap();
                result->workAfterJoin = SendInputWorkItem::outstanding();
                finish(!result->sourceGateBefore && result->sourceGateAfter && result->workAtSubmission == 1
                    && result->workAfterJoin == 0 && QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved());
                return;
            }
            const bool paused = mode.startsWith(QStringLiteral("pause"))
                || mode == QStringLiteral("exit_pause") || mode.startsWith(QStringLiteral("break"));
            const QString original = paused ? QStringLiteral("QkmProbe:KeySequence2") : QStringLiteral("QkmProbe");
            const QStringList keys{paused ? QStringLiteral("QkmProbeNoOp") : QStringLiteral("QkmProbeNoOp⏱5000")};
            auto *task = new ObservedTask(keys, KEY_DOWN, original);
            auto &controller = SendInputTask::s_SendInputTaskControllerMap[task->m_real_originalkey];
            if (paused) {
                controller.task_pause_state->storeRelease(1);
                QKeyMapper_Worker::s_runningKeySequenceOrikeyList.append(QStringLiteral("QkmProbe"));
            }
            controller.task_threadpool->start(task);
            auto *timer = new QTimer(worker);
            QObject::connect(timer, &QTimer::timeout, worker, [worker, timer, mode, paused, original, keys, attempts = 0]() mutable {
                auto &current = SendInputTask::s_SendInputTaskControllerMap[QStringLiteral("QkmProbe")];
                ++attempts;
                if ((paused && current.task_pause_state->loadAcquire() != 2)
                    || (!paused && (attempts < 5 || result->downStarted.loadAcquire() == 0))) {
                    if (attempts > 250) { timer->stop(); finish(false); }
                    return;
                }
                timer->stop();
                timer->deleteLater();
                result->activeAtCleanup = current.task_threadpool->activeThreadCount();
                result->pauseAtCleanup = current.task_pause_state->loadAcquire();
                result->passed = result->passed && result->activeAtCleanup == 1;
                QElapsedTimer elapsed;
                elapsed.start();
                if (mode.startsWith(QStringLiteral("exit"))) {
                    finish(true);
                    return;
                }
                if (mode == QStringLiteral("borrowers")) {
#ifdef LOGOUT_TOFILE
                    // Diagnostic disk logging is not a Release performance benchmark; the runner has a watchdog.
                    constexpr int joinTimeout = -1;
#else
                    constexpr int joinTimeout = 1000;
#endif
                    QThreadPool borrowers;
                    QSemaphore started;
                    borrowers.start([worker, original, &started]() {
                        QStringList input{QStringLiteral("QkmProbeNoOp")};
                        QString key = original;
                        started.release();
                        for (int count = 0; count < 500; ++count) {
                            worker->emit_sendInputKeysSignal_Wrapper(-1, input, KEY_DOWN, key, SENDMODE_NORMAL);
                            result->borrowerCalls.fetchAndAddRelaxed(1);
                        }
                    });
                    result->passed = result->passed && started.tryAcquire(1, 1000);
                    SendInputTask::clearSendInputTaskControllerMap();
                    result->passed = result->passed && borrowers.waitForDone(joinTimeout)
                        && result->borrowerCalls.loadAcquire() == 500;
                } else if (mode == QStringLiteral("clear_queue")) {
                    submit({QStringLiteral("QkmProbeQueuedNoOp")}, KEY_DOWN, original);
                    result->workAtSubmission = SendInputWorkItem::outstanding();
                    current.task_threadpool->clear();
                    result->workAfterQueueClear = SendInputWorkItem::outstanding();
                    result->passed = result->passed && result->workAtSubmission == 2
                        && result->workAfterQueueClear == 1;
                    SendInputTask::clearSendInputTaskControllerMap();
                    result->workAfterJoin = SendInputWorkItem::outstanding();
                    result->passed = result->passed && result->workAfterJoin == 0;
                } else if (mode == QStringLiteral("queue_keyup")) {
                    submit({QStringLiteral("QkmProbeQueuedNoOp")}, KEY_DOWN, original);
                    submit(keys, KEY_UP, original);
                    SendInputTask::clearSendInputTaskControllerMap();
                    result->passed = result->passed && result->cancelledDown.loadAcquire() == 1
                        && result->upStarted.loadAcquire() == 1 && result->upFinished.loadAcquire() == 1;
                } else if (mode == QStringLiteral("pause_continue")) {
                    QKeyMapper_Worker::continueRunningKeySequence(QStringLiteral("QkmProbe"));
                    result->passed = result->passed && current.task_threadpool->waitForDone(1000);
                    SendInputTask::clearSendInputTaskControllerMap();
                } else if (mode.startsWith(QStringLiteral("break"))) {
                    if (mode == QStringLiteral("break_one")) {
                        QKeyMapper_Worker::breakRunningKeySequence(QStringLiteral("QkmProbe"));
                    } else {
                        QKeyMapper_Worker::breakAllRunningKeySequence();
                    }
                    result->passed = result->passed && current.task_threadpool->waitForDone(1000);
                    SendInputTask::clearSendInputTaskControllerMap();
                } else if (mode == QStringLiteral("stop") || mode == QStringLiteral("restart")) {
                    if (mode == QStringLiteral("stop")) { worker->setWorkerKeyUnHook(); }
                    else { worker->setKeyMappingRestart(QkmIbInputClient::instance().requestRun()); }
                    for (auto &entry : SendInputTask::s_SendInputTaskControllerMap) {
                        result->passed = result->passed && entry.task_threadpool->waitForDone(1000);
                    }
                    SendInputTask::clearSendInputTaskControllerMap();
                } else {
                    SendInputTask::clearSendInputTaskControllerMap();
                    if (mode == QStringLiteral("cancel_reset")) {
                        submit({QStringLiteral("QkmProbeNoOp")}, KEY_DOWN, QStringLiteral("QkmProbe"));
                        submit({QStringLiteral("QkmProbeNoOp")}, KEY_UP, QStringLiteral("QkmProbe"));
                        auto &fresh = SendInputTask::s_SendInputTaskControllerMap[QStringLiteral("QkmProbe")];
                        result->passed = result->passed && fresh.task_stopping.loadAcquire() == 0
                            && fresh.task_threadpool->waitForDone(1000);
                        SendInputTask::clearSendInputTaskControllerMap();
                    } else if (mode == QStringLiteral("admission")) {
                        result->passed = result->passed && QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);
                        worker->onSendInputKeys(-1, keys, KEY_DOWN, QStringLiteral("QkmLate"), SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, nullptr, 0);
                        worker->onSendInputKeys(-1, keys, KEY_UP, QStringLiteral("QkmLate"), SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, nullptr, 0);
                    }
                }
                result->cleanupMs = elapsed.elapsed();
#ifndef LOGOUT_TOFILE
                result->passed = result->passed && result->cleanupMs < 1500;
#endif
                result->passed = result->passed && SendInputTask::s_SendInputTaskControllerMap.isEmpty()
                    && result->downStarted.loadAcquire() == result->downFinished.loadAcquire();
                finish(result->passed);
            });
            timer->start(20);
        }, Qt::QueuedConnection);
    });
}
}

QJsonObject QkmMappingAdditionTestAccess::run(QKeyMapper *mapper, const QString &mode)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
    auto *original = mapper->findChild<QComboBox *>(QStringLiteral("orikeyComboBox"));
    auto *mapping = mapper->findChild<QComboBox *>(QStringLiteral("mapkeyComboBox"));
    auto *record = mapper->findChild<QLineEdit *>(QStringLiteral("originalKeyRecordLineEdit"));
    auto *add = mapper->findChild<QPushButton *>(QStringLiteral("addmapdataButton"));
    if (!tabs || !original || !mapping || !record || !add || !mapper->m_MappingAdvancedDialog) {
        return {{QStringLiteral("passed"), false}, {QStringLiteral("reason"), QStringLiteral("Missing GUI fixture controls")}};
    }
    const bool plain = mode == QStringLiteral("mapping_add_plain");
    const bool setup = mode == QStringLiteral("mapping_add_setup");
    mapper->m_MappingAdvancedDialog->setCommonMappingTableEnabled(!plain);
    mapper->updateCommonMappingTabVisibility();
    if (!plain && !mapper->addTabToKeyMappingTabWidget(QStringLiteral("Map67Other"), false)) {
        return {{QStringLiteral("passed"), false}, {QStringLiteral("reason"), QStringLiteral("Cannot create second fixture Tab")}};
    }
    const int normalIndex = QKeyMapper::firstNormalMappingTabIndex();
    const int commonIndex = QKeyMapper::findCommonMappingTabIndex();
    if (normalIndex < 0 || (!plain && commonIndex < 0)) {
        return {{QStringLiteral("passed"), false}, {QStringLiteral("reason"), QStringLiteral("Missing fixture source")}};
    }
    QList<QList<MAP_KEYDATA>> seed;
    for (int index = 0; index < QKeyMapper::s_KeyMappingTabInfoList.size(); ++index) {
        auto &tab = QKeyMapper::s_KeyMappingTabInfoList[index];
        tab.KeyMappingData->clear();
        if (!QKeyMapper::isCommonMappingTabIndex(index)) {
            tab.IncludeCommonMappingTable = !plain;
            tab.CommonMappingCollapsed = false;
            tab.KeyMappingData->append(mapper->createDefaultKeyMappingData(
                plain || setup ? QStringLiteral("C") : QStringLiteral("A"), QStringLiteral("D"), false));
        } else if (setup) {
            tab.KeyMappingData->append(mapper->createDefaultKeyMappingData(QStringLiteral("Z"), QStringLiteral("E"), false));
        }
        seed.append(*tab.KeyMappingData);
    }
    const int target = plain || setup ? normalIndex : commonIndex;
    const auto reset = [&] {
        mapper->closeItemSetupDialog();
        for (int index = 0; index < seed.size(); ++index) { *QKeyMapper::s_KeyMappingTabInfoList.at(index).KeyMappingData = seed.at(index); }
        mapper->forceSwitchKeyMappingTabWidgetIndex(target);
        mapper->refreshTabsForSourceTabChange(target);
        mapper->clearSaveSettingDirty();
    };
    reset();
    const auto snapshot = [&] {
        QJsonArray sources;
        for (const auto &tab : std::as_const(QKeyMapper::s_KeyMappingTabInfoList)) {
            QJsonArray rows;
            for (const auto &entry : *tab.KeyMappingData) {
                rows.append(QJsonObject{{QStringLiteral("code"), QKeyMapper::generateMappingCode(entry)},
                    {QStringLiteral("pure_original"), QJsonArray::fromStringList(entry.Pure_OriginalKeys)},
                    {QStringLiteral("pure_mapping"), QJsonArray::fromStringList(entry.Pure_MappingKeys)},
                    {QStringLiteral("pure_key_up"), QJsonArray::fromStringList(entry.Pure_MappingKeys_KeyUp)},
                    {QStringLiteral("lock"), int(entry.LockState)}});
            }
            sources.append(QJsonObject{{QStringLiteral("name"), tab.TabInternalName}, {QStringLiteral("rows"), rows}});
        }
        return QJsonObject{{QStringLiteral("sources"), sources}, {QStringLiteral("dirty"), mapper->m_SaveSettingDirty},
            {QStringLiteral("display_rows"), mapper->m_KeyMappingDataTable->rowCount()},
            {QStringLiteral("current_row"), mapper->m_KeyMappingDataTable->currentRow()}};
    };
    QFile ini(QString::fromLatin1(CONFIG_FILENAME));
    const auto disk = [&] { if (!ini.open(QIODevice::ReadOnly)) return QByteArray(); const auto bytes = ini.readAll(); ini.close(); return bytes; };
    const auto beforeDisk = disk();
    check(!beforeDisk.isEmpty(), "owned fixture INI is readable");
    check(mapper->mappingAdditionAllowed(target), "GUI lane is idle and cleanup complete");
    int notifications = 0;
    const auto observer = QObject::connect(mapper, &QKeyMapper::keyMappingTableItemCheckStateChanged_Signal,
        mapper, [&](int, int, bool) { ++notifications; });
    const auto disconnect = qScopeGuard([=] { QObject::disconnect(observer); });
    const auto prepare = [&] { return mapper->prepareMappingAddition(target, QKeyMapper::KeyMappingDataList->size(),
        QStringLiteral("A"), QStringLiteral("B")); };
    const auto before = snapshot();
    const auto plan = prepare();
    check(plan.ok() && snapshot() == before && notifications == 0 && disk() == beforeDisk,
        "pure analysis leaves all source fields, derived values, dirty, view, notifications and disk unchanged");
    // Combo values are fixture preconditions; adding is driven only by Qt mouse events.
    original->setCurrentText(QStringLiteral("A"));
    mapping->setCurrentText(QStringLiteral("B"));
    record->clear();
    if (plain) {
        clickMappingButton(add);
        check(QKeyMapper::KeyMappingDataList->size() == 2 && mapper->m_SaveSettingDirty, "GUI added one dirty row");
        if (QKeyMapper::KeyMappingDataList->size() == 2) {
            const auto row = QKeyMapper::KeyMappingDataList->last();
            check(row.Original_Key == QStringLiteral("A") && row.Mapping_Keys == QStringList{QStringLiteral("B")}
                && row.MappingKeys_KeyUp == row.Mapping_Keys && row.Pure_OriginalKeys == QStringList{QStringLiteral("A")}
                && row.Pure_MappingKeys == row.Mapping_Keys && row.Pure_MappingKeys_KeyUp == row.Mapping_Keys
                && !row.Disabled && !row.Burst && !row.Lock && row.RepeatMode == REPEAT_MODE_NONE
                && row.SendTiming == SENDTIMING_NORMAL, "independent ordinary-row and derived-state expectations");
        }
        const auto gui = snapshot();
        reset();
        check(mapper->commitMappingAddition(prepare(), true).isValid && snapshot() == gui,
            "shared commit matches independent GUI-event result including full serialized and derived fields");
        reset();
        const auto insertion = mapper->prepareMappingAddition(target, 0, QStringLiteral("A"), QStringLiteral("B"));
        check(insertion.ok() && mapper->commitMappingAddition(insertion, true).isValid
            && QKeyMapper::KeyMappingDataList->first().Original_Key == QStringLiteral("A")
            && QKeyMapper::KeyMappingDataList->last().Original_Key == QStringLiteral("C")
            && mapper->m_KeyMappingDataTable->currentRow() == 0, "explicit insertion ignores ambient selection");
        reset();
        check(!mapper->prepareMappingAddition(target, 0, QStringLiteral("QkmInvalidOriginal"), QStringLiteral("B")).ok()
            && !mapper->prepareMappingAddition(target, 0, QStringLiteral("A"), QStringLiteral("B»")).ok()
            && !mapper->prepareMappingAddition(target, -1, QStringLiteral("A"), QStringLiteral("B")).ok()
            && snapshot() == before, "invalid keys, empty sequence segment and insertion bounds do not change data");
        for (const auto &keys : {qMakePair(QStringLiteral("A+B"), QStringLiteral("C+D")),
            qMakePair(QStringLiteral("A⏲200"), QStringLiteral("B⏱20")),
            qMakePair(QStringLiteral("A✖300"), QStringLiteral("B»C")),
            qMakePair(QStringLiteral("SendOnMappingStop"), QStringLiteral("E"))}) {
            reset();
            const auto parsed = mapper->prepareMappingAddition(target, 1, keys.first, keys.second);
            check(parsed.ok() && mapper->commitMappingAddition(parsed, true).isValid
                && QKeyMapper::KeyMappingDataList->last().Original_Key == keys.first
                && QKeyMapper::KeyMappingDataList->last().Mapping_Keys.join(QStringLiteral("»")) == keys.second,
                "shared parser retains combinations, time suffixes, sequences and stop-action keys");
        }
    } else if (mode == QStringLiteral("mapping_add_conflicts")) {
        check(plan.disableRows.size() == 2 && !plan.confirmationMessage.isEmpty(), "two normal-source conflicts are explicit");
        const auto guiChoice = [&](QMessageBox::StandardButton choice) {
            int replies = 0;
            QTimer answer;
            QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box || !box->button(choice)) return;
                answer.stop();
                ++replies;
                clickMappingButton(box->button(choice));
            });
            answer.start(10);
            clickMappingButton(add);
            answer.stop();
            return replies == 1;
        };
        check(guiChoice(QMessageBox::No) && snapshot() == before && notifications == 0, "GUI conflict cancellation is a zero-change operation");
        check(!mapper->commitMappingAddition(plan, false).isValid && snapshot() == before && notifications == 0,
            "shared commit refuses unconfirmed conflicts without partial disables");
        check(guiChoice(QMessageBox::Yes), "GUI conflict confirmation is handled through its modal button");
        const auto gui = snapshot();
        check(QKeyMapper::KeyMappingDataList->size() == 1 && !QKeyMapper::KeyMappingDataList->first().Disabled
            && notifications == 2 && mapper->m_SaveSettingDirty, "GUI common addition applies both conflict disables");
        for (const auto &row : plan.disableRows) {
            check(QKeyMapper::s_KeyMappingTabInfoList.at(row.first).KeyMappingData->at(row.second).Disabled,
                "conflicting normal row is disabled");
        }
        reset(); notifications = 0;
        check(mapper->commitMappingAddition(prepare(), true).isValid && snapshot() == gui && notifications == 2,
            "shared conflict commit matches full GUI result and notifications");
    } else if (mode == QStringLiteral("mapping_add_guards")) {
        for (auto state : {QKeyMapper::KEYMAP_CHECKING, QKeyMapper::KEYMAP_MAPPING_GLOBAL,
            QKeyMapper::KEYMAP_MAPPING_MATCHED, QKeyMapper::KEYMAP_STOPPING}) {
            const QScopedValueRollback<decltype(mapper->m_KeyMapStatus)> status(mapper->m_KeyMapStatus, state);
            check(!prepare().ok() && !mapper->commitMappingAddition(plan, true).isValid
                && snapshot() == before && notifications == 0, "non-idle state rejects analysis and commit without partial changes");
            clickMappingButton(add);
            check(snapshot() == before && notifications == 0, "GUI events cannot bypass the shared non-idle guard");
        }
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(true);
        check(!prepare().ok() && !mapper->commitMappingAddition(plan, true).isValid && snapshot() == before,
            "Worker stopped alone does not bypass cleanup admission");
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        {
            InputProducerWorkItem producer;
            check(!prepare().ok() && !mapper->commitMappingAddition(plan, true).isValid && snapshot() == before,
                "active producer prevents partial source modification");
        }
        {
            const QScopedValueRollback<bool> loading(mapper->m_MappingSourceLoading, true);
            check(!prepare().ok() && !mapper->commitMappingAddition(plan, true).isValid && snapshot() == before,
                "load in progress refuses edits");
        }
        check(mapper->mappingAdditionAllowed(target), "guard is restored after temporary blocking conditions");
    } else if (mode == QStringLiteral("mapping_add_stale")) {
        {
            const QScopedValueRollback<quint64> generation(mapper->m_MappingLoadGeneration, mapper->m_MappingLoadGeneration + 1);
            check(!mapper->commitMappingAddition(plan, true).isValid && snapshot() == before, "changed load generation rejects the old decision");
        }
        {
            const QScopedValueRollback<quint64> epoch(mapper->m_AutomationSourceEpoch, mapper->m_AutomationSourceEpoch + 1);
            check(!mapper->commitMappingAddition(plan, true).isValid && snapshot() == before, "changed source structure rejects the old decision");
        }
        // Keep the epoch unchanged so recomputed conflict decisions must reject this edit themselves.
        QKeyMapper::s_KeyMappingTabInfoList[normalIndex].KeyMappingData->first().Original_Key = QStringLiteral("F1");
        const auto changed = snapshot();
        check(!mapper->commitMappingAddition(plan, true).isValid && snapshot() == changed && notifications == 0,
            "changed conflicts are refused before disabling any remaining row");
        reset();
        const auto tabPlan = prepare();
        mapper->forceSwitchKeyMappingTabWidgetIndex(normalIndex);
        const auto otherTab = snapshot();
        check(tabPlan.ok() && !mapper->commitMappingAddition(tabPlan, true).isValid && snapshot() == otherTab,
            "changing the current GUI target rejects the old decision without modifying either source");
        reset();
        const auto runtimePlan = prepare();
        QKeyMapper_Worker::s_SourceReadAccess.observeRuntimeLifecycle();
        check(runtimePlan.ok() && !mapper->commitMappingAddition(runtimePlan, true).isValid && snapshot() == before,
            "runtime activity invalidates the old decision even when GUI is idle again");
    } else if (setup) {
        mapper->addFixedDefaultMappingAndOpenSetup();
        check(QKeyMapper::KeyMappingDataList->size() == 2 && mapper->m_ItemSetupDialog->isVisible()
            && mapper->m_ItemSetupDialog->getTabIndex() == normalIndex && mapper->m_ItemSetupDialog->getItemRow() == 1
            && QKeyMapper::KeyMappingDataList->at(1).Original_Key == QStringLiteral("A")
            && QKeyMapper::KeyMappingDataList->at(1).Mapping_Keys == QStringList{QStringLiteral("A")}
            && mapper->m_KeyMappingDataTable->rowCount() > QKeyMapper::KeyMappingDataList->size(),
            "fixed GUI adapter opens the new local A row, not the appended Common row");
        mapper->closeItemSetupDialog();
    }
    check(disk() == beforeDisk, "no analysis or memory commit silently persists other drafts");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("notifications"), notifications}, {QStringLiteral("desktop_input"), false},
        {QStringLiteral("formal_mcp"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::equality(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    MAP_KEYDATA base = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
    base.FloatingButton_SyncGroupId = 7;
    auto changed = base;
    changed.FloatingButton_SyncGroupId = 8;
    check(!(base == changed) && !(changed == base), "sync-group-only configuration change is unequal");
    check(!(QList<MAP_KEYDATA>{base} == QList<MAP_KEYDATA>{changed}), "Qt list equality includes the row sync group");
    check(QKeyMapper::generateMappingCode(base) != QKeyMapper::generateMappingCode(changed),
        "existing mapping serialization includes the sync group independently of equality");
    changed = base; changed.Pure_OriginalKeys.append(QStringLiteral("C"));
    check(base == changed && changed == base, "pure original list stays outside configuration equality");
    changed = base; changed.Pure_MappingKeys.append(QStringLiteral("D"));
    check(base == changed && changed == base, "pure mapping list stays outside configuration equality");
    changed = base; changed.Pure_MappingKeys_KeyUp.append(QStringLiteral("E"));
    check(base == changed && changed == base, "pure key-up list stays outside configuration equality");
    changed = base; changed.LockState = LOCK_STATE_LOCKON;
    check(base == changed && changed == base, "runtime lock state stays outside configuration equality");
    changed = base; changed.Note = QStringLiteral("configuration change");
    check(!(base == changed), "existing note configuration change is still unequal");
    changed = base; changed.Mapping_Keys = QStringList{QStringLiteral("C")};
    check(!(base == changed), "existing mapping configuration change is still unequal");
    const int normal = QKeyMapper::firstNormalMappingTabIndex();
    if (normal < 0) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    mapper->forceSwitchKeyMappingTabWidgetIndex(normal);
    *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{base};
    mapper->refreshTabsForSourceTabChange(normal);
    mapper->clearSaveSettingDirty();
    mapper->showItemSetupDialog(normal, 0);
    mapper->m_ItemSetupDialog->refreshFromCurrentItem();
    check(QKeyMapper::KeyMappingDataList->first() == base && !mapper->m_SaveSettingDirty,
        "opening and refreshing the item editor does not dirty an unchanged valid row");
    auto *floating = mapper->m_ItemSetupDialog->findChild<QFloatingButtonSetupDialog *>();
    if (!floating) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    floating->setItemRow(0);
    floating->show();
    floating->refreshFromCurrentItem();
    check(QKeyMapper::KeyMappingDataList->first() == base && !mapper->m_SaveSettingDirty,
        "opening and refreshing floating settings preserves the configuration");
    QSpinBox *group = nullptr;
    int matches = 0;
    for (auto *spin : floating->findChildren<QSpinBox *>()) {
        if (spin->minimum() == FLOATINGBUTTON_SYNCGROUPID_MIN && spin->maximum() == FLOATINGBUTTON_SYNCGROUPID_MAX
            && !spin->specialValueText().isEmpty()) { group = spin; ++matches; }
    }
    auto *buttons = floating->findChild<QDialogButtonBox *>();
    QAbstractButton *apply = nullptr, *revert = nullptr;
    if (buttons) {
        for (auto *button : buttons->buttons()) {
            if (buttons->buttonRole(button) == QDialogButtonBox::ApplyRole) apply = button;
            if (buttons->buttonRole(button) == QDialogButtonBox::ResetRole) revert = button;
        }
    }
    check(matches == 1 && group && apply && revert, "sync group and Apply/Revert controls are identified unambiguously");
    if (matches == 1 && group && apply && revert) {
        group->stepUp();
        QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
        check(QKeyMapper::KeyMappingDataList->first().FloatingButton_SyncGroupId == 8 && mapper->m_SaveSettingDirty,
            "group editing reaches actual configuration and dirty handling");
        clickMappingButton(apply);
        const MAP_KEYDATA applied = QKeyMapper::KeyMappingDataList->first();
        group->stepUp();
        check(QKeyMapper::KeyMappingDataList->first().FloatingButton_SyncGroupId == 9,
            "subsequent group edit remains live before revert");
        clickMappingButton(revert);
        QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
        check(group->value() == 8 && QKeyMapper::KeyMappingDataList->first() == applied,
            "Revert restores the last Apply snapshot including its sync group");
    }
    floating->close();
    mapper->clearSaveSettingDirty();
    mapper->m_ItemSetupDialog->refreshFromCurrentItem();
    check(!mapper->m_SaveSettingDirty, "refreshing after group Apply/Revert does not invent another edit");
    mapper->closeItemSetupDialog();

    // Stage 1A: per-mapping mouse move speed override (equality, KMC1, source-row options, snapshot, QItemSetupDialog, export/import, INI/Common).
    {
        MAP_KEYDATA speedRow = mapper->createDefaultKeyMappingData(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), false);
        speedRow.Key2Mouse_XSpeed = 8;
        speedRow.Key2Mouse_YSpeed = 4;
        MAP_KEYDATA speedRowDiff = speedRow;
        speedRowDiff.Key2Mouse_YSpeed = 5;
        check(!(speedRow == speedRowDiff), "Key2Mouse speed override change is detected by MAP_KEYDATA equality");

        // KMC1 round-trip, legacy KMC1 missing-field preservation, explicit 0 reset, and out-of-range rejection.
        const QString fullKmc = QKeyMapper::generateMappingCode(speedRow);
        check(fullKmc.contains(QStringLiteral("KeyMapData_Key2Mouse_XSpeed=8"))
            && fullKmc.contains(QStringLiteral("KeyMapData_Key2Mouse_YSpeed=4")),
            "KMC1 serialization includes Key2Mouse speed overrides");
        MAP_KEYDATA kmcTarget = mapper->createDefaultKeyMappingData(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), false);
        const auto fullApply = QKeyMapper::applyMappingCode(fullKmc, kmcTarget, kmcTarget);
        check(fullApply.success && kmcTarget.Key2Mouse_XSpeed == 8 && kmcTarget.Key2Mouse_YSpeed == 4,
            "KMC1 apply restores Key2Mouse speed overrides");

        // Legacy KMC1 without speed fields preserves existing row overrides.
        QStringList legacyParts = fullKmc.split(QLatin1Char(';'));
        legacyParts.erase(std::remove_if(legacyParts.begin(), legacyParts.end(), [](const QString &part) {
            return part.startsWith(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED) + QLatin1Char('='))
                || part.startsWith(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED) + QLatin1Char('='));
        }), legacyParts.end());
        MAP_KEYDATA legacyTarget = speedRow;
        const auto legacyApply = QKeyMapper::applyMappingCode(legacyParts.join(QLatin1Char(';')), legacyTarget, legacyTarget);
        check(legacyApply.success && legacyTarget.Key2Mouse_XSpeed == 8 && legacyTarget.Key2Mouse_YSpeed == 4,
            "legacy KMC1 missing speed fields preserves existing row overrides");

        // Explicit 0 clears back to Follow Profile (0).
        MAP_KEYDATA resetTarget = speedRow;
        const auto resetApply = QKeyMapper::applyMappingCode(
            QStringLiteral("KMC1;KeyMapData_Key2Mouse_XSpeed=0;KeyMapData_Key2Mouse_YSpeed=0"), resetTarget, resetTarget);
        check(resetApply.success && resetTarget.Key2Mouse_XSpeed == 0 && resetTarget.Key2Mouse_YSpeed == 0,
            "KMC1 explicit 0 resets speed override to follow profile");

        // Out-of-range speed rejected without mutating target.
        MAP_KEYDATA invalidTarget = speedRow;
        const auto negApply = QKeyMapper::applyMappingCode(QStringLiteral("KMC1;KeyMapData_Key2Mouse_XSpeed=-1"), invalidTarget, invalidTarget);
        const auto highApply = QKeyMapper::applyMappingCode(QStringLiteral("KMC1;KeyMapData_Key2Mouse_YSpeed=100"), invalidTarget, invalidTarget);
        check(!negApply.success && !highApply.success && invalidTarget.Key2Mouse_XSpeed == 8 && invalidTarget.Key2Mouse_YSpeed == 4,
            "KMC1 rejects out-of-range Key2Mouse speed values");

        // setMappingSourceRowAdvancedOptions tri-state + automation source snapshot + QItemSetupDialog UI controls.
        MAP_KEYDATA plainRow = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
        MAP_KEYDATA joyRow = mapper->createDefaultKeyMappingData(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), false);
        joyRow.Key2Mouse_XSpeed = 13;
        joyRow.Key2Mouse_YSpeed = 17;
        *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{plainRow, speedRow, joyRow};
        mapper->refreshTabsForSourceTabChange(normal);

        check(mapper->setMappingSourceRowAdvancedOptions(1, std::nullopt, std::nullopt, std::nullopt, 15, std::nullopt)
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 15
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4,
            "setMappingSourceRowAdvancedOptions updates X while preserving omitted Y");
        check(mapper->setMappingSourceRowAdvancedOptions(1, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt)
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 0
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4,
            "setMappingSourceRowAdvancedOptions explicit 0 resets X to follow profile while preserving Y");
        check(!mapper->setMappingSourceRowAdvancedOptions(1, std::nullopt, std::nullopt, std::nullopt, -1, std::nullopt)
            && !mapper->setMappingSourceRowAdvancedOptions(1, std::nullopt, std::nullopt, std::nullopt, std::nullopt, 100),
            "setMappingSourceRowAdvancedOptions rejects out-of-range speed overrides");

        QString snapError;
        const QJsonObject snap = mapper->collectAutomationSourceSnapshot(snapError);
        bool snapshotHasSpeedFields = false;
        if (snapError.isEmpty()) {
            for (const QJsonValue &srcVal : snap.value(QStringLiteral("sources")).toArray()) {
                const QJsonArray rowsArr = srcVal.toObject().value(QStringLiteral("rows")).toArray();
                if (rowsArr.size() == 3) {
                    const QJsonObject f1 = rowsArr.at(1).toObject().value(QStringLiteral("fields")).toObject();
                    const QJsonObject f2 = rowsArr.at(2).toObject().value(QStringLiteral("fields")).toObject();
                    if (f1.value(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED)).toInt(-1) == 0
                        && f1.value(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED)).toInt(-1) == 4
                        && f2.value(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED)).toInt(-1) == 13
                        && f2.value(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED)).toInt(-1) == 17) {
                        snapshotHasSpeedFields = true;
                        break;
                    }
                }
            }
        }
        check(snapshotHasSpeedFields, "automation source snapshot exposes Key2Mouse_XSpeed and Key2Mouse_YSpeed");

        // QItemSetupDialog enable/disable, no-dirty refresh, and spinbox editing.
        auto *xSpin = mapper->m_ItemSetupDialog->findChild<QSpinBox *>(QStringLiteral("key2MouseXSpeedSpinBox"));
        auto *ySpin = mapper->m_ItemSetupDialog->findChild<QSpinBox *>(QStringLiteral("key2MouseYSpeedSpinBox"));
        check(xSpin != nullptr && ySpin != nullptr, "QItemSetupDialog exposes mouse speed spinboxes");
        if (xSpin && ySpin) {
            mapper->clearSaveSettingDirty();
            mapper->showItemSetupDialog(normal, 0);
            check(!xSpin->isEnabled() && !ySpin->isEnabled() && !mapper->m_SaveSettingDirty,
                "ordinary A->B row disables mouse speed spinboxes without dirtying");
            mapper->closeItemSetupDialog();

            mapper->clearSaveSettingDirty();
            mapper->showItemSetupDialog(normal, 1);
            check(xSpin->isEnabled() && ySpin->isEnabled() && xSpin->value() == 0 && ySpin->value() == 4
                && !xSpin->specialValueText().isEmpty() && !mapper->m_SaveSettingDirty,
                "Key2Mouse row enables mouse speed spinboxes with values and Follow Profile special text without dirtying");
            xSpin->setValue(19);
            QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
            check(QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 19 && mapper->m_SaveSettingDirty,
                "editing X speed spinbox updates source row and marks dirty");
            mapper->closeItemSetupDialog();

            mapper->clearSaveSettingDirty();
            mapper->showItemSetupDialog(normal, 2);
            check(xSpin->isEnabled() && ySpin->isEnabled() && xSpin->value() == 13 && ySpin->value() == 17 && !mapper->m_SaveSettingDirty,
                "Joy-LS2Mouse row enables mouse speed spinboxes with stored values without dirtying");
            mapper->closeItemSetupDialog();
        }

        // Single-table export/import round-trip + legacy export without speed keys defaults to 0.
        QTemporaryDir tempDir;
        if (tempDir.isValid()) {
            const QString exportPath = tempDir.filePath(QStringLiteral("stage1a_table.ini"));
            check(QKeyMapper::exportKeyMappingDataToFile(normal, exportPath), "exportKeyMappingDataToFile writes speed overrides");
            QSettings exportedIni(exportPath, QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(exportedIni);
            exportedIni.sync();
            check(exportedIni.contains(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED))
                && exportedIni.contains(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED)),
                "exported table INI contains Key2Mouse speed fields");

            QKeyMapper::KeyMappingDataList->clear();
            check(QKeyMapper::importKeyMappingDataFromFile(normal, exportPath)
                && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 19
                && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4
                && QKeyMapper::KeyMappingDataList->at(2).Key2Mouse_XSpeed == 13
                && QKeyMapper::KeyMappingDataList->at(2).Key2Mouse_YSpeed == 17,
                "importKeyMappingDataFromFile restores exported Key2Mouse speed overrides");

            // Strip speed keys to simulate a legacy table export -> imports as 0 (Follow Profile).
            exportedIni.remove(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED));
            exportedIni.remove(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED));
            exportedIni.sync();
            QKeyMapper::KeyMappingDataList->clear();
            check(QKeyMapper::importKeyMappingDataFromFile(normal, exportPath)
                && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 0
                && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 0,
                "legacy table export missing speed fields defaults to 0 (Follow Profile)");
        }

        // Common mapping table serialization round-trip.
        const QVariantList commonPayload = QKeyMapper::serializeCommonMappingData(QList<MAP_KEYDATA>{speedRow});
        check(commonPayload.size() == 1
            && commonPayload.first().toMap().value(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED)).toInt() == 8
            && commonPayload.first().toMap().value(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED)).toInt() == 4,
            "common mapping serialization includes Key2Mouse speed overrides");

        // INI save/load round-trip + legacy INI missing speed keys defaults to 0.
        *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{plainRow, speedRow, joyRow};
        mapper->refreshTabsForSourceTabChange(normal);
        const auto savedValues = mapper->collectMappingTableSaveValues();
        check(savedValues.contains(QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED))
            && savedValues.contains(QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED)),
            "collectMappingTableSaveValues includes Key2Mouse speed fields");
        const QString savedProfile = QStringLiteral("Stage1ASpeedRoundTrip");
        QSettings profileIni(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(profileIni);
        profileIni.beginGroup(savedProfile);
        for (auto it = savedValues.begin(); it != savedValues.end(); ++it) {
            profileIni.setValue(it.key(), it.value());
        }
        profileIni.endGroup();
        profileIni.sync();

        QKeyMapper::KeyMappingDataList->clear();
        mapper->loadKeyMapSetting(savedProfile, false, true);
        check(QKeyMapper::KeyMappingDataList != nullptr && QKeyMapper::KeyMappingDataList->size() == 3
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 8
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4
            && QKeyMapper::KeyMappingDataList->at(2).Key2Mouse_XSpeed == 13
            && QKeyMapper::KeyMappingDataList->at(2).Key2Mouse_YSpeed == 17,
            "INI loadKeyMapSetting restores Key2Mouse speed overrides");

        // Legacy INI missing speed keys loads as 0.
        profileIni.remove(savedProfile + QLatin1Char('/') + QLatin1String(KEYMAPDATA_KEY2MOUSE_XSPEED));
        profileIni.remove(savedProfile + QLatin1Char('/') + QLatin1String(KEYMAPDATA_KEY2MOUSE_YSPEED));
        profileIni.sync();
        QKeyMapper::KeyMappingDataList->clear();
        mapper->loadKeyMapSetting(savedProfile, false, true);
        check(QKeyMapper::KeyMappingDataList != nullptr && QKeyMapper::KeyMappingDataList->size() == 3
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 0
            && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 0
            && QKeyMapper::KeyMappingDataList->at(2).Key2Mouse_XSpeed == 0
            && QKeyMapper::KeyMappingDataList->at(2).Key2Mouse_YSpeed == 0,
            "legacy INI missing Key2Mouse speed fields defaults to 0 (Follow Profile)");
        profileIni.remove(savedProfile);
        profileIni.sync();
        mapper->clearSaveSettingDirty();

        // Stage 1B: Key2Mouse-Speed[...] validation, Lock/Burst eligibility, and QItemSetupDialog guard.
        const QStringList validSpeedKeys{
            QStringLiteral("Key2Mouse-Speed[5]"),
            QStringLiteral("Key2Mouse-Speed[8,4]"),
            QStringLiteral("Key2Mouse-Speed[X=8,Y=4]"),
            QStringLiteral("Key2Mouse-Speed[X=8]"),
            QStringLiteral("Key2Mouse-Speed[Y=4]"),
            QStringLiteral("↓Key2Mouse-Speed[1,1]"),
            QStringLiteral("↑Key2Mouse-Speed[1,1]"),
            QStringLiteral("⇧Key2Mouse-Speed[1,1]"),
            QStringLiteral("↕Key2Mouse-Speed[1,1]"),
            QStringLiteral("⇳Key2Mouse-Speed[1,1]"),
            QStringLiteral("Mouse-R+Key2Mouse-Speed[1,1]"),
        };
        bool allValidSpeedOk = true;
        for (QString keyStr : validSpeedKeys) {
            allValidSpeedOk = allValidSpeedOk && QKeyMapper::validateMappingKeyString(keyStr).isValid;
        }
        check(allValidSpeedOk, "validateMappingKeyString accepts valid Key2Mouse-Speed[...] forms");

        const QStringList invalidSpeedKeys{
            QStringLiteral("Key2Mouse-Speed"),
            QStringLiteral("↑Key2Mouse-Speed"),
            QStringLiteral("⇧Key2Mouse-Speed"),
            QStringLiteral("Key2Mouse-Speed[]"),
            QStringLiteral("Key2Mouse-Speed[0]"),
            QStringLiteral("Key2Mouse-Speed[100]"),
            QStringLiteral("Key2Mouse-Speed[50%]"),
            QStringLiteral("Key2Mouse-Speed[05]"),
            QStringLiteral("Key2Mouse-Speed[X=5,X=6]"),
            QStringLiteral("Key2Mouse-Speed[5,Y=4]"),
        };
        bool allInvalidSpeedRejected = true;
        for (QString keyStr : invalidSpeedKeys) {
            const ValidationResult vr = QKeyMapper::validateMappingKeyString(keyStr);
            allInvalidSpeedRejected = allInvalidSpeedRejected && !vr.isValid && !vr.errorMessage.isEmpty();
        }
        check(allInvalidSpeedRejected, "validateMappingKeyString rejects bare and malformed Key2Mouse-Speed forms");

        MAP_KEYDATA dynSpeedRow = mapper->createDefaultKeyMappingData(QStringLiteral("L-Shift"), QStringLiteral("Key2Mouse-Speed[1,1]"), false);
        MAP_KEYDATA dynComboRow = mapper->createDefaultKeyMappingData(QStringLiteral("Mouse-X1"), QStringLiteral("Mouse-R+Key2Mouse-Speed[1,1]"), false);
        bool burstOk = true, lockOk = false, comboBurstOk = true, comboLockOk = false;
        QKeyMapper::computeBurstAndLockEligibility(dynSpeedRow, burstOk, lockOk);
        QKeyMapper::computeBurstAndLockEligibility(dynComboRow, comboBurstOk, comboLockOk);
        check(!burstOk && lockOk && !comboBurstOk && comboLockOk,
            "Key2Mouse-Speed[...] disables Burst while preserving Lock eligibility");

        *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{dynSpeedRow};
        mapper->refreshTabsForSourceTabChange(normal);
        if (xSpin && ySpin) {
            mapper->clearSaveSettingDirty();
            mapper->showItemSetupDialog(normal, 0);
            check(!xSpin->isEnabled() && !ySpin->isEnabled() && !mapper->m_SaveSettingDirty,
                "pure Key2Mouse-Speed[...] row keeps Stage 1A per-item speed spinboxes disabled");
            mapper->closeItemSetupDialog();
        }

        // MSO-04: real MCP qkm_preview_changes + qkm_apply_changes row eligibility, dirty-state protection,
        // historical speed preservation on unsupported rows, and omit/zero-clear semantics on supported rows.
        {
            MAP_KEYDATA ordinaryHistRow = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
            ordinaryHistRow.Key2Mouse_XSpeed = 7;
            ordinaryHistRow.Key2Mouse_YSpeed = 5;
            MAP_KEYDATA eligibleRow = mapper->createDefaultKeyMappingData(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), false);
            eligibleRow.Key2Mouse_XSpeed = 8;
            eligibleRow.Key2Mouse_YSpeed = 4;
            MAP_KEYDATA dynSpeedIneligibleRow = mapper->createDefaultKeyMappingData(QStringLiteral("L-Shift"), QStringLiteral("Key2Mouse-Speed[5]"), false);
            *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{ordinaryHistRow, eligibleRow, dynSpeedIneligibleRow};
            mapper->refreshTabsForSourceTabChange(normal);
            mapper->clearSaveSettingDirty();

            // Direct setter guard on unsupported row (both non-zero write and explicit 0 wipe must fail without mutating).
            check(!mapper->setMappingSourceRowAdvancedOptions(0, std::nullopt, std::nullopt, std::nullopt, 12, std::nullopt)
                && !mapper->setMappingSourceRowAdvancedOptions(0, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt)
                && !mapper->setMappingSourceRowAdvancedOptions(2, std::nullopt, std::nullopt, std::nullopt, 6, std::nullopt)
                && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_XSpeed == 7
                && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_YSpeed == 5
                && !mapper->m_SaveSettingDirty,
                "setMappingSourceRowAdvancedOptions rejects speed edits on unsupported rows and preserves historical values");

            auto &mcpServer = mapper->m_McpControlDialog->server();
            auto *mcpEnabledCheck = mapper->m_McpControlDialog->findChild<QCheckBox *>(QStringLiteral("mcpEnabled"));
            const bool wasEnabled = mcpServer.isEnabled();
            QString createdPairId;
            QMetaObject::Connection pairConn;
            auto cleanupMcp = qScopeGuard([&]() {
                if (pairConn) {
                    QObject::disconnect(pairConn);
                }
                if (!createdPairId.isEmpty()) {
                    mcpServer.revoke(createdPairId);
                }
                if (!wasEnabled && mcpServer.isEnabled()) {
                    if (mcpEnabledCheck != nullptr) {
                        mcpEnabledCheck->setChecked(false);
                    } else {
                        mcpServer.disable();
                    }
                }
            });

            if (!wasEnabled && mcpEnabledCheck != nullptr) {
                mcpEnabledCheck->setChecked(true);
            }
            const bool serverEnabled = mcpServer.isEnabled();
            check(serverEnabled, "MCP session server enables for live preview/apply speed-eligibility test");
            if (serverEnabled) {
                pairConn = QObject::connect(&mcpServer, &QkmAutomation::AutomationSessionServer::pairingRequested, mapper,
                    [&mcpServer](const QkmAutomation::PairingRequest &pending) {
                        mcpServer.approvePairing(pending.requestId, QkmAutomation::Read | QkmAutomation::Configure);
                    });

                QLocalSocket socket;
                socket.connectToServer(mcpServer.pipeName());
                const bool connected = socket.waitForConnected(3000);
                QkmAutomation::FrameReader reader(QkmAutomation::MaxHandshakePayload);

                auto sendFrame = [&](const QJsonObject &obj, quint32 maxBytes) -> bool {
                    QkmAutomation::FrameError err = QkmAutomation::FrameError::None;
                    const QByteArray bytes = QkmAutomation::encodeFrame(obj, maxBytes, err);
                    return err == QkmAutomation::FrameError::None && socket.write(bytes) == bytes.size() && socket.flush();
                };
                auto recvFrame = [&](QJsonObject &out) -> bool {
                    QEventLoop loop;
                    QTimer timer;
                    timer.setSingleShot(true);
                    QkmAutomation::FrameReadResult res = QkmAutomation::FrameReadResult::Incomplete;
                    const auto consume = [&]() {
                        res = reader.read(socket, out);
                        if (res != QkmAutomation::FrameReadResult::Incomplete || socket.state() == QLocalSocket::UnconnectedState) {
                            loop.quit();
                        }
                    };
                    QObject::connect(&socket, &QLocalSocket::readyRead, &loop, consume);
                    QObject::connect(&socket, &QLocalSocket::disconnected, &loop, consume);
                    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
                    consume();
                    if (res == QkmAutomation::FrameReadResult::Incomplete && socket.state() != QLocalSocket::UnconnectedState) {
                        timer.start(3000);
                        loop.exec();
                    }
                    return res == QkmAutomation::FrameReadResult::Message;
                };

                bool pairedReady = false;
                if (connected) {
                    const QByteArray clientNonce = QByteArray::fromHex("11223344556677889900aabbccddeeff11223344556677889900aabbccddeeff");
                    const bool helloSent = sendFrame({
                        {QStringLiteral("type"), QStringLiteral("pair.request")},
                        {QStringLiteral("version"), QkmAutomation::HandshakeVersion},
                        {QStringLiteral("instance"), mcpServer.instanceId()},
                        {QStringLiteral("client_nonce"), QString::fromLatin1(clientNonce.toHex())},
                        {QStringLiteral("client_name"), QStringLiteral("Mso04SelfTest")},
                    }, QkmAutomation::MaxHandshakePayload);
                    QJsonObject grant;
                    if (helloSent && recvFrame(grant) && grant.value(QStringLiteral("type")) == QStringLiteral("pair.grant")) {
                        createdPairId = grant.value(QStringLiteral("pair_id")).toString();
                        const quint64 permEpoch = grant.value(QStringLiteral("epoch")).toString().toULongLong();
                        const QByteArray serverNonce = QByteArray::fromHex(grant.value(QStringLiteral("server_nonce")).toString().toLatin1());
                        const QByteArray secret = QByteArray::fromHex(grant.value(QStringLiteral("secret")).toString().toLatin1());
                        const auto own = QkmAutomation::queryProcessIdentity(GetCurrentProcessId());
                        QkmAutomation::AuthBinding binding;
                        binding.instanceId = mcpServer.instanceId();
                        binding.pairId = createdPairId;
                        binding.permissionEpoch = permEpoch;
                        binding.client = own.identity;
                        binding.server = own.identity;
                        binding.clientNonce = clientNonce;
                        const QByteArray confirmProof = QkmAutomation::authenticationProof(
                            binding, serverNonce, QkmAutomation::ProofRole::PairingConfirmation, secret);
                        QJsonObject ready;
                        if (sendFrame({
                                {QStringLiteral("type"), QStringLiteral("pair.confirm")},
                                {QStringLiteral("proof"), QString::fromLatin1(confirmProof.toHex())},
                            }, QkmAutomation::MaxHandshakePayload)
                            && recvFrame(ready)
                            && ready.value(QStringLiteral("type")) == QStringLiteral("ready")) {
                            reader = QkmAutomation::FrameReader(QkmAutomation::MaxFramePayload);
                            socket.setReadBufferSize(QkmAutomation::MaxFramePayload + 4);
                            pairedReady = true;
                        }
                    }
                }
                check(pairedReady, "in-process MCP client paired cleanly for MSO-04 verification");

                if (pairedReady) {
                    int reqSeq = 1;
                    auto callMcp = [&](const QString &method, const QJsonObject &arguments, QJsonObject &replyOut) -> bool {
                        const QString reqId = QStringLiteral("%1").arg(reqSeq++, 32, 16, QLatin1Char('0'));
                        if (!sendFrame({
                                {QStringLiteral("id"), reqId},
                                {QStringLiteral("method"), method},
                                {QStringLiteral("arguments"), arguments},
                            }, QkmAutomation::MaxFramePayload)) {
                            return false;
                        }
                        return recvFrame(replyOut) && replyOut.value(QStringLiteral("id")) == reqId;
                    };
                    auto queryRefs = [&](QString &revOut, QStringList &refsOut) -> bool {
                        QJsonObject srcResp;
                        if (!callMcp(QStringLiteral("qkm_query"), {{QStringLiteral("entity"), QStringLiteral("mapping_sources")}}, srcResp)
                            || !srcResp.value(QStringLiteral("ok")).toBool()) {
                            return false;
                        }
                        const QJsonObject srcRes = srcResp.value(QStringLiteral("result")).toObject();
                        revOut = srcRes.value(QStringLiteral("source_snapshot")).toObject().value(QStringLiteral("revision")).toString();
                        QString tabRef;
                        for (const QJsonValue &srcItem : srcRes.value(QStringLiteral("items")).toArray()) {
                            const QJsonObject obj = srcItem.toObject();
                            if (obj.value(QStringLiteral("row_count")).toInt() == 3) {
                                tabRef = obj.value(QStringLiteral("source_tab_ref")).toString();
                                break;
                            }
                        }
                        if (revOut.isEmpty() || tabRef.isEmpty()) {
                            return false;
                        }
                        QJsonObject resp;
                        if (!callMcp(QStringLiteral("qkm_query"), {
                                {QStringLiteral("entity"), QStringLiteral("mappings")},
                                {QStringLiteral("source_revision"), revOut},
                                {QStringLiteral("source_tab_ref"), tabRef},
                            }, resp)
                            || !resp.value(QStringLiteral("ok")).toBool()) {
                            return false;
                        }
                        const QJsonObject res = resp.value(QStringLiteral("result")).toObject();
                        refsOut.clear();
                        for (const QJsonValue &item : res.value(QStringLiteral("items")).toArray()) {
                            refsOut.append(item.toObject().value(QStringLiteral("source_ref")).toString());
                        }
                        return refsOut.size() >= 3;
                    };

                    QString rev;
                    QStringList refs;
                    const bool haveRefs = queryRefs(rev, refs);
                    check(haveRefs, "MCP qkm_query returns source revision and 3 row refs");

                    if (haveRefs) {
                    // 4a. Ordinary row A->B: preview with key2mouse_x_speed=12 rejected, row and dirty untouched.
                    mapper->clearSaveSettingDirty();
                    QJsonObject resp;
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(0)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("key2mouse_x_speed"), 12}}},
                        }, resp)
                        && !resp.value(QStringLiteral("ok")).toBool()
                        && resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")) == QStringLiteral("unsupported_capability")
                        && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_XSpeed == 7
                        && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_YSpeed == 5
                        && !mapper->m_SaveSettingDirty,
                        "MCP preview rejects key2mouse_x_speed=12 on ordinary A->B row without dirtying");

                    // 4b. Ordinary row A->B with historical speed: preview with explicit key2mouse_x_speed=0 rejected, historical speed preserved.
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(0)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("key2mouse_x_speed"), 0}}},
                        }, resp)
                        && !resp.value(QStringLiteral("ok")).toBool()
                        && resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")) == QStringLiteral("unsupported_capability")
                        && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_XSpeed == 7
                        && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_YSpeed == 5
                        && !mapper->m_SaveSettingDirty,
                        "MCP preview rejects explicit key2mouse_x_speed=0 on ordinary A->B row and preserves historical speed");

                    // 4c. Stage 1B dynamic speed row Key2Mouse-Speed[5]: preview with key2mouse_x_speed=6 rejected.
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(2)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("key2mouse_x_speed"), 6}}},
                        }, resp)
                        && !resp.value(QStringLiteral("ok")).toBool()
                        && resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")) == QStringLiteral("unsupported_capability")
                        && !mapper->m_SaveSettingDirty,
                        "MCP preview rejects per-row speed override on Key2Mouse-Speed[...] row");

                    // 4d. Ordinary row A->B omitting speed fields: preview + apply of disable_fn_key_switch succeeds and preserves historical 7/5.
                    QJsonObject applyResp;
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(0)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("disable_fn_key_switch"), true}}},
                        }, resp)
                        && resp.value(QStringLiteral("ok")).toBool()
                        && callMcp(QStringLiteral("qkm_apply_changes"), {
                            {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                        }, applyResp)
                        && applyResp.value(QStringLiteral("ok")).toBool()
                        && applyResp.value(QStringLiteral("result")).toObject().value(QStringLiteral("status")) == QStringLiteral("applied")
                        && QKeyMapper::KeyMappingDataList->at(0).DisableFnKeySwitch
                        && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_XSpeed == 7
                        && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_YSpeed == 5,
                        "MCP preview+apply on ordinary row omitting speed fields preserves historical speed");

                    // 4e. Supported row W->Key2Mouse-Up: explicit set (12), omitted preserve, and explicit 0 clear.
                    const bool refsAfterRow0 = queryRefs(rev, refs);
                    check(refsAfterRow0, "re-query refs after row 0 update");
                    if (refsAfterRow0) {
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(1)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("key2mouse_x_speed"), 12}}},
                        }, resp)
                        && resp.value(QStringLiteral("ok")).toBool()
                        && callMcp(QStringLiteral("qkm_apply_changes"), {
                            {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                        }, applyResp)
                        && applyResp.value(QStringLiteral("ok")).toBool()
                        && applyResp.value(QStringLiteral("result")).toObject().value(QStringLiteral("status")) == QStringLiteral("applied")
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 12
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4,
                        "MCP preview+apply updates key2mouse_x_speed=12 on supported Key2Mouse row while preserving omitted Y");
                    }

                    const bool refsAfterSet = queryRefs(rev, refs);
                    check(refsAfterSet, "re-query refs after row 1 speed set");
                    if (refsAfterSet) {
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(1)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("disable_fn_key_switch"), true}}},
                        }, resp)
                        && resp.value(QStringLiteral("ok")).toBool()
                        && callMcp(QStringLiteral("qkm_apply_changes"), {
                            {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                        }, applyResp)
                        && applyResp.value(QStringLiteral("ok")).toBool()
                        && applyResp.value(QStringLiteral("result")).toObject().value(QStringLiteral("status")) == QStringLiteral("applied")
                        && QKeyMapper::KeyMappingDataList->at(1).DisableFnKeySwitch
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 12
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4,
                        "MCP preview+apply on supported row omitting speed fields preserves existing speeds");
                    }

                    const bool refsBeforeClear = queryRefs(rev, refs);
                    check(refsBeforeClear, "re-query refs before row 1 explicit 0 clear");
                    if (refsBeforeClear) {
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(1)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("key2mouse_x_speed"), 0}}},
                        }, resp)
                        && resp.value(QStringLiteral("ok")).toBool()
                        && callMcp(QStringLiteral("qkm_apply_changes"), {
                            {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                        }, applyResp)
                        && applyResp.value(QStringLiteral("ok")).toBool()
                        && applyResp.value(QStringLiteral("result")).toObject().value(QStringLiteral("status")) == QStringLiteral("applied")
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 0
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_YSpeed == 4,
                        "MCP preview+apply with explicit key2mouse_x_speed=0 restores follow-profile on supported row");
                    }

                    // 4f. Apply-time guard: if a previewed eligible row becomes ordinary before apply, apply rejects without mutating.
                    const bool refsBeforeApplyGuard = queryRefs(rev, refs);
                    check(refsBeforeApplyGuard, "re-query refs before apply-time rejection check");
                    if (refsBeforeApplyGuard) {
                    QString stalePreviewId;
                    check(callMcp(QStringLiteral("qkm_preview_changes"), {
                            {QStringLiteral("action"), QStringLiteral("mapping.update")},
                            {QStringLiteral("source_ref"), refs.at(1)},
                            {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("key2mouse_x_speed"), 21}}},
                        }, resp)
                        && resp.value(QStringLiteral("ok")).toBool(),
                        "MCP preview succeeds on eligible row before mutation");
                    stalePreviewId = resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString();
                    (*QKeyMapper::KeyMappingDataList)[1] = mapper->createDefaultKeyMappingData(QStringLiteral("W"), QStringLiteral("B"), false);
                    mapper->refreshTabsForSourceTabChange(normal);
                    mapper->clearSaveSettingDirty();
                    check(callMcp(QStringLiteral("qkm_apply_changes"), {
                            {QStringLiteral("preview_id"), stalePreviewId},
                        }, applyResp)
                        && !applyResp.value(QStringLiteral("ok")).toBool()
                        && QKeyMapper::KeyMappingDataList->at(1).Key2Mouse_XSpeed == 0
                        && !mapper->m_SaveSettingDirty,
                        "MCP apply rejects mutated now-ordinary row without writing speed or dirtying");
                    }
                    }

                    socket.disconnectFromServer();
                }
            }
            mapper->clearSaveSettingDirty();
        }
    }

#ifdef VIGEM_CLIENT_SUPPORT
    // Phase 2: Mouse2vJoy per-row sensitivity override (-1=Follow Profile, 0..50000), GUI config publish,
    // KMC1/INI/Export/Common missing vs invalid-text vs explicit-0, QItemSetupDialog same-instance live switch,
    // Mouse2vJoy-Speed[...] validation + ADS combo + Burst/Lock, and live MCP eligibility + context_busy guard.
    {
        QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();

        // 1. GUI -> Worker GamepadRuntimeConfig publication (widget signals AND signal-blocked applyVJoyMouseSettings).
        {
            const auto origSettings = mapper->getVJoyMouseSettings();
            auto restoreVJoy = qScopeGuard([&]() {
                mapper->applyVJoyMouseSettings(origSettings);
                mapper->clearSaveSettingDirty();
            });

            VJoyMouseSettings batch;
            batch.xSensitivity = 1234;
            batch.ySensitivity = 0;
            batch.invertX = true;
            batch.invertY = false;
            batch.recenterTimeoutMs = 222;
            batch.lockCursor = true;
            batch.directMode = true;
            mapper->applyVJoyMouseSettings(batch);
            auto snap = worker->gamepadRuntimeConfigSnapshot();
            check(snap.mouse2vJoyXSensitivity == 1234 && snap.mouse2vJoyYSensitivity == 0
                && snap.mouse2vJoyInvertX && !snap.mouse2vJoyInvertY
                && snap.mouse2vJoyRecenterTimeoutMs == 222
                && snap.mouse2vJoyLockCursor && snap.mouse2vJoyDirectMode
                && QKeyMapper_Worker::mouse2vJoyLockCursorEnabled(),
                "applyVJoyMouseSettings publishes Mouse2vJoy runtime config even with widget signals blocked");

            auto *vJoyXSpin = mapper->findChild<QSpinBox *>(QStringLiteral("vJoyXSensSpinBox"));
            auto *lockCursorBox = mapper->findChild<QCheckBox *>(QStringLiteral("lockCursorCheckBox"));
            if (vJoyXSpin && lockCursorBox) {
                vJoyXSpin->setValue(567);
                lockCursorBox->setChecked(false);
                snap = worker->gamepadRuntimeConfigSnapshot();
                check(snap.mouse2vJoyXSensitivity == 567 && !snap.mouse2vJoyLockCursor
                    && !QKeyMapper_Worker::mouse2vJoyLockCursorEnabled(),
                    "direct Virtual Gamepad widget edits publish Mouse2vJoy runtime config to worker");
            }
        }

        // 2. MAP_KEYDATA equality + KMC1 (round-trip, legacy missing preserves, explicit -1 restores, explicit 0 sets 0, invalid/out-of-range rejects).
        MAP_KEYDATA m2vLs = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2LS_STR), QString::fromLatin1(VJOY_MOUSE2LS_STR), false);
        m2vLs.Mouse2vJoy_XSensitivity = 300;
        m2vLs.Mouse2vJoy_YSensitivity = 0;
        MAP_KEYDATA m2vLsDiff = m2vLs;
        m2vLsDiff.Mouse2vJoy_YSensitivity = -1;
        check(!(m2vLs == m2vLsDiff), "Mouse2vJoy sensitivity override change is detected by MAP_KEYDATA equality");

        const QString fullM2vKmc = QKeyMapper::generateMappingCode(m2vLs);
        check(fullM2vKmc.contains(QStringLiteral("KeyMapData_Mouse2vJoy_XSensitivity=300"))
            && fullM2vKmc.contains(QStringLiteral("KeyMapData_Mouse2vJoy_YSensitivity=0")),
            "KMC1 serialization includes Mouse2vJoy sensitivity overrides including explicit 0");

        MAP_KEYDATA kmcRestored = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2LS_STR), QString::fromLatin1(VJOY_MOUSE2LS_STR), false);
        check(QKeyMapper::applyMappingCode(fullM2vKmc, kmcRestored, kmcRestored).success
            && kmcRestored.Mouse2vJoy_XSensitivity == 300 && kmcRestored.Mouse2vJoy_YSensitivity == 0,
            "KMC1 apply restores Mouse2vJoy sensitivity overrides");

        QStringList legacyM2vParts = fullM2vKmc.split(QLatin1Char(';'));
        legacyM2vParts.erase(std::remove_if(legacyM2vParts.begin(), legacyM2vParts.end(), [](const QString &part) {
            return part.startsWith(QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY) + QLatin1Char('='))
                || part.startsWith(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY) + QLatin1Char('='));
        }), legacyM2vParts.end());
        MAP_KEYDATA legacyM2vTarget = m2vLs;
        check(QKeyMapper::applyMappingCode(legacyM2vParts.join(QLatin1Char(';')), legacyM2vTarget, legacyM2vTarget).success
            && legacyM2vTarget.Mouse2vJoy_XSensitivity == 300 && legacyM2vTarget.Mouse2vJoy_YSensitivity == 0,
            "legacy KMC1 missing Mouse2vJoy sensitivity preserves existing row overrides");

        MAP_KEYDATA resetM2vTarget = m2vLs;
        check(QKeyMapper::applyMappingCode(
                QStringLiteral("KMC1;KeyMapData_Mouse2vJoy_XSensitivity=-1;KeyMapData_Mouse2vJoy_YSensitivity=-1"),
                resetM2vTarget, resetM2vTarget).success
            && resetM2vTarget.Mouse2vJoy_XSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
            && resetM2vTarget.Mouse2vJoy_YSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT,
            "KMC1 explicit -1 restores Mouse2vJoy sensitivity to Follow Profile");

        MAP_KEYDATA badM2vTarget = m2vLs;
        check(!QKeyMapper::applyMappingCode(QStringLiteral("KMC1;KeyMapData_Mouse2vJoy_XSensitivity=-2"), badM2vTarget, badM2vTarget).success
            && !QKeyMapper::applyMappingCode(QStringLiteral("KMC1;KeyMapData_Mouse2vJoy_YSensitivity=50001"), badM2vTarget, badM2vTarget).success
            && !QKeyMapper::applyMappingCode(QStringLiteral("KMC1;KeyMapData_Mouse2vJoy_XSensitivity=abc"), badM2vTarget, badM2vTarget).success
            && badM2vTarget.Mouse2vJoy_XSensitivity == 300 && badM2vTarget.Mouse2vJoy_YSensitivity == 0,
            "KMC1 rejects out-of-range and invalid-text Mouse2vJoy sensitivity without mutating row");

        // 3. INI / Single-table Export-Import / Common table: distinguish missing (-1), invalid text (-1), and explicit 0.
        MAP_KEYDATA m2vRsAt0 = mapper->createDefaultKeyMappingData(QStringLiteral("vJoy-Mouse2RS@0"), QStringLiteral("vJoy-Mouse2RS@0"), false);
        m2vRsAt0.Mouse2vJoy_XSensitivity = 0;
        m2vRsAt0.Mouse2vJoy_YSensitivity = 50000;
        MAP_KEYDATA ordinaryM2v = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
        *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{ordinaryM2v, m2vLs, m2vRsAt0};
        mapper->refreshTabsForSourceTabChange(normal);

        QTemporaryDir m2vTempDir;
        if (m2vTempDir.isValid()) {
            const QString exportPath = m2vTempDir.filePath(QStringLiteral("phase2_m2v_table.ini"));
            check(QKeyMapper::exportKeyMappingDataToFile(normal, exportPath), "exportKeyMappingDataToFile writes Mouse2vJoy sensitivity");
            QSettings expIni(exportPath, QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(expIni);
            expIni.sync();
            check(expIni.contains(QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY))
                && expIni.contains(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY)),
                "exported table INI includes Mouse2vJoy sensitivity keys");

            QKeyMapper::KeyMappingDataList->clear();
            check(QKeyMapper::importKeyMappingDataFromFile(normal, exportPath)
                && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_XSensitivity == 300
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_YSensitivity == 0
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_XSensitivity == 0
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_YSensitivity == 50000,
                "importKeyMappingDataFromFile preserves Mouse2vJoy explicit 0 and 50000");

            // Invalid text ("abc") & out-of-range ("-2", "50001") fall back to -1 (NOT 0!), while explicit "0" stays 0.
            expIni.setValue(QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY), QStringList{QStringLiteral("-1"), QStringLiteral("abc"), QStringLiteral("0")});
            expIni.setValue(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY), QStringList{QStringLiteral("-2"), QStringLiteral("50001"), QStringLiteral("0")});
            expIni.sync();
            QKeyMapper::KeyMappingDataList->clear();
            check(QKeyMapper::importKeyMappingDataFromFile(normal, exportPath)
                && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_XSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_YSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_XSensitivity == 0
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_YSensitivity == 0,
                "table import maps invalid text and out-of-range to -1 while keeping explicit 0");

            // Legacy export missing Mouse2vJoy sensitivity fields defaults to -1 (Follow Profile).
            expIni.remove(QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY));
            expIni.remove(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY));
            expIni.sync();
            QKeyMapper::KeyMappingDataList->clear();
            check(QKeyMapper::importKeyMappingDataFromFile(normal, exportPath)
                && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_XSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_YSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT,
                "legacy table export missing Mouse2vJoy sensitivity defaults to -1 (Follow Profile)");
        }

        // Common mapping serialization & deserialization via real INI load (explicit 0, valid, missing, invalid text).
        {
            const QVariantList commonPayload = QKeyMapper::serializeCommonMappingData(QList<MAP_KEYDATA>{m2vLs});
            const QVariantMap serMap = commonPayload.isEmpty() ? QVariantMap() : commonPayload.first().toMap();
            bool xSerOk = false, ySerOk = false;
            check(commonPayload.size() == 1
                && serMap.contains(QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY))
                && serMap.contains(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY))
                && serMap.value(QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY)).toInt(&xSerOk) == 300 && xSerOk
                && serMap.value(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY)).toInt(&ySerOk) == 0 && ySerOk,
                "common mapping serialization includes Mouse2vJoy sensitivity including explicit 0");

            QVariantMap invalidRow = serMap;
            invalidRow[QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY)] = QStringLiteral("abc");
            invalidRow.remove(QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY));
            QVariantMap explicitZeroRow = serMap;
            explicitZeroRow[QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY)] = 0;
            explicitZeroRow[QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY)] = 0;
            const QString commonProfile = QStringLiteral("Phase2Mouse2vJoyCommonLoad");
            {
                QSettings commonIni(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(commonIni);
                commonIni.beginGroup(commonProfile);
                commonIni.setValue(QString::fromLatin1(COMMONMAPPINGDATA), QVariantList{invalidRow, explicitZeroRow});
                commonIni.setValue(QString::fromLatin1(MAPPINGTABLE_COMMON_ENABLED), true);
                commonIni.endGroup();
                commonIni.sync();
            }
            mapper->loadSelectedSettingGroup(commonProfile);
            check(mapper->m_CommonMappingData.size() == 2
                && mapper->m_CommonMappingData.at(0).Mouse2vJoy_XSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && mapper->m_CommonMappingData.at(0).Mouse2vJoy_YSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && mapper->m_CommonMappingData.at(1).Mouse2vJoy_XSensitivity == 0
                && mapper->m_CommonMappingData.at(1).Mouse2vJoy_YSensitivity == 0,
                "common deserialization maps missing and invalid text to -1 while keeping explicit 0");
            {
                QSettings cleanupIni(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(cleanupIni);
                cleanupIni.remove(commonProfile);
                cleanupIni.sync();
            }
            mapper->loadSelectedSettingGroup(QString::fromLatin1(GROUPNAME_GLOBALSETTING));
            mapper->forceSwitchKeyMappingTabWidgetIndex(normal);
        }

        // Profile INI save/load round-trip + invalid text & missing field fallback.
        {
            *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{ordinaryM2v, m2vLs, m2vRsAt0};
            mapper->refreshTabsForSourceTabChange(normal);
            const auto savedValues = mapper->collectMappingTableSaveValues();
            const QString savedProfile = QStringLiteral("Phase2Mouse2vJoyRoundTrip");
            QSettings profileIni(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(profileIni);
            profileIni.beginGroup(savedProfile);
            for (auto it = savedValues.begin(); it != savedValues.end(); ++it) {
                profileIni.setValue(it.key(), it.value());
            }
            profileIni.endGroup();
            profileIni.sync();

            QKeyMapper::KeyMappingDataList->clear();
            mapper->loadKeyMapSetting(savedProfile, false, true);
            check(QKeyMapper::KeyMappingDataList != nullptr && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_XSensitivity == 300
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_YSensitivity == 0
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_XSensitivity == 0
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_YSensitivity == 50000,
                "profile INI loadKeyMapSetting restores Mouse2vJoy sensitivity overrides");

            profileIni.setValue(savedProfile + QLatin1Char('/') + QLatin1String(KEYMAPDATA_MOUSE2VJOY_XSENSITIVITY),
                QStringLiteral("-1") + QString::fromLatin1(SEPARATOR_KEYMAPDATA_LEVEL1) + QStringLiteral("abc")
                + QString::fromLatin1(SEPARATOR_KEYMAPDATA_LEVEL1) + QStringLiteral("0"));
            profileIni.remove(savedProfile + QLatin1Char('/') + QLatin1String(KEYMAPDATA_MOUSE2VJOY_YSENSITIVITY));
            profileIni.sync();
            QKeyMapper::KeyMappingDataList->clear();
            mapper->loadKeyMapSetting(savedProfile, false, true);
            check(QKeyMapper::KeyMappingDataList != nullptr && QKeyMapper::KeyMappingDataList->size() == 3
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_XSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && QKeyMapper::KeyMappingDataList->at(1).Mouse2vJoy_YSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_XSensitivity == 0
                && QKeyMapper::KeyMappingDataList->at(2).Mouse2vJoy_YSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT,
                "profile INI maps invalid text and missing Mouse2vJoy sensitivity to -1 while keeping explicit 0");

            profileIni.remove(savedProfile);
            profileIni.sync();
            mapper->clearSaveSettingDirty();
        }

        // 4. QItemSetupDialog same-instance live mutual-exclusion switching (Mapping Update, Apply KMC, Language Switch).
        {
            MAP_KEYDATA liveRow = m2vLs; // vJoy-Mouse2LS, X=300, Y=0, Key2Mouse_XSpeed=0, Y=0
            *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{liveRow};
            mapper->refreshTabsForSourceTabChange(normal);
            mapper->clearSaveSettingDirty();

            auto *dlg = mapper->m_ItemSetupDialog;
            auto *titleLbl = dlg->findChild<QLabel *>(QStringLiteral("mouseMoveSpeedLabel"));
            auto *xLbl = dlg->findChild<QLabel *>(QStringLiteral("key2MouseXSpeedLabel"));
            auto *yLbl = dlg->findChild<QLabel *>(QStringLiteral("key2MouseYSpeedLabel"));
            auto *xSpin = dlg->findChild<QSpinBox *>(QStringLiteral("key2MouseXSpeedSpinBox"));
            auto *ySpin = dlg->findChild<QSpinBox *>(QStringLiteral("key2MouseYSpeedSpinBox"));
            auto *oriEdit = dlg->findChild<QLineEdit *>(QStringLiteral("originalKeyLineEdit"));
            auto *mapEdit = dlg->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKeyLineEdit"));
            auto *updateBtn = dlg->findChild<QPushButton *>(QStringLiteral("updateMappingInfoButton"));
            auto *langCombo = mapper->findChild<QComboBox *>(QStringLiteral("languageComboBox"));
            check(titleLbl && xLbl && yLbl && xSpin && ySpin && oriEdit && mapEdit && updateBtn && langCombo,
                "QItemSetupDialog exposes all controls for live axis-override mode switch test");

            if (titleLbl && xLbl && yLbl && xSpin && ySpin && oriEdit && mapEdit && updateBtn && langCombo) {
                const int prevLang = langCombo->currentIndex();
                auto restoreLang = qScopeGuard([&]() {
                    mapper->closeItemSetupDialog();
                    if (langCombo->currentIndex() != prevLang) {
                        langCombo->setCurrentIndex(prevLang);
                    }
                    mapper->clearSaveSettingDirty();
                });

                langCombo->setCurrentIndex(LANGUAGE_CHINESE);
                QCoreApplication::processEvents();
                mapper->clearSaveSettingDirty();

                mapper->showItemSetupDialog(normal, 0);
                check(xSpin->isEnabled() && ySpin->isEnabled()
                    && xSpin->minimum() == MOUSE2VJOY_SENSITIVITY_INHERIT
                    && xSpin->maximum() == VIRTUAL_JOYSTICK_SENSITIVITY_MAX
                    && xSpin->value() == 300 && ySpin->value() == 0
                    && titleLbl->text() == QStringLiteral("虚拟摇杆灵敏度")
                    && xLbl->text() == QStringLiteral("X轴灵敏度")
                    && yLbl->text() == QStringLiteral("Y轴灵敏度")
                    && !mapper->m_SaveSettingDirty,
                    "QItemSetupDialog opens vJoy-Mouse2LS in Chinese Virtual Stick Sens mode (-1..50000) without dirtying");

                // Switch language while dialog stays open -> labels update in place and never revert to Mouse Move Speed!
                langCombo->setCurrentIndex(LANGUAGE_ENGLISH);
                QCoreApplication::processEvents();
                mapper->clearSaveSettingDirty();
                dlg->setUILanguage(LANGUAGE_ENGLISH);
                QCoreApplication::processEvents();
                check(titleLbl->text() == QStringLiteral("Virtual Stick Sens")
                    && xLbl->text() == QStringLiteral("X Sens")
                    && yLbl->text() == QStringLiteral("Y Sens")
                    && xSpin->value() == 300 && ySpin->value() == 0
                    && QKeyMapper::KeyMappingDataList->at(0).Mouse2vJoy_XSensitivity == 300
                    && QKeyMapper::KeyMappingDataList->at(0).Mouse2vJoy_YSensitivity == 0
                    && !mapper->m_SaveSettingDirty,
                    "QItemSetupDialog language switch to English keeps Virtual Stick Sens mode without dirtying");

                langCombo->setCurrentIndex(LANGUAGE_JAPANESE);
                QCoreApplication::processEvents();
                mapper->clearSaveSettingDirty();
                dlg->setUILanguage(LANGUAGE_JAPANESE);
                QCoreApplication::processEvents();
                check(titleLbl->text() == QStringLiteral("仮想スティック感度")
                    && xLbl->text() == QStringLiteral("X軸感度")
                    && yLbl->text() == QStringLiteral("Y軸感度")
                    && xSpin->value() == 300 && ySpin->value() == 0
                    && QKeyMapper::KeyMappingDataList->at(0).Mouse2vJoy_XSensitivity == 300
                    && QKeyMapper::KeyMappingDataList->at(0).Mouse2vJoy_YSensitivity == 0
                    && !mapper->m_SaveSettingDirty,
                    "QItemSetupDialog language switch to Japanese keeps Virtual Stick Sens mode without dirtying");

                langCombo->setCurrentIndex(LANGUAGE_CHINESE);
                QCoreApplication::processEvents();

                // Live Mapping Update in SAME dialog: vJoy-Mouse2LS (300, 0) -> W -> Key2Mouse-Up!
                // Must switch to Mouse Move Speed (0..99), NOT clamp 300 -> 99 via valueChanged!
                oriEdit->setText(QStringLiteral("W"));
                mapEdit->setText(QString::fromLatin1(KEY2MOUSE_UP_STR));
                updateBtn->click();
                QCoreApplication::processEvents();
                check(titleLbl->text() == QStringLiteral("鼠标移动速度")
                    && xSpin->isEnabled() && xSpin->minimum() == MOUSE_SPEED_INHERIT && xSpin->maximum() == MOUSE_SPEED_MAX
                    && xSpin->value() == 0 && ySpin->value() == 0
                    && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_XSpeed == 0
                    && QKeyMapper::KeyMappingDataList->at(0).Key2Mouse_YSpeed == 0
                    && QKeyMapper::KeyMappingDataList->at(0).Mouse2vJoy_XSensitivity == 300,
                    "live Mapping Update switches vJoy-Mouse2LS -> Key2Mouse without setRange clamp corruption");

                // Live Apply KMC in SAME dialog: switch back to vJoy-Mouse2RS (X=-1 Follow Profile, Y=450)!
                MAP_KEYDATA targetRs = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2RS_STR), QString::fromLatin1(VJOY_MOUSE2RS_STR), false);
                targetRs.Mouse2vJoy_XSensitivity = MOUSE2VJOY_SENSITIVITY_INHERIT;
                targetRs.Mouse2vJoy_YSensitivity = 450;
                const QString rsKmc = QKeyMapper::generateMappingCode(targetRs);
                const auto applyRes = mapper->applyMappingCodeToSourceRow(normal, 0, rsKmc);
                QCoreApplication::processEvents();
                check(applyRes.success
                    && titleLbl->text() == QStringLiteral("虚拟摇杆灵敏度")
                    && xSpin->isEnabled() && xSpin->minimum() == MOUSE2VJOY_SENSITIVITY_INHERIT
                    && xSpin->maximum() == VIRTUAL_JOYSTICK_SENSITIVITY_MAX
                    && xSpin->value() == MOUSE2VJOY_SENSITIVITY_INHERIT && xSpin->text() == QStringLiteral("跟随配置")
                    && ySpin->value() == 450,
                    "live Apply KMC switches Key2Mouse -> vJoy-Mouse2RS in same open QItemSetupDialog");

                // Live Mapping Update to ordinary A->B disables Row 12 cleanly.
                oriEdit->setText(QStringLiteral("A"));
                mapEdit->setText(QStringLiteral("B"));
                updateBtn->click();
                QCoreApplication::processEvents();
                check(titleLbl->text() == QStringLiteral("鼠标移动速度")
                    && !xSpin->isEnabled() && !ySpin->isEnabled(),
                    "live Mapping Update to ordinary A->B switches Row 12 back to disabled Mouse Move Speed");
            }
        }

        // 5. Mouse2vJoy-Speed[...] validation, FPS ADS combo, Burst/Lock eligibility, and normalized vJoy-Mouse2LS@0 checks.
        {
            const QStringList validM2vSpeedKeys{
                QStringLiteral("Mouse2vJoy-Speed[0]"),
                QStringLiteral("Mouse2vJoy-Speed[300]"),
                QStringLiteral("Mouse2vJoy-Speed[50000]"),
                QStringLiteral("Mouse2vJoy-Speed[400,200]"),
                QStringLiteral("Mouse2vJoy-Speed[X=400,Y=200]"),
                QStringLiteral("Mouse2vJoy-Speed[X=200]"),
                QStringLiteral("Mouse2vJoy-Speed[Y=0]"),
                QStringLiteral("↓Mouse2vJoy-Speed[300]"),
                QStringLiteral("↑Mouse2vJoy-Speed[300]"),
                QStringLiteral("⇧Mouse2vJoy-Speed[300]"),
                QStringLiteral("↕Mouse2vJoy-Speed[300]"),
                QStringLiteral("⇳Mouse2vJoy-Speed[300]"),
                QStringLiteral("！Mouse2vJoy-Speed[300]"),
                QStringLiteral("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]"),
                QStringLiteral("vJoy-Key11(LT)[255]+Mouse2vJoy-Speed[X=150,Y=0]"),
            };
            bool allValid = true;
            for (QString keyStr : validM2vSpeedKeys) {
                allValid = allValid && QKeyMapper::validateMappingKeyString(keyStr).isValid;
            }
            check(allValid, "validateMappingKeyString accepts valid Mouse2vJoy-Speed[...] and FPS ADS combo forms");

            const QStringList invalidM2vSpeedKeys{
                QStringLiteral("Mouse2vJoy-Speed"),
                QStringLiteral("↑Mouse2vJoy-Speed"),
                QStringLiteral("Mouse2vJoy-Speed[]"),
                QStringLiteral("Mouse2vJoy-Speed[-1]"),
                QStringLiteral("Mouse2vJoy-Speed[50001]"),
                QStringLiteral("Mouse2vJoy-Speed[50%]"),
                QStringLiteral("Mouse2vJoy-Speed[05]"),
                QStringLiteral("Mouse2vJoy-Speed[X=100,X=200]"),
                QStringLiteral("Mouse2vJoy-Speed[100,Y=200]"),
            };
            bool allInvalidRejected = true;
            for (QString keyStr : invalidM2vSpeedKeys) {
                const ValidationResult vr = QKeyMapper::validateMappingKeyString(keyStr);
                allInvalidRejected = allInvalidRejected && !vr.isValid && !vr.errorMessage.isEmpty();
            }
            check(allInvalidRejected, "validateMappingKeyString rejects bare and malformed Mouse2vJoy-Speed forms");

            MAP_KEYDATA adsRow = mapper->createDefaultKeyMappingData(QStringLiteral("Mouse-R"), QStringLiteral("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]"), false);
            bool adsBurst = true, adsLock = false;
            QKeyMapper::computeBurstAndLockEligibility(adsRow, adsBurst, adsLock);
            check(!adsBurst && adsLock, "FPS ADS combo vJoy-Key11(LT)+Mouse2vJoy-Speed[...] disables Burst and preserves Lock");

            bool rsAt0Burst = true, rsAt0Lock = true;
            QKeyMapper::computeBurstAndLockEligibility(m2vRsAt0, rsAt0Burst, rsAt0Lock);
            check(!rsAt0Burst && !rsAt0Lock && !QKeyMapper::validateSendTimingByKeyMapData(m2vRsAt0),
                "normalized vJoy-Mouse2RS@0 matches wildcard burst/lock/send-timing restrictions");

            // Main-window addMapping assembly & failure popup for Mouse2vJoy-Speed.
            auto *oriCombo = mapper->findChild<QComboBox *>(QStringLiteral("orikeyComboBox"));
            auto *mapCombo = mapper->findChild<QComboBox *>(QStringLiteral("mapkeyComboBox"));
            auto *paramEdit = mapper->findChild<QPlainTextEdit *>(QStringLiteral("sendTextPlainTextEdit"));
            auto *addBtn = mapper->findChild<QPushButton *>(QStringLiteral("addmapdataButton"));
            if (oriCombo && mapCombo && paramEdit && addBtn) {
                QKeyMapper::KeyMappingDataList->clear();
                mapper->refreshTabsForSourceTabChange(normal);
                oriCombo->setCurrentText(QStringLiteral("F9"));
                mapCombo->setCurrentText(QString::fromLatin1(MOUSE2VJOY_SPEED_STR));
                paramEdit->setPlainText(QStringLiteral("50001"));
                clearPopupMessageWidget();
                clickMappingButton(addBtn);
                QCoreApplication::processEvents();
                check(QKeyMapper::KeyMappingDataList->isEmpty() && !currentPopupMessageText().isEmpty(),
                    "main-window addMapping rejects invalid Mouse2vJoy-Speed spec with failure popup");

                paramEdit->setPlainText(QStringLiteral("X=150,Y=0"));
                clearPopupMessageWidget();
                clickMappingButton(addBtn);
                QCoreApplication::processEvents();
                check(QKeyMapper::KeyMappingDataList->size() == 1
                    && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == QStringList{QStringLiteral("Mouse2vJoy-Speed[X=150,Y=0]")},
                    "main-window addMapping assembles Mouse2vJoy-Speed[X=150,Y=0] cleanly");
                paramEdit->clear();
                mapper->clearSaveSettingDirty();
            }
        }

        // 6. Live MCP preview/apply for mouse2vjoy_x/y_sensitivity + eligibility guard + open-editor context_busy guard.
        {
            MAP_KEYDATA plainHist = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
            plainHist.Mouse2vJoy_XSensitivity = 777;
            MAP_KEYDATA k2mHist = mapper->createDefaultKeyMappingData(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), false);
            MAP_KEYDATA adsSpeedRow = mapper->createDefaultKeyMappingData(QStringLiteral("Mouse-R"), QStringLiteral("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]"), false);
            MAP_KEYDATA lsEligible = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2LS_STR), QString::fromLatin1(VJOY_MOUSE2LS_STR), false);
            lsEligible.Mouse2vJoy_XSensitivity = 300;
            lsEligible.Mouse2vJoy_YSensitivity = 250;
            MAP_KEYDATA rsAt0Eligible = mapper->createDefaultKeyMappingData(QStringLiteral("vJoy-Mouse2RS@0"), QStringLiteral("vJoy-Mouse2RS@0"), false);
            *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{plainHist, k2mHist, adsSpeedRow, lsEligible, rsAt0Eligible};
            mapper->refreshTabsForSourceTabChange(normal);
            mapper->clearSaveSettingDirty();

            // Direct setter guard on unsupported rows.
            check(!mapper->setMappingSourceRowAdvancedOptions(0, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt, 300, std::nullopt)
                && !mapper->setMappingSourceRowAdvancedOptions(1, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt)
                && !mapper->setMappingSourceRowAdvancedOptions(2, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt, -1, std::nullopt)
                && QKeyMapper::KeyMappingDataList->at(0).Mouse2vJoy_XSensitivity == 777
                && !mapper->m_SaveSettingDirty,
                "setMappingSourceRowAdvancedOptions rejects Mouse2vJoy sensitivity on unsupported rows");

            auto &mcpServer = mapper->m_McpControlDialog->server();
            auto *mcpEnabledCheck = mapper->m_McpControlDialog->findChild<QCheckBox *>(QStringLiteral("mcpEnabled"));
            const bool wasEnabled = mcpServer.isEnabled();
            QString createdPairId;
            QMetaObject::Connection pairConn;
            auto cleanupMcp = qScopeGuard([&]() {
                mapper->closeItemSetupDialog();
                if (pairConn) {
                    QObject::disconnect(pairConn);
                }
                if (!createdPairId.isEmpty()) {
                    mcpServer.revoke(createdPairId);
                }
                if (!wasEnabled && mcpServer.isEnabled()) {
                    if (mcpEnabledCheck != nullptr) {
                        mcpEnabledCheck->setChecked(false);
                    } else {
                        mcpServer.disable();
                    }
                }
            });
            if (!wasEnabled && mcpEnabledCheck != nullptr) {
                mcpEnabledCheck->setChecked(true);
            }
            if (mcpServer.isEnabled()) {
                // Respect AutomationSessionServer's 1000 ms pairing request cooldown after Stage 1A's pairing test.
                Sleep(1100);
                pairConn = QObject::connect(&mcpServer, &QkmAutomation::AutomationSessionServer::pairingRequested, mapper,
                    [&mcpServer](const QkmAutomation::PairingRequest &pending) {
                        mcpServer.approvePairing(pending.requestId, QkmAutomation::Read | QkmAutomation::Configure);
                    });

                QLocalSocket socket;
                socket.connectToServer(mcpServer.pipeName());
                const bool connected = socket.waitForConnected(3000);
                QkmAutomation::FrameReader reader(QkmAutomation::MaxHandshakePayload);

                auto sendFrame = [&](const QJsonObject &obj, quint32 maxBytes) -> bool {
                    QkmAutomation::FrameError err = QkmAutomation::FrameError::None;
                    const QByteArray bytes = QkmAutomation::encodeFrame(obj, maxBytes, err);
                    return err == QkmAutomation::FrameError::None && socket.write(bytes) == bytes.size() && socket.flush();
                };
                auto recvFrame = [&](QJsonObject &out) -> bool {
                    QEventLoop loop;
                    QTimer timer;
                    timer.setSingleShot(true);
                    QkmAutomation::FrameReadResult res = QkmAutomation::FrameReadResult::Incomplete;
                    const auto consume = [&]() {
                        res = reader.read(socket, out);
                        if (res != QkmAutomation::FrameReadResult::Incomplete || socket.state() == QLocalSocket::UnconnectedState) {
                            loop.quit();
                        }
                    };
                    QObject::connect(&socket, &QLocalSocket::readyRead, &loop, consume);
                    QObject::connect(&socket, &QLocalSocket::disconnected, &loop, consume);
                    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
                    consume();
                    if (res == QkmAutomation::FrameReadResult::Incomplete && socket.state() != QLocalSocket::UnconnectedState) {
                        timer.start(3000);
                        loop.exec();
                    }
                    return res == QkmAutomation::FrameReadResult::Message;
                };

                bool pairedReady = false;
                if (connected) {
                    const QByteArray clientNonce = QByteArray::fromHex("223344556677889900aabbccddeeff11223344556677889900aabbccddeeff11");
                    const bool helloSent = sendFrame({
                        {QStringLiteral("type"), QStringLiteral("pair.request")},
                        {QStringLiteral("version"), QkmAutomation::HandshakeVersion},
                        {QStringLiteral("instance"), mcpServer.instanceId()},
                        {QStringLiteral("client_nonce"), QString::fromLatin1(clientNonce.toHex())},
                        {QStringLiteral("client_name"), QStringLiteral("Phase2Mouse2vJoySelfTest")},
                    }, QkmAutomation::MaxHandshakePayload);
                    QJsonObject grant;
                    if (helloSent && recvFrame(grant) && grant.value(QStringLiteral("type")) == QStringLiteral("pair.grant")) {
                        createdPairId = grant.value(QStringLiteral("pair_id")).toString();
                        const quint64 permEpoch = grant.value(QStringLiteral("epoch")).toString().toULongLong();
                        const QByteArray serverNonce = QByteArray::fromHex(grant.value(QStringLiteral("server_nonce")).toString().toLatin1());
                        const QByteArray secret = QByteArray::fromHex(grant.value(QStringLiteral("secret")).toString().toLatin1());
                        const auto own = QkmAutomation::queryProcessIdentity(GetCurrentProcessId());
                        QkmAutomation::AuthBinding binding;
                        binding.instanceId = mcpServer.instanceId();
                        binding.pairId = createdPairId;
                        binding.permissionEpoch = permEpoch;
                        binding.client = own.identity;
                        binding.server = own.identity;
                        binding.clientNonce = clientNonce;
                        const QByteArray confirmProof = QkmAutomation::authenticationProof(
                            binding, serverNonce, QkmAutomation::ProofRole::PairingConfirmation, secret);
                        QJsonObject ready;
                        if (sendFrame({
                                {QStringLiteral("type"), QStringLiteral("pair.confirm")},
                                {QStringLiteral("proof"), QString::fromLatin1(confirmProof.toHex())},
                            }, QkmAutomation::MaxHandshakePayload)
                            && recvFrame(ready)
                            && ready.value(QStringLiteral("type")) == QStringLiteral("ready")) {
                            reader = QkmAutomation::FrameReader(QkmAutomation::MaxFramePayload);
                            socket.setReadBufferSize(QkmAutomation::MaxFramePayload + 4);
                            pairedReady = true;
                        }
                    }
                }
                check(pairedReady, "in-process MCP client paired cleanly for Phase 2 Mouse2vJoy verification");

                if (pairedReady) {
                    int reqSeq = 1;
                    auto callMcp = [&](const QString &method, const QJsonObject &arguments, QJsonObject &replyOut) -> bool {
                        const QString reqId = QStringLiteral("%1").arg(reqSeq++, 32, 16, QLatin1Char('0'));
                        if (!sendFrame({
                                {QStringLiteral("id"), reqId},
                                {QStringLiteral("method"), method},
                                {QStringLiteral("arguments"), arguments},
                            }, QkmAutomation::MaxFramePayload)) {
                            return false;
                        }
                        return recvFrame(replyOut) && replyOut.value(QStringLiteral("id")) == reqId;
                    };

                    const auto queryRefs = [&](QStringList &outRefs) -> bool {
                        outRefs.clear();
                        QJsonObject qResp;
                        if (!callMcp(QStringLiteral("qkm_query"), {{QStringLiteral("entity"), QStringLiteral("mapping_sources")}}, qResp)
                            || !qResp.value(QStringLiteral("ok")).toBool()) return false;
                        const auto res = qResp.value(QStringLiteral("result")).toObject();
                        const QString rev = res.value(QStringLiteral("source_snapshot")).toObject().value(QStringLiteral("revision")).toString();
                        QString tabRef;
                        for (const QJsonValue &srcItem : res.value(QStringLiteral("items")).toArray()) {
                            const QJsonObject obj = srcItem.toObject();
                            if (obj.value(QStringLiteral("row_count")).toInt() == 5) {
                                tabRef = obj.value(QStringLiteral("source_tab_ref")).toString();
                                break;
                            }
                        }
                        if (rev.isEmpty() || tabRef.isEmpty()) return false;
                        QJsonObject mResp;
                        if (!callMcp(QStringLiteral("qkm_query"), {
                                {QStringLiteral("entity"), QStringLiteral("mappings")},
                                {QStringLiteral("source_revision"), rev},
                                {QStringLiteral("source_tab_ref"), tabRef},
                            }, mResp) || !mResp.value(QStringLiteral("ok")).toBool()) return false;
                        for (const QJsonValue &rowVal : mResp.value(QStringLiteral("result")).toObject().value(QStringLiteral("items")).toArray()) {
                            outRefs.append(rowVal.toObject().value(QStringLiteral("source_ref")).toString());
                        }
                        return outRefs.size() == 5;
                    };

                    QJsonObject resp;
                    QStringList refs;
                    const bool haveP2Refs = queryRefs(refs);
                    check(haveP2Refs, "MCP qkm_query returns 5 Phase 2 row refs");
                    if (haveP2Refs) {
                        // Unsupported rows (ordinary, Key2Mouse, Mouse2vJoy-Speed[...]) rejected with unsupported_capability.
                        for (int badRow : {0, 1, 2}) {
                            check(callMcp(QStringLiteral("qkm_preview_changes"), {
                                    {QStringLiteral("action"), QStringLiteral("mapping.update")},
                                    {QStringLiteral("source_ref"), refs.at(badRow)},
                                    {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("mouse2vjoy_x_sensitivity"), 100}}},
                                }, resp)
                                && !resp.value(QStringLiteral("ok")).toBool()
                                && resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")) == QStringLiteral("unsupported_capability")
                                && !mapper->m_SaveSettingDirty,
                                "MCP preview rejects mouse2vjoy_x_sensitivity on unsupported row without dirtying");
                        }

                        // Supported vJoy-Mouse2LS: set X=0 (omitting Y preserves 250).
                        QJsonObject applyResp;
                        check(callMcp(QStringLiteral("qkm_preview_changes"), {
                                {QStringLiteral("action"), QStringLiteral("mapping.update")},
                                {QStringLiteral("source_ref"), refs.at(3)},
                                {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("mouse2vjoy_x_sensitivity"), 0}}},
                            }, resp) && resp.value(QStringLiteral("ok")).toBool()
                            && callMcp(QStringLiteral("qkm_apply_changes"), {
                                {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                            }, applyResp) && applyResp.value(QStringLiteral("ok")).toBool()
                            && QKeyMapper::KeyMappingDataList->at(3).Mouse2vJoy_XSensitivity == 0
                            && QKeyMapper::KeyMappingDataList->at(3).Mouse2vJoy_YSensitivity == 250,
                            "MCP preview+apply sets explicit 0 on vJoy-Mouse2LS while preserving omitted Y");

                        // Supported vJoy-Mouse2RS@0: set X=650, Y=0, then restore X=-1.
                        if (queryRefs(refs)) {
                            check(callMcp(QStringLiteral("qkm_preview_changes"), {
                                    {QStringLiteral("action"), QStringLiteral("mapping.update")},
                                    {QStringLiteral("source_ref"), refs.at(4)},
                                    {QStringLiteral("row_modes"), QJsonObject{
                                        {QStringLiteral("mouse2vjoy_x_sensitivity"), 650},
                                        {QStringLiteral("mouse2vjoy_y_sensitivity"), 0},
                                    }},
                                }, resp) && resp.value(QStringLiteral("ok")).toBool()
                                && callMcp(QStringLiteral("qkm_apply_changes"), {
                                    {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                                }, applyResp) && applyResp.value(QStringLiteral("ok")).toBool()
                                && QKeyMapper::KeyMappingDataList->at(4).Mouse2vJoy_XSensitivity == 650
                                && QKeyMapper::KeyMappingDataList->at(4).Mouse2vJoy_YSensitivity == 0,
                                "MCP preview+apply updates Mouse2vJoy sensitivity on vJoy-Mouse2RS@0");
                        }
                        if (queryRefs(refs)) {
                            check(callMcp(QStringLiteral("qkm_preview_changes"), {
                                    {QStringLiteral("action"), QStringLiteral("mapping.update")},
                                    {QStringLiteral("source_ref"), refs.at(4)},
                                    {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("mouse2vjoy_x_sensitivity"), -1}}},
                                }, resp) && resp.value(QStringLiteral("ok")).toBool()
                                && callMcp(QStringLiteral("qkm_apply_changes"), {
                                    {QStringLiteral("preview_id"), resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("preview_id")).toString()},
                                }, applyResp) && applyResp.value(QStringLiteral("ok")).toBool()
                                && QKeyMapper::KeyMappingDataList->at(4).Mouse2vJoy_XSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT
                                && QKeyMapper::KeyMappingDataList->at(4).Mouse2vJoy_YSensitivity == 0,
                                "MCP preview+apply explicit -1 restores Follow Profile while preserving Y=0");
                        }

                        // Open QItemSetupDialog -> MCP preview MUST keep rejecting with context_busy!
                        if (queryRefs(refs)) {
                            mapper->showItemSetupDialog(normal, 3);
                            QCoreApplication::processEvents();
                            check(callMcp(QStringLiteral("qkm_preview_changes"), {
                                    {QStringLiteral("action"), QStringLiteral("mapping.update")},
                                    {QStringLiteral("source_ref"), refs.at(3)},
                                    {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("mouse2vjoy_x_sensitivity"), 150}}},
                                }, resp)
                                && !resp.value(QStringLiteral("ok")).toBool()
                                && resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")) == QStringLiteral("context_busy"),
                                "MCP preserves context_busy guard while QItemSetupDialog is open");
                            mapper->closeItemSetupDialog();
                        }
                    }
                    socket.disconnectFromServer();
                }
            }
            mapper->clearSaveSettingDirty();
        }

        // 7. M2V-01 + Codex Condition 2 via REAL hook entries (InterceptionMouseHookProc, LowLevelMouseHookProc,
        //    and LowLevelKeyboardHookProc) with entry barriers AFTER passing mappingInputEnabled() / s_Mouse2vJoyHookEnabled:
        //    pause Table A callback -> Worker switches A -> B -> resume A -> verify zero contamination of B's baseline,
        //    report, timer, Hold, or pressedVirtualKeysList, then verify B's first real moves and Hold press/release succeed.
        {
            QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
            QList<ViGEm_ReportData> offlineReports(1);
            const auto prevCfg = worker->gamepadRuntimeConfigSnapshot();
            const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
            const bool prevClosed = QKeyMapper_Worker::s_MappingInputClosed.loadAcquire();
            const bool prevInterceptStart = Interception_Worker::s_InterceptStart;

            MAP_KEYDATA rsRow = mapper->createDefaultKeyMappingData(
                QString::fromLatin1(VJOY_MOUSE2RS_STR), QStringLiteral("vJoy-Mouse2RS@0"), false);
            rsRow.Mouse2vJoy_XSensitivity = 200;
            rsRow.Mouse2vJoy_YSensitivity = 200;
            QList<MAP_KEYDATA> tableB{rsRow};

            auto cfg = prevCfg;
            cfg.mouse2vJoyDirectMode = true;
            cfg.mouse2vJoyLockCursor = false;
            cfg.mouse2vJoyRecenterTimeoutMs = 500;
            worker->updateGamepadRuntimeConfig(cfg);

            static std::atomic<int> s_m2vBarrierStage{0};
            static QSemaphore *s_m2vEnteredSem = nullptr;
            static QSemaphore *s_m2vReleaseSem = nullptr;
            auto entryBarrierFn = [](int stage) {
                if (s_m2vBarrierStage.load(std::memory_order_acquire) == stage) {
                    s_m2vBarrierStage.store(0, std::memory_order_release);
                    if (s_m2vEnteredSem) {
                        s_m2vEnteredSem->release();
                    }
                    if (s_m2vReleaseSem) {
                        s_m2vReleaseSem->tryAcquire(1, 5000);
                    }
                }
            };

            auto restoreHookTest = qScopeGuard([&]() {
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(nullptr, std::memory_order_release);
                s_m2vBarrierStage.store(0, std::memory_order_release);
                s_m2vEnteredSem = nullptr;
                s_m2vReleaseSem = nullptr;
                Interception_Worker::s_InterceptStart = prevInterceptStart;
                QMetaObject::invokeMethod(worker, [&]() {
                    worker->stopMouse2vJoyResetTimerMap();
                    QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(Q_NULLPTR);
                    QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap.clear();
                    QKeyMapper_Worker::clearPressedVirtualKeysList();
                    QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
                    QKeyMapper_Worker::publishMouse2vJoySessionState(false, false);
                    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(prevClosed);
                    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
                }, Qt::BlockingQueuedConnection);
                worker->updateGamepadRuntimeConfig(prevCfg);
            });

            auto activateFreshSession = [&](bool startTimerMove) -> quint64 {
                quint64 newEpoch = 0;
                QMetaObject::invokeMethod(worker, [&]() {
                    worker->stopMouse2vJoyResetTimerMap();
                    offlineReports[0] = ViGEm_ReportData{};
                    QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(&offlineReports);
                    QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(tableB);
                    QKeyMapper_Worker::publishMouse2vJoySessionState(false);
                    newEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
                    QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
                    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
                    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
                    if (startTimerMove) {
                        worker->onMouseMove(10, -5, INITIAL_MOUSE_INDEX, newEpoch);
                    }
                }, Qt::BlockingQueuedConnection);
                return newEpoch;
            };

            auto inspectWorkerState = [&](SHORT &outRx, SHORT &outRy, bool &outTimerActive) {
                QMetaObject::invokeMethod(worker, [&]() {
                    outRx = offlineReports[0].xusb_report.sThumbRX;
                    outRy = offlineReports[0].xusb_report.sThumbRY;
                    outTimerActive = worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX);
                }, Qt::BlockingQueuedConnection);
            };

            // 7a. Real LowLevelMouseHookProc(WM_MOUSEMOVE) entry paused after enabled checks -> switch A -> B -> resume A.
            {
                Interception_Worker::s_InterceptStart = false;
                (void)activateFreshSession(false);
                QSemaphore entered, release;
                s_m2vEnteredSem = &entered;
                s_m2vReleaseSem = &release;
                s_m2vBarrierStage.store(2, std::memory_order_release);
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(entryBarrierFn, std::memory_order_release);

                std::thread staleLowLevelThread([]() {
                    MSLLHOOKSTRUCT ms{};
                    ms.pt.x = 999;
                    ms.pt.y = 999;
                    QKeyMapper_Worker::LowLevelMouseHookProc(HC_ACTION, WM_MOUSEMOVE, reinterpret_cast<LPARAM>(&ms));
                });
                const bool reachedBarrier = entered.tryAcquire(1, 5000);
                (void)activateFreshSession(false); // Switch to Table B while A is paused after enabled checks!
                release.release();
                staleLowLevelThread.join();
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(nullptr, std::memory_order_release);

                SHORT rx = -1, ry = -1;
                bool timerActive = true;
                inspectWorkerState(rx, ry, timerActive);
                check(reachedBarrier && rx == 0 && ry == 0 && !timerActive,
                    "M2V-01: real LowLevelMouseHookProc paused after enabled check cannot contaminate Table B report/timer");

                // Table B's real first move establishes baseline (100,100) (NOT 999,999!), second move (115,90) yields (15,-10).
                MSLLHOOKSTRUCT msB1{};
                msB1.pt.x = 100;
                msB1.pt.y = 100;
                QKeyMapper_Worker::LowLevelMouseHookProc(HC_ACTION, WM_MOUSEMOVE, reinterpret_cast<LPARAM>(&msB1));
                inspectWorkerState(rx, ry, timerActive);
                const bool baselineClean = (rx == 0 && ry == 0);

                MSLLHOOKSTRUCT msB2{};
                msB2.pt.x = 115;
                msB2.pt.y = 90;
                QKeyMapper_Worker::LowLevelMouseHookProc(HC_ACTION, WM_MOUSEMOVE, reinterpret_cast<LPARAM>(&msB2));
                inspectWorkerState(rx, ry, timerActive);
                check(baselineClean && rx == 3000 && ry == 2000 && timerActive,
                    "M2V-01: Table B first real LowLevelMouseHookProc baseline and delta succeed cleanly after stale A");
            }

            // 7b. Real InterceptionMouseHookProc(EVENT_MOUSEMOVE) entry paused after enabled checks -> switch A -> B -> resume A.
            {
                (void)activateFreshSession(false);
                QSemaphore entered, release;
                s_m2vEnteredSem = &entered;
                s_m2vReleaseSem = &release;
                s_m2vBarrierStage.store(1, std::memory_order_release);
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(entryBarrierFn, std::memory_order_release);

                std::thread staleInterceptionThread([]() {
                    QKeyMapper_Worker::InterceptionMouseHookProc(
                        QKeyMapper_Worker::EVENT_MOUSEMOVE, 40, -30, 0, 0, 0, INITIAL_MOUSE_INDEX);
                });
                const bool reachedBarrier = entered.tryAcquire(1, 5000);
                (void)activateFreshSession(false); // Switch to Table B while A is paused after enabled checks!
                release.release();
                staleInterceptionThread.join();
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(nullptr, std::memory_order_release);

                SHORT rx = -1, ry = -1;
                bool timerActive = true;
                inspectWorkerState(rx, ry, timerActive);
                check(reachedBarrier && rx == 0 && ry == 0 && !timerActive,
                    "M2V-01: real InterceptionMouseHookProc paused after enabled check cannot contaminate Table B report/timer");

                // Table B's real Interception move updates report and starts recenter timer.
                QKeyMapper_Worker::InterceptionMouseHookProc(
                    QKeyMapper_Worker::EVENT_MOUSEMOVE, 10, -5, 0, 0, 0, INITIAL_MOUSE_INDEX);
                inspectWorkerState(rx, ry, timerActive);
                check(rx == 2000 && ry == 1000 && timerActive,
                    "M2V-01: Table B real InterceptionMouseHookProc move updates report and timer after stale A");
            }

            // 7c. Real LowLevelKeyboardHookProc(VK_MOUSE2VJOY_HOLD) paused after enabled check -> switch A -> B -> resume A,
            //     then Table B's real Hold KEY_DOWN & KEY_UP succeed and stop/restart Worker recenter timer.
            {
                (void)activateFreshSession(false);
                QSemaphore entered, release;
                s_m2vEnteredSem = &entered;
                s_m2vReleaseSem = &release;
                s_m2vBarrierStage.store(3, std::memory_order_release);
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(entryBarrierFn, std::memory_order_release);

                KBDLLHOOKSTRUCT kbdHold{};
                kbdHold.vkCode = VK_MOUSE2VJOY_HOLD;
                kbdHold.flags = LLKHF_EXTENDED | LLKHF_INJECTED;
                kbdHold.dwExtraInfo = VIRTUAL_CUSTOM_KEYS | USHRT_MAX;

                std::thread staleHoldThread([kbdHold]() mutable {
                    QKeyMapper_Worker::LowLevelKeyboardHookProc(
                        HC_ACTION, WM_KEYDOWN, reinterpret_cast<LPARAM>(&kbdHold));
                });
                const bool reachedBarrier = entered.tryAcquire(1, 5000);
                (void)activateFreshSession(true); // Switch to Table B and start B's recenter timer!
                release.release();
                staleHoldThread.join();
                QKeyMapper_Worker::s_Mouse2vJoyEntryBarrierHook.store(nullptr, std::memory_order_release);

                SHORT rx = 0, ry = 0;
                bool timerActiveBeforeHold = false;
                inspectWorkerState(rx, ry, timerActiveBeforeHold);
                check(reachedBarrier && !QKeyMapper_Worker::s_Mouse2vJoy_Hold
                    && !QKeyMapper_Worker::isPressedVirtualKeysContains(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR))
                    && timerActiveBeforeHold,
                    "real LowLevelKeyboardHookProc Hold paused after enabled check leaves zero residue in Table B");

                // Table B first Hold KEY_DOWN through real LowLevelKeyboardHookProc.
                const LRESULT downRes = QKeyMapper_Worker::LowLevelKeyboardHookProc(
                    HC_ACTION, WM_KEYDOWN, reinterpret_cast<LPARAM>(&kbdHold));
                bool timerActiveDuringHold = true;
                inspectWorkerState(rx, ry, timerActiveDuringHold);
                check(downRes == static_cast<LRESULT>(TRUE)
                    && QKeyMapper_Worker::s_Mouse2vJoy_Hold
                    && QKeyMapper_Worker::isPressedVirtualKeysContains(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR))
                    && !timerActiveDuringHold,
                    "Table B first Mouse2vJoy-Hold KEY_DOWN via real LowLevelKeyboardHookProc sets Hold and stops worker timer");

                // Table B Hold KEY_UP through real LowLevelKeyboardHookProc.
                const LRESULT upRes = QKeyMapper_Worker::LowLevelKeyboardHookProc(
                    HC_ACTION, WM_KEYUP, reinterpret_cast<LPARAM>(&kbdHold));
                bool timerActiveAfterHold = false;
                inspectWorkerState(rx, ry, timerActiveAfterHold);
                check(upRes == static_cast<LRESULT>(TRUE)
                    && !QKeyMapper_Worker::s_Mouse2vJoy_Hold
                    && !QKeyMapper_Worker::isPressedVirtualKeysContains(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR))
                    && timerActiveAfterHold,
                    "Table B Mouse2vJoy-Hold KEY_UP via real LowLevelKeyboardHookProc clears Hold and restarts worker timer");
            }
        }

        // 8. M2V-03: Main-table inline edit clears incompatible Burst (while preserving legal Lock) across
        //    source row, UI checkboxes, active runtime list, and INI save/reload.
        {
            mapper->closeItemSetupDialog();
            MAP_KEYDATA r0 = mapper->createDefaultKeyMappingData(QStringLiteral("F1"), QStringLiteral("A"), false);
            r0.Burst = true;
            r0.Lock = false;
            MAP_KEYDATA r1 = mapper->createDefaultKeyMappingData(QStringLiteral("F2"), QStringLiteral("B"), false);
            r1.Burst = true;
            r1.Lock = true;
            MAP_KEYDATA r2 = mapper->createDefaultKeyMappingData(QStringLiteral("F3"), QStringLiteral("C"), false);
            r2.Burst = true;
            r2.Lock = true;
            *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{r0, r1, r2};
            mapper->refreshTabsForSourceTabChange(normal);
            mapper->clearSaveSettingDirty();

            auto *table = mapper->m_KeyMappingDataTable;
            check(table != Q_NULLPTR && table->rowCount() == 3, "M2V-03: main table initialized with 3 Burst-enabled rows");
            if (table != Q_NULLPTR && table->rowCount() == 3) {
                table->item(0, MAPPING_KEY_COLUMN)->setText(QStringLiteral("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]"));
                table->item(1, MAPPING_KEY_COLUMN)->setText(QStringLiteral("Mouse2vJoy-Speed[120]"));
                table->item(2, ORIGINAL_KEY_COLUMN)->setText(QString::fromLatin1(VJOY_MOUSE2RS_STR));
                QCoreApplication::processEvents();

                const auto &s0 = QKeyMapper::KeyMappingDataList->at(0);
                const auto &s1 = QKeyMapper::KeyMappingDataList->at(1);
                const auto &s2 = QKeyMapper::KeyMappingDataList->at(2);
                check(!s0.Burst && !s0.Lock
                    && s0.Pure_MappingKeys.contains(QStringLiteral("Mouse2vJoy-Speed[120]"))
                    && !s1.Burst && s1.Lock
                    && s1.Pure_MappingKeys.contains(QStringLiteral("Mouse2vJoy-Speed[120]"))
                    && !s2.Burst && !s2.Lock,
                    "M2V-03: inline edit clears incompatible Burst on speed/Mouse2vJoy rows while preserving legal Lock");

                const auto *b0 = table->item(0, BURST_MODE_COLUMN);
                const auto *l0 = table->item(0, LOCK_COLUMN);
                const auto *b1 = table->item(1, BURST_MODE_COLUMN);
                const auto *l1 = table->item(1, LOCK_COLUMN);
                check(b0 && b0->checkState() == Qt::Unchecked && !(b0->flags() & Qt::ItemIsEnabled)
                    && l0 && l0->checkState() == Qt::Unchecked && (l0->flags() & Qt::ItemIsEnabled)
                    && b1 && b1->checkState() == Qt::Unchecked && !(b1->flags() & Qt::ItemIsEnabled)
                    && l1 && l1->checkState() == Qt::Checked && (l1->flags() & Qt::ItemIsEnabled),
                    "M2V-03: UI checkboxes reflect cleared disabled Burst and legal enabled Lock");

                mapper->buildActiveKeyMappingDataList();
                check(QKeyMapper::s_ActiveKeyMappingDataList.size() == 3
                    && !QKeyMapper::s_ActiveKeyMappingDataList.at(0).Burst
                    && !QKeyMapper::s_ActiveKeyMappingDataList.at(0).Lock
                    && !QKeyMapper::s_ActiveKeyMappingDataList.at(1).Burst
                    && QKeyMapper::s_ActiveKeyMappingDataList.at(1).Lock
                    && !QKeyMapper::s_ActiveKeyMappingDataList.at(2).Burst
                    && !QKeyMapper::s_ActiveKeyMappingDataList.at(2).Lock,
                    "M2V-03: active runtime list inherits cleared Burst and preserved legal Lock");

                const QString m2v03Profile = QStringLiteral("Phase2M2V03InlineEdit");
                const auto m2v03Vals = mapper->collectMappingTableSaveValues();
                QSettings m2v03Ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(m2v03Ini);
                m2v03Ini.beginGroup(m2v03Profile);
                for (auto it = m2v03Vals.begin(); it != m2v03Vals.end(); ++it) {
                    m2v03Ini.setValue(it.key(), it.value());
                }
                m2v03Ini.endGroup();
                m2v03Ini.sync();
                QKeyMapper::KeyMappingDataList->clear();
                mapper->loadKeyMapSetting(m2v03Profile, false, true);
                check(QKeyMapper::KeyMappingDataList != Q_NULLPTR && QKeyMapper::KeyMappingDataList->size() == 3
                    && !QKeyMapper::KeyMappingDataList->at(0).Burst && !QKeyMapper::KeyMappingDataList->at(0).Lock
                    && !QKeyMapper::KeyMappingDataList->at(1).Burst && QKeyMapper::KeyMappingDataList->at(1).Lock
                    && !QKeyMapper::KeyMappingDataList->at(2).Burst && !QKeyMapper::KeyMappingDataList->at(2).Lock,
                    "M2V-03: INI save and reload persist Burst=false and legal Lock=true after inline edit");
                m2v03Ini.remove(m2v03Profile);
                m2v03Ini.sync();
                mapper->clearSaveSettingDirty();
            }
        }

        // 9. M2V-04: Fn toggle with misaligned display vs active runtime indices (disabled row 0 shifts enabled
        //    Mouse2vJoy-Speed row from display row 1 to runtime index 0) must only toggle Lock and never set Burst.
        {
            MAP_KEYDATA disabledOrdinary = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
            disabledOrdinary.Disabled = true;
            disabledOrdinary.Burst = false;
            disabledOrdinary.Lock = false;

            MAP_KEYDATA speedRow = mapper->createDefaultKeyMappingData(QStringLiteral("F1"), QStringLiteral("Mouse2vJoy-Speed[120]"), false);
            speedRow.Disabled = false;
            speedRow.DisableFnKeySwitch = false;
            speedRow.Burst = false;
            speedRow.Lock = false;

            MAP_KEYDATA rsRow = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2RS_STR), QStringLiteral("vJoy-Mouse2RS@0"), false);
            rsRow.Disabled = false;
            rsRow.Burst = false;
            rsRow.Lock = false;

            *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{disabledOrdinary, speedRow, rsRow};
            mapper->refreshTabsForSourceTabChange(normal);
            mapper->buildActiveKeyMappingDataList();

            QList<MAP_KEYDATA> *sourceTabRows = QKeyMapper::s_KeyMappingTabInfoList.at(normal).KeyMappingData;
            const bool layoutAligned = (sourceTabRows != Q_NULLPTR && sourceTabRows->size() == 3
                && QKeyMapper::s_ActiveKeyMappingDataList.size() == 2
                && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Original_Key == QStringLiteral("F1"));
            check(layoutAligned, "M2V-04: disabled row 0 shifts enabled Mouse2vJoy-Speed row to active runtime index 0");

            if (layoutAligned) {
                const quint64 fnEpoch = QKeyMapper_Worker::currentKey2MouseSessionEpoch();
                QKeyMapper::KeyMappingDataList = &QKeyMapper::s_ActiveKeyMappingDataList;
                auto restoreListPtr = qScopeGuard([&]() {
                    QKeyMapper::restoreKeyMappingDataListPointer();
                    mapper->clearSaveSettingDirty();
                });

                QKeyMapper::switchBurstAndLockState(0, fnEpoch, &QKeyMapper::s_ActiveKeyMappingDataList, QStringLiteral("F1"));
                QCoreApplication::processEvents();
                check(!QKeyMapper::s_ActiveKeyMappingDataList.at(0).Burst
                    && QKeyMapper::s_ActiveKeyMappingDataList.at(0).Lock
                    && !sourceTabRows->at(1).Burst && sourceTabRows->at(1).Lock
                    && !sourceTabRows->at(0).Burst && !sourceTabRows->at(0).Lock
                    && !sourceTabRows->at(2).Burst && !sourceTabRows->at(2).Lock,
                    "M2V-04: first Fn toggle on runtime index 0 toggles Lock only and keeps Burst=false without touching row 0/2");

                QKeyMapper::switchBurstAndLockState(0, fnEpoch, &QKeyMapper::s_ActiveKeyMappingDataList, QStringLiteral("F1"));
                QCoreApplication::processEvents();
                check(!QKeyMapper::s_ActiveKeyMappingDataList.at(0).Burst
                    && !QKeyMapper::s_ActiveKeyMappingDataList.at(0).Lock
                    && !sourceTabRows->at(1).Burst && !sourceTabRows->at(1).Lock
                    && !sourceTabRows->at(0).Burst && !sourceTabRows->at(0).Lock
                    && !sourceTabRows->at(2).Burst && !sourceTabRows->at(2).Lock,
                    "M2V-04: second Fn toggle returns Lock=false and keeps Burst=false on both runtime and source rows");
            }
        }
    }
#endif

    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("saved_fault_reproduced"), false}, {QStringLiteral("formal_mcp"), false},
        {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::serialization(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        return {{QStringLiteral("passed"), false}, {QStringLiteral("reason"), QStringLiteral("An owned out runtime is required")}};
    }
    const QString group = QStringLiteral("Map67Save");
    const QString macroKey = group + QLatin1Char('/') + QLatin1String(MACROLIST);
    const QString notesKey = group + QLatin1Char('/') + QLatin1String(SYNCGROUPNOTES);
    const auto disk = [] {
        QFile ini(QString::fromLatin1(CONFIG_FILENAME));
        return ini.open(QIODevice::ReadOnly) ? ini.readAll() : QByteArray();
    };
    const auto beforeDisk = disk();
    check(!beforeDisk.isEmpty(), "owned INI exists before serialization");
    const bool beforeDirty = mapper->m_SaveSettingDirty;
    const auto keepRules = qScopeGuard([rules = QKeyMapper::s_IgnoreWindowInfoMap] { QKeyMapper::s_IgnoreWindowInfoMap = rules; });
    const auto keepMacros = qScopeGuard([macros = QKeyMapper::s_MappingMacroList] { QKeyMapper::s_MappingMacroList = macros; });
    const auto keepUniversal = qScopeGuard([macros = QKeyMapper::s_UniversalMappingMacroList] { QKeyMapper::s_UniversalMappingMacroList = macros; });
    const auto keepNotes = qScopeGuard([mapper, notes = mapper->m_FloatingButtonSyncGroupNotes] { mapper->m_FloatingButtonSyncGroupNotes = notes; });
    IgnoreWindowInfo rule;
    rule.ruleName = QStringLiteral("Z-规则😀");
    rule.processName = QStringLiteral("example.exe");
    rule.windowTitle = QStringLiteral("日本語\n\"窗口\"");
    rule.className = QStringLiteral("TestClass");
    rule.description = QStringLiteral("note\\path");
    rule.processNameMatchType = WindowInfoMatchType::RegexMatch;
    rule.windowTitleMatchType = WindowInfoMatchType::Equals;
    rule.classNameMatchType = WindowInfoMatchType::EndsWith;
    rule.disabled = true;
    OrderedMap<QString, IgnoreWindowInfo> rules;
    rules.insert(rule.ruleName, rule);
    IgnoreWindowInfo second;
    second.ruleName = QStringLiteral("A-second");
    rules.insert(second.ruleName, second);
    const QVariantList expectedRules{
        QVariantMap{{"ruleName", QStringLiteral("Z-规则😀")}, {"processName", "example.exe"},
            {"windowTitle", QStringLiteral("日本語\n\"窗口\"")}, {"className", "TestClass"},
            {"description", "note\\path"}, {"processNameMatchType", 5}, {"windowTitleMatchType", 1},
            {"classNameMatchType", 4}, {"disabled", true}},
        QVariantMap{{"ruleName", "A-second"}, {"processName", ""}, {"windowTitle", ""}, {"className", ""},
            {"description", ""}, {"processNameMatchType", 2}, {"windowTitleMatchType", 2},
            {"classNameMatchType", 0}, {"disabled", false}}};
    MappingMacroData macro;
    macro.MappingMacro = QStringLiteral("B⏱25»C");
    macro.Category = QStringLiteral("分类／Category");
    macro.Note = QStringLiteral("日本語😀\n\"note\"");
    macro.MacroComments = QStringList{QStringLiteral("前"), QString(), QStringLiteral("後\\tail")};
    OrderedMap<QString, MappingMacroData> macros;
    macros.insert(QStringLiteral("Z-宏"), macro);
    macros.insert(QStringLiteral("A-empty"), MappingMacroData());
    const QVariantList expectedMacros{
        QVariantMap{{MACROLIST_FIELD_MACRONAME, QStringLiteral("Z-宏")}, {MACROLIST_FIELD_MACROCONTENT, QStringLiteral("B⏱25»C")},
            {MACROLIST_FIELD_MACROCATEGORY, QStringLiteral("分类／Category")}, {MACROLIST_FIELD_MACRONOTE, QStringLiteral("日本語😀\n\"note\"")},
            {MACROLIST_FIELD_MACROCOMMENTS, QVariantList{QStringLiteral("前"), QString(), QStringLiteral("後\\tail")}}},
        QVariantMap{{MACROLIST_FIELD_MACRONAME, "A-empty"}, {MACROLIST_FIELD_MACROCONTENT, ""},
            {MACROLIST_FIELD_MACROCATEGORY, ""}, {MACROLIST_FIELD_MACRONOTE, ""}, {MACROLIST_FIELD_MACROCOMMENTS, QVariantList()}}};
    OrderedMap<QString, MappingMacroData> universal;
    universal.insert(QStringLiteral("A-empty"), MappingMacroData());
    const QVariantList expectedUniversal{expectedMacros.last()};
    const QHash<int, QString> notes{{7, QStringLiteral("联动😀\n日本語")}, {999, QStringLiteral("末尾\\\"")}, {8, QString()}};
    const auto expectedNotes = [](const QVariantList &values) {
        QHash<int, QString> actual;
        for (const auto &value : values) {
            const auto map = value.toMap();
            if (map.size() != 2 || map.value(SYNCGROUPNOTES_FIELD_NOTE).toString().isEmpty()) return false;
            actual.insert(map.value(SYNCGROUPNOTES_FIELD_GROUPID).toInt(), map.value(SYNCGROUPNOTES_FIELD_NOTE).toString());
        }
        return values.size() == 2 && actual == QHash<int, QString>{{7, QStringLiteral("联动😀\n日本語")}, {999, QStringLiteral("末尾\\\"")}};
    };
    check(mapper->serializeIgnoreRules(rules) == expectedRules, "ignore rules preserve every field, enum, Unicode and insertion order");
    const auto capturedMacros = mapper->serializeMappingMacros(macros);
    check(capturedMacros == expectedMacros
        && capturedMacros.first().toMap().value(MACROLIST_FIELD_MACROCOMMENTS).userType() == QMetaType::QVariantList,
        "macro fields, insertion order and QVariantList comments retain empty entries");
    check(expectedNotes(mapper->serializeSyncGroupNotes(notes)), "notes preserve group IDs and omit only empty notes");
    macros[QStringLiteral("Z-宏")].MacroComments[0] = QStringLiteral("changed");
    check(capturedMacros == expectedMacros, "serialized values do not retain mutable source aliases");
    macros[QStringLiteral("Z-宏")] = macro;
    check(disk() == beforeDisk && mapper->m_SaveSettingDirty == beforeDirty, "pure serialization does not change disk or dirty");
    const auto seed = [&] {
        QKeyMapper::s_IgnoreWindowInfoMap = rules;
        QKeyMapper::s_MappingMacroList = macros;
        QKeyMapper::s_UniversalMappingMacroList = universal;
        mapper->m_FloatingButtonSyncGroupNotes = notes;
    };
    const auto save = [&] {
        mapper->saveIgnoreRulesToINI();
        mapper->saveMacroListToINI(group);
        mapper->saveUniversalMacroListToINI();
        mapper->saveSyncGroupNotesToINI(group);
    };
    const auto load = [&] {
        mapper->loadIgnoreRulesFromINI();
        mapper->loadMacroListFromINI(group);
        mapper->loadUniversalMacroListFromINI();
        mapper->loadSyncGroupNotesFromINI(group);
    };
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    const auto otherValues = [&] {
        const QSet<QString> ownKeys{QString::fromLatin1(IGNOREWINDOWINFO_RULES), macroKey,
            QString::fromLatin1(MACROLIST_UNIVERSAL), notesKey};
        QVariantMap values;
        const auto keys = ini.allKeys();
        for (const auto &key : keys) if (!ownKeys.contains(key)) values.insert(key, ini.value(key));
        return values;
    };
    const auto beforeOtherValues = otherValues();
    if (!cold) { seed(); save(); }
    ini.sync();
    check(ini.status() == QSettings::NoError && ini.value(IGNOREWINDOWINFO_RULES).toList() == expectedRules
        && ini.value(macroKey).toList() == expectedMacros && ini.value(MACROLIST_UNIVERSAL).toList() == expectedUniversal
        && expectedNotes(ini.value(notesKey).toList()), cold ? "cold process reads actual persisted payloads" : "existing save wrappers write exact expected payloads");
    QKeyMapper::s_IgnoreWindowInfoMap.clear(); QKeyMapper::s_MappingMacroList.clear();
    QKeyMapper::s_UniversalMappingMacroList.clear(); mapper->m_FloatingButtonSyncGroupNotes.clear();
    load();
    check(mapper->serializeIgnoreRules(QKeyMapper::s_IgnoreWindowInfoMap) == expectedRules
        && mapper->serializeMappingMacros(QKeyMapper::s_MappingMacroList) == expectedMacros
        && mapper->serializeMappingMacros(QKeyMapper::s_UniversalMappingMacroList) == expectedUniversal
        && expectedNotes(mapper->serializeSyncGroupNotes(mapper->m_FloatingButtonSyncGroupNotes)),
        "existing loaders restore rules, both macro scopes and group notes");
    if (!cold) {
        const auto savedDisk = disk();
        mapper->saveMacroListToINI(QString()); mapper->saveSyncGroupNotesToINI(QString());
        ini.sync();
        check(disk() == savedDisk, "empty profile names remain no-ops");
        QKeyMapper::s_IgnoreWindowInfoMap.clear(); QKeyMapper::s_MappingMacroList.clear();
        QKeyMapper::s_UniversalMappingMacroList.clear(); mapper->m_FloatingButtonSyncGroupNotes.clear();
        save(); ini.sync();
        check(ini.status() == QSettings::NoError && ini.contains(IGNOREWINDOWINFO_RULES) && ini.contains(macroKey)
            && ini.contains(MACROLIST_UNIVERSAL) && ini.contains(notesKey)
            && ini.value(IGNOREWINDOWINFO_RULES).toList().isEmpty() && ini.value(macroKey).toList().isEmpty()
            && ini.value(MACROLIST_UNIVERSAL).toList().isEmpty() && ini.value(notesKey).toList().isEmpty(),
            "empty lists overwrite stale data in all four save paths");
        load();
        check(QKeyMapper::s_IgnoreWindowInfoMap.isEmpty() && QKeyMapper::s_MappingMacroList.isEmpty()
            && QKeyMapper::s_UniversalMappingMacroList.isEmpty() && mapper->m_FloatingButtonSyncGroupNotes.isEmpty(),
            "empty payloads restore as empty, without default rules or stale rows");
        seed(); save(); ini.sync();
        check(ini.status() == QSettings::NoError, "final payload is flushed for an independent cold process");
    } else check(disk() == beforeDisk, "cold verification does not rewrite the INI");
    check(otherValues() == beforeOtherValues, "auxiliary saving changes no unrelated profile or global key");
    check(mapper->m_SaveSettingDirty == beforeDirty, "auxiliary persistence retains the existing dirty behavior");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("cold"), cold}, {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::uiLocalization(QKeyMapper *mapper)
{
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const int language = qEnvironmentVariableIntValue("QKM_UI_LANGUAGE");
    if (language < 0 || language > 2 || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE
        || !QDir::currentPath().contains(QStringLiteral("/out/"))) return {{QStringLiteral("passed"), false}};
    const QStringList locales{QStringLiteral("zh_CN"), QStringLiteral("en_US"), QStringLiteral("ja_JP")};
    QTranslator expected;
    if (!expected.load(QDir(qEnvironmentVariable("QKM_UI_QM_DIRECTORY")).filePath(
            QStringLiteral("QKeyMapper_%1.qm").arg(locales.at(language))))) return {{QStringLiteral("passed"), false}};
    const auto translation = [&](const char *context, const char *source) {
        const QString text = expected.translate(context, source);
        return text.isEmpty() ? QString::fromUtf8(source) : text;
    };
    auto *selector = mapper->findChild<QComboBox *>(QStringLiteral("languageComboBox"));
    auto *entry = mapper->m_GeneralAdvancedDialog->findChild<QPushButton *>(QStringLiteral("mcpControlButton"));
    auto *button = mapper->findChild<QToolButton *>(QStringLiteral("keymapButton"));
    if (!selector || !entry || !button) return {{QStringLiteral("passed"), false}};
    if (selector->currentIndex() == language) mapper->reloadUILanguage();
    else selector->setCurrentIndex(language);
    const QString title = translation("QkmAutomation::ControlDialog", "Agent / MCP Control");
    check(entry->text() == title && mapper->m_McpControlDialog->windowTitle() == title,
        "actual advanced entry and control title use the embedded formal QM");
    // Tray captions are refreshed lazily by the existing context-menu activation handler.
    emit mapper->m_SysTrayIcon->activated(QSystemTrayIcon::Context);
    check(mapper->m_TrayIconMenu_McpAction && mapper->m_TrayIconMenu_McpAction->text() == title,
        "actual tray action uses the same formal translation");
    mapper->m_SysTrayIconMenu->hide();
    check(entry->focusPolicy() == Qt::NoFocus && !entry->autoDefault() && !entry->isDefault(),
        "actual advanced entry has the selected focus and default policy");
    const quint64 sourceEpoch = mapper->m_AutomationSourceEpoch;
    const auto phase = mapper->m_mappingStopPhase;
    const bool inputClosed = QKeyMapper_Worker::s_MappingInputClosed.loadAcquire();
    const quint64 work = SendInputWorkItem::outstanding();
    const QString tooltip = button->toolTip();
    {
        QScopedValueRollback<decltype(mapper->m_KeyMapStatus)> state(mapper->m_KeyMapStatus, QKeyMapper::KEYMAP_STOPPING);
        QScopedValueRollback<bool> timeout(mapper->m_mappingStopTimedOut, false);
        mapper->updateMappingStopButtonTooltip();
        check(button->toolTip() == translation("QKeyMapper", "Mapping cleanup is pending. Editing and restarting remain disabled."),
            "pending stop display uses the formal QM without beginning a stop");
        const auto busy = mapper->prepareMappingAddition(QKeyMapper::s_KeyMappingTabWidgetCurrentIndex, 0, QStringLiteral("A"), QStringLiteral("B"));
        check(busy.errorCode == QStringLiteral("context_busy") && busy.errorMessage == translation("QKeyMapper",
            "Mapping edits require idle state and completed stop cleanup. Close the current modal dialog and try again."),
            "existing busy guard reports its formal translation without an edit");
        mapper->m_mappingStopTimedOut = true;
        mapper->setUILanguage(language);
        check(button->toolTip() == translation("QKeyMapper", "Stop wait timed out. Cleanup continues; editing and restarting remain disabled."),
            "language refresh retains the timeout display state");
    }
    button->setToolTip(tooltip);
    check(mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && mapper->m_mappingStopPhase == phase
        && mapper->m_AutomationSourceEpoch == sourceEpoch && SendInputWorkItem::outstanding() == work
        && QKeyMapper_Worker::s_MappingInputClosed.loadAcquire() == inputClosed,
        "display checks restore state and do not alter source or work admission");
    const auto stale = mapper->prepareMappingAddition(QKeyMapper::s_KeyMappingTabWidgetCurrentIndex, -1, QStringLiteral("A"), QStringLiteral("B"));
    check(stale.errorCode == QStringLiteral("invalid_arguments") && stale.errorMessage == translation("QKeyMapper",
        "The mapping target or conflicts changed. Review the operation again."), "stale-context explanation uses its formal QM");
    mapper->m_GeneralAdvancedDialog->show();
    clickMappingButton(entry);
    check(mapper->m_McpControlDialog->isVisible() && !mapper->m_McpControlDialog->server().isEnabled(),
        "actual advanced entry opens the disabled control window by Qt mouse events");
    auto *close = mapper->m_McpControlDialog->findChild<QPushButton *>(QStringLiteral("mcpClose"));
    check(close && close->text() == translation("QkmAutomation::ControlDialog", "Close"), "actual Close caption uses its formal QM");
    if (close) clickMappingButton(close);
    check(!mapper->m_McpControlDialog->isVisible() && !mapper->m_McpControlDialog->server().isEnabled(),
        "actual Close button closes the window without toggling the interface");
    clickMappingButton(entry);
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("language"), language},
        {QStringLiteral("pid"), int(GetCurrentProcessId())}, {QStringLiteral("advanced_hwnd"), QString::number(quintptr(mapper->m_GeneralAdvancedDialog->winId()))},
        {QStringLiteral("control_hwnd"), QString::number(quintptr(mapper->m_McpControlDialog->winId()))},
        {QStringLiteral("mapping_started"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::generalSave(QKeyMapper *mapper, bool rich)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        return {{QStringLiteral("passed"), false}, {QStringLiteral("reason"), QStringLiteral("An owned out runtime is required")}};
    }
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
    auto *language = mapper->findChild<QComboBox *>(QStringLiteral("languageComboBox"));
    auto *startup = mapper->findChild<QCheckBox *>(QStringLiteral("startupAutoMonitoringCheckBox"));
    int target = QKeyMapper::firstNormalMappingTabIndex();
    if (!name || !save || !language || !startup || target < 0) return {{QStringLiteral("passed"), false}};
    mapper->forceSwitchKeyMappingTabWidgetIndex(target);
    *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false)};
    if (rich) {
        const bool attached = qEnvironmentVariableIntValue("QKM_LIFECYCLE_COMMON_ATTACHED") == 1;
        mapper->m_MappingAdvancedDialog->setCommonMappingTableEnabled(attached);
        mapper->updateCommonMappingTabVisibility();
        target = QKeyMapper::firstNormalMappingTabIndex();
        if (target < 0) return {{QStringLiteral("passed"), false}};
        mapper->forceSwitchKeyMappingTabWidgetIndex(target);
        *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false)};
        if (!mapper->addTabToKeyMappingTabWidget(QStringLiteral("Map67序列"), false)
            || !mapper->addTabToKeyMappingTabWidget(QStringLiteral("Map67空"), false)) return {{QStringLiteral("passed"), false}};
        MAP_KEYDATA sequence = mapper->createDefaultKeyMappingData(QStringLiteral("F13"), QStringLiteral("C»D"), false);
        sequence.MappingKeys_KeyUp = QStringList{QStringLiteral("E"), QStringLiteral("F")};
        sequence.Pure_MappingKeys_KeyUp = sequence.MappingKeys_KeyUp;
        sequence.MappingKeys_Comments = QStringList{QStringLiteral("中文😀\npress"), QString()};
        sequence.MappingKeys_KeyUp_Comments = QStringList{QStringLiteral("release\\0"), QStringLiteral("日本語")};
        sequence.Note = QStringLiteral("note\n第二行");
        sequence.Category = QStringLiteral("类别α");
        sequence.FloatingButton_Label = QStringLiteral("labelα");
        sequence.FloatingButton_ButtonColor = QColor(QStringLiteral("#123456"));
        sequence.FloatingButton_BorderWidth = 3;
        sequence.FloatingButton_Width = 180;
        sequence.FloatingButton_Height = 48;
        sequence.FloatingButton_FontFamily = QStringLiteral("Segoe UI");
        sequence.FloatingButton_NormalOpacity = 0.25;
        sequence.FloatingButton_Opacity = 0.25;
        sequence.FloatingButton_PressedOpacity = 0.5;
        sequence.FloatingButton_LockedOpacity = 0.75;
        sequence.FloatingButton_SyncGroupId = 23;
        sequence.Crosshair_CenterSize = 7;
        sequence.Crosshair_CenterColor = QColor(QStringLiteral("#11aa55"));
        sequence.FloatingButton_Enable = false;
        auto &first = QKeyMapper::s_KeyMappingTabInfoList[target];
        first.KeyMappingData->append(sequence);
        first.TabFontColor = QColor(QStringLiteral("#234567"));
        first.TabBackgroundColor = QColor(QStringLiteral("#80345678"));
        first.TabHotkey = QStringLiteral("F17");
        first.IncludeCommonMappingTable = attached;
        first.CommonMappingCollapsed = attached;
        first.FloatingWindow_Position = QPoint(-27, 96);
        first.FloatingWindow_Size = QSize(288, 144);
        first.FloatingWindow_BackgroundColor = QColor(QStringLiteral("#a0112233"));
        first.FloatingWindow_Opacity = 0.75;
        first.FloatingWindow_Radius = 13;
        first.TabCustomImage_Padding = 7;
        first.TabCustomImage_TrayIconPixel = QSize(24, 24);
        first.TabCustomImage_ShowAsTrayIcon = false;
        first.TabCustomImage_ShowAsFloatingWindow = false;
        MAP_KEYDATA common = mapper->createDefaultKeyMappingData(QStringLiteral("G"), QStringLiteral("H"), false);
        common.MappingKeys_Comments = QStringList{QStringLiteral("common备注")};
        common.FloatingButton_SyncGroupId = 17;
        if (attached) {
            const int commonIndex = QKeyMapper::findCommonMappingTabIndex();
            if (commonIndex < 0) return {{QStringLiteral("passed"), false}};
            *QKeyMapper::s_KeyMappingTabInfoList.at(commonIndex).KeyMappingData = QList<MAP_KEYDATA>{common};
        }
        else mapper->m_CommonMappingData = QList<MAP_KEYDATA>{common};
        for (auto &tab : QKeyMapper::s_KeyMappingTabInfoList) {
            if (tab.TabName == QStringLiteral("Map67序列")) {
                auto row = mapper->createDefaultKeyMappingData(QStringLiteral("X"), QStringLiteral("Y"), false);
                row.Disabled = true;
                *tab.KeyMappingData = QList<MAP_KEYDATA>{row};
            }
            if (tab.TabName == QStringLiteral("Map67空")) tab.KeyMappingData->clear();
        }
        mapper->forceSwitchKeyMappingTabWidgetIndex(target);
    }
    mapper->refreshTabsForSourceTabChange(target);
    mapper->m_FavoriteOriginalKeys = QStringList{QStringLiteral("A")};
    mapper->m_RecentOriginalKeys = QStringList{QStringLiteral("A")};
    mapper->m_FavoriteMappingKeys = QStringList{QStringLiteral("B")};
    mapper->m_RecentMappingKeys = QStringList{QStringLiteral("B")};
    mapper->move(64, 96);
    name->setText(QStringLiteral("Map67General"));
    mapper->markSaveSettingDirty();
    check(mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && save->isEnabled() && !startup->isChecked()
        && language->currentIndex() == LANGUAGE_CHINESE, "owned Chinese GUI fixture is idle with automatic mapping disabled");
    const QPoint beforePosition = mapper->pos();
    const QSize beforeBase = mapper->m_normalWindowBaseSize;
    QFile beforeFile(QString::fromLatin1(CONFIG_FILENAME));
    if (!beforeFile.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    const auto beforeBytes = beforeFile.readAll();
    beforeFile.close();
    const quint64 beforeLoad = mapper->m_MappingLoadGeneration;
    const auto sourceState = [&] {
        QJsonArray tabs;
        for (const auto &tab : std::as_const(QKeyMapper::s_KeyMappingTabInfoList)) {
            QJsonArray rows;
            for (const auto &row : *tab.KeyMappingData) {
                rows.append(QJsonObject{{QStringLiteral("configuration"), QKeyMapper::generateMappingCode(row)},
                    {QStringLiteral("original"), QJsonArray::fromStringList(row.Pure_OriginalKeys)},
                    {QStringLiteral("mapping"), QJsonArray::fromStringList(row.Pure_MappingKeys)},
                    {QStringLiteral("key_up"), QJsonArray::fromStringList(row.Pure_MappingKeys_KeyUp)},
                    {QStringLiteral("lock"), int(row.LockState)}});
            }
            tabs.append(QJsonObject{{QStringLiteral("name"), tab.TabName}, {QStringLiteral("rows"), rows}});
        }
        return tabs;
    };
    const auto beforeSources = sourceState();
    const auto mappingValues = mapper->collectMappingTableSaveValues();
    const auto repeatedMappingValues = mapper->collectMappingTableSaveValues();
    const auto generalValues = mapper->collectGeneralSettingSaveValues(language->currentIndex());
    const auto repeatValues = mapper->collectGeneralSettingSaveValues(language->currentIndex());
    const auto sameValues = [](const auto &left, const auto &right) {
        if (left.keys() != right.keys()) return false;
        for (auto it = left.begin(); it != left.end(); ++it) if (it.value() != right.value(it.key())) return false;
        return true;
    };
    if (!beforeFile.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    check(sameValues(generalValues, repeatValues) && beforeFile.readAll() == beforeBytes && mapper->m_SaveSettingDirty
        && mapper->m_MappingLoadGeneration == beforeLoad && QKeyMapper::KeyMappingDataList->first().Original_Key == QStringLiteral("A"),
        "general value collection is repeatable without disk, dirty, load or mapping mutation");
    beforeFile.close();
    bool languagesMatch = true;
    for (int value : {LANGUAGE_CHINESE, LANGUAGE_ENGLISH, LANGUAGE_JAPANESE, -1}) {
        auto expected = generalValues;
        expected[QString::fromLatin1(LANGUAGE_INDEX)] = value == LANGUAGE_ENGLISH || value == LANGUAGE_JAPANESE ? value : LANGUAGE_CHINESE;
        languagesMatch = languagesMatch && sameValues(mapper->collectGeneralSettingSaveValues(value), expected);
    }
    check(languagesMatch, "captured language follows the existing three-language and fallback save semantics");
#ifdef VIGEM_CLIENT_SUPPORT
    constexpr int expectedMappingValuesCount = 101;
#else
    constexpr int expectedMappingValuesCount = 99;
#endif
    check(mappingValues.size() == expectedMappingValuesCount && sameValues(mappingValues, repeatedMappingValues)
        && sourceState() == beforeSources && mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == beforeLoad,
        "mapping payload has all ordered fields without changing source, derived lists, lock, dirty or load state");
    if (rich) {
        check(mappingValues.value(QString::fromLatin1(MAPPINGTABLE_FLOATINGWINDOW_POSITIONLIST)).toList().first().toPoint() == QPoint(-27, 96)
            && mappingValues.value(QString::fromLatin1(MAPPINGTABLE_FLOATINGWINDOW_SIZELIST)).toList().first().toSize() == QSize(288, 144)
            && mappingValues.value(QString::fromLatin1(MAPPINGTABLE_TABCUSTOMIMAGE_TRAYICON_PIXELLIST)).toList().first().toSize() == QSize(24, 24),
            "mapping payload preserves Qt point and size types before the existing reload normalization");
    }
    // The baseline is driven through the real Save button, not the serialization helper.
    clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    ini.sync();
    bool valuesPersisted = true;
    for (auto it = generalValues.begin(); it != generalValues.end(); ++it) {
        valuesPersisted = valuesPersisted && ini.contains(it.key()) && ini.value(it.key()) == it.value();
    }
    check(valuesPersisted, "GUI Save persists every collected general value without type or content changes");
    bool mappingValuesPersisted = true;
    for (auto it = mappingValues.begin(); it != mappingValues.end(); ++it) {
        mappingValuesPersisted = mappingValuesPersisted && ini.contains(QStringLiteral("Map67General/") + it.key())
            && ini.value(QStringLiteral("Map67General/") + it.key()) == it.value();
    }
    check(mappingValuesPersisted, "GUI Save persists every collected mapping value with original Qt types and content");
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == QStringLiteral("Map67General")
        && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Map67General") && !mapper->m_SaveSettingDirty,
        "GUI Save flushes the named profile and completes existing reload and dirty clearing");
    check(ini.value(LANGUAGE_INDEX).toInt() == LANGUAGE_CHINESE && !ini.value(STARTUP_AUTOMONITORING).toBool()
        && ini.value(LAST_WINDOWPOSITION).toPoint() == beforePosition && ini.value(LAST_WINDOW_SIZE).toSize() == beforeBase,
        "GUI preserves language, startup safety and original geometry base semantics");
    check(ini.value(KEYLISTCOMBOBOX_FAVORITE_ORIGINAL_KEYS).toStringList() == QStringList{QStringLiteral("A")}
        && ini.value(KEYLISTCOMBOBOX_RECENT_ORIGINAL_KEYS).toStringList() == QStringList{QStringLiteral("A")}
        && ini.value(KEYLISTCOMBOBOX_FAVORITE_MAPPING_KEYS).toStringList() == QStringList{QStringLiteral("B")}
        && ini.value(KEYLISTCOMBOBOX_RECENT_MAPPING_KEYS).toStringList() == QStringList{QStringLiteral("B")},
        "all four existing key collections are persisted with the GUI save scope");
    check(QKeyMapper::KeyMappingDataList->size() == (rich ? 2 : 1) && QKeyMapper::KeyMappingDataList->first().Original_Key == QStringLiteral("A")
        && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == QStringList{QStringLiteral("B")},
        "GUI save and reload retain the valid mapping");
    if (rich) {
        const auto state = tableState(mapper);
        passed = passed && state.value(QStringLiteral("passed")).toBool();
        for (const auto &entry : state.value(QStringLiteral("checks")).toArray()) checks.append(entry);
    }
    const auto values = [](QSettings &settings) {
        QVariantMap map;
        const auto keys = settings.allKeys();
        for (const auto &key : keys) map.insert(key, settings.value(key));
        return map;
    };
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath());
        parent.cdUp();
        if (!QFileInfo(baseline).isAbsolute() || QFileInfo(baseline).absolutePath() != parent.absolutePath()
            || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-")) || !QFile::exists(baseline)) {
            return {{QStringLiteral("passed"), false}, {QStringLiteral("reason"), QStringLiteral("Owned baseline path mismatch")}};
        }
        QSettings expected(baseline, QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(expected);
        // Parse both disk images independently of the live writer's shared pending cache.
        QFile persisted(QString::fromLatin1(CONFIG_FILENAME));
        QTemporaryFile currentCopy(QDir::currentPath() + QStringLiteral("/general-current-XXXXXX.ini"));
        if (!persisted.open(QIODevice::ReadOnly) || !currentCopy.open()) return {{QStringLiteral("passed"), false}};
        const auto bytes = persisted.readAll();
        if (persisted.error() != QFile::NoError || currentCopy.write(bytes) != bytes.size() || !currentCopy.flush()) {
            return {{QStringLiteral("passed"), false}};
        }
        currentCopy.close();
        QSettings diskValues(currentCopy.fileName(), QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(diskValues);
        const auto actualValues = values(diskValues);
        const auto expectedValues = values(expected);
        check(diskValues.status() == QSettings::NoError && expected.status() == QSettings::NoError && actualValues == expectedValues,
            "complete GUI saved key set and typed values match the pre-extraction baseline");
        QJsonArray differences;
        QSet<QString> keys;
        for (auto it = actualValues.cbegin(); it != actualValues.cend(); ++it) keys.insert(it.key());
        for (auto it = expectedValues.cbegin(); it != expectedValues.cend(); ++it) keys.insert(it.key());
        for (const auto &key : std::as_const(keys)) if (!actualValues.contains(key) || !expectedValues.contains(key)
            || actualValues.value(key) != expectedValues.value(key)) differences.append(key);
        return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
            {QStringLiteral("different_keys"), differences}, {QStringLiteral("saved_key_count"), actualValues.size()},
            {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::profileSave(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const auto disk = [] {
        QFile file(QString::fromLatin1(CONFIG_FILENAME));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto allValues = [](QSettings &ini) {
        QVariantMap values;
        for (const auto &key : ini.allKeys()) values.insert(key, ini.value(key));
        return values;
    };
    const QByteArray before = disk();
    const bool nondefault = qEnvironmentVariableIntValue("QKM_LIFECYCLE_PROFILE_NONDEFAULT") == 1;
    const bool dirtyBefore = mapper->m_SaveSettingDirty;
    const quint64 loadBefore = mapper->m_MappingLoadGeneration;
    const quint64 sourceBefore = mapper->m_AutomationSourceEpoch;
    const auto profileValues = mapper->collectProfileParameterSaveValues();
    const auto repeatedValues = mapper->collectProfileParameterSaveValues();
    bool repeated = profileValues.keys() == repeatedValues.keys();
    for (auto it = profileValues.begin(); it != profileValues.end(); ++it) {
        repeated = repeated && it.value() == repeatedValues.value(it.key())
            && it.value().userType() == repeatedValues.value(it.key()).userType();
    }
    check(profileValues.size() == 36 && repeated && profileValues.keys().first() == QString::fromLatin1(KEY2MOUSE_X_SPEED)
        && profileValues.keys().last() == QString::fromLatin1(MOUSE2VJOY_RECENTER_TIMEOUT),
        "profile parameter collection retains all ordered Qt scalar values and types");
    check(disk() == before && mapper->m_SaveSettingDirty == dirtyBefore && mapper->m_MappingLoadGeneration == loadBefore
        && mapper->m_AutomationSourceEpoch == sourceBefore,
        "pure parameter collection changes no disk, dirty, load generation or source epoch");
    const QString group = cold ? QStringLiteral("Map74Profile") : QStringLiteral("Profile74Seed");
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
    auto *startup = mapper->findChild<QCheckBox *>(QStringLiteral("startupAutoMonitoringCheckBox"));
    check(name && save && startup && !before.isEmpty() && !startup->isChecked()
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && mapper->m_LoadedMappingSettingGroup == group
        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "owned profile is loaded by product startup and mapping remains stopped");
    if (!name || !save || !startup) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    check(QKeyMapper::KeyMappingDataList && QKeyMapper::KeyMappingDataList->size() == 1
        && QKeyMapper::KeyMappingDataList->first().Original_Key == QStringLiteral("A")
        && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == QStringList{QStringLiteral("B")},
        "startup restores the independently seeded valid mapping");
    if (nondefault) {
        check(mapper->m_MappingAdvancedDialog->getMouseXSpeed() == 13
            && mapper->m_MappingAdvancedDialog->getMouseYSpeed() == 17
            && mapper->m_MappingAdvancedDialog->getMousePollingInterval() == 8,
            "startup restores the nondefault key-to-mouse parameters");
        check(mapper->m_MappingAdvancedDialog->getLeftTriggerPressThreshold() == 80
            && mapper->m_MappingAdvancedDialog->getLeftTriggerLightPressThreshold() == 50
            && mapper->m_MappingAdvancedDialog->getLeftTriggerReleaseThreshold() == 20,
            "startup restores the ordered trigger threshold triple");
        check(qFuzzyCompare(mapper->m_MappingAdvancedDialog->getGamepadTouchpadXSpeed(), 1.5)
            && mapper->m_MappingAdvancedDialog->getGamepadTouchpadInvertX(),
            "startup restores floating-point and boolean touchpad parameters");
    }
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    ini.beginGroup(QStringLiteral("Keep74"));
    const QVariantMap otherProfile = allValues(ini);
    ini.endGroup();
    if (!cold) {
        // Exercise the ordinary name editor and Save button without calling the save operation.
        name->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
        QKeyEvent selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
        QCoreApplication::sendEvent(name, &select);
        QCoreApplication::sendEvent(name, &selected);
        for (const QChar character : QStringLiteral("Map74Profile")) {
            QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character));
            QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
            QCoreApplication::sendEvent(name, &press);
            QCoreApplication::sendEvent(name, &release);
        }
        check(name->text() == QStringLiteral("Map74Profile") && save->isEnabled(),
            "Qt editor events prepare a distinct profile before GUI Save");
        clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    }
    ini.sync();
    const QString prefix = QStringLiteral("Map74Profile/");
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == QStringLiteral("Map74Profile")
        && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Map74Profile") && !mapper->m_SaveSettingDirty,
        "GUI save or independent startup confirms the selected persisted profile and clean state");
    bool parametersPersisted = true;
    for (auto it = profileValues.begin(); it != profileValues.end(); ++it) {
        parametersPersisted = parametersPersisted && ini.contains(prefix + it.key()) && ini.value(prefix + it.key()) == it.value();
    }
    check(parametersPersisted, "GUI save or independent cold read retains every collected profile parameter");
    if (nondefault) {
        check(ini.value(prefix + KEY2MOUSE_X_SPEED).toInt() == 13
            && ini.value(prefix + KEY2MOUSE_Y_SPEED).toInt() == 17
            && ini.value(prefix + KEY2MOUSE_POLLING_INTERVAL).toInt() == 8
            && ini.value(prefix + GAMEPAD_LT_THRESHOLD_PRESS).toInt() == 80
            && ini.value(prefix + GAMEPAD_LT_THRESHOLD_LIGHTPRESS).toInt() == 50
            && ini.value(prefix + GAMEPAD_LT_THRESHOLD_RELEASE).toInt() == 20
            && qFuzzyCompare(ini.value(prefix + GAMEPAD_TOUCHPAD_X_SPEED).toDouble(), 1.5)
            && ini.value(prefix + GAMEPAD_TOUCHPAD_INVERT_X).toBool(),
            "saved scalar values retain independently specified nondefault expectations");
    }
    ini.beginGroup(QStringLiteral("Keep74"));
    check(!otherProfile.isEmpty() && allValues(ini) == otherProfile, "saving does not modify the other stored profile");
    ini.endGroup();
    const QByteArray after = disk();
    if (cold) check(after == before, "independent cold verification does not write the INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath());
        parent.cdUp();
        if (!QFileInfo(baseline).isAbsolute() || QFileInfo(baseline).absolutePath() != parent.absolutePath()
            || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QSettings expected(baseline, QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(expected);
        QTemporaryFile copy(QDir::currentPath() + QStringLiteral("/profile-current-XXXXXX.ini"));
        if (!copy.open() || copy.write(after) != after.size() || !copy.flush()) return {{QStringLiteral("passed"), false}};
        copy.close();
        QSettings actual(copy.fileName(), QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(actual);
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == after
            && allValues(actual) == allValues(expected) && actual.status() == QSettings::NoError && expected.status() == QSettings::NoError,
            "complete key set, Qt values and INI bytes match the independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("nondefault"), nondefault}, {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::windowMatchSave(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_MATCH_VARIANT");
    const QStringList variants{QStringLiteral("metadata"), QStringLiteral("keep_path"), QStringLiteral("draft_fallback"),
        QStringLiteral("global"), QStringLiteral("missing_icon")};
    if (!variants.contains(variant) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const bool global = variant == QStringLiteral("global");
    const bool overwrite = variant == QStringLiteral("keep_path") || variant == QStringLiteral("missing_icon");
    const QString target = global ? QString::fromLatin1(GROUPNAME_GLOBALSETTING) : QStringLiteral("Map75Profile");
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *process = mapper->findChild<QLineEdit *>(QStringLiteral("processLineEdit"));
    auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
    auto *selector = mapper->findChild<QComboBox *>(QStringLiteral("settingselectComboBox"));
    if (!name || !process || !save || !selector) return {{QStringLiteral("passed"), false}};
    check(!before.isEmpty() && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "window-match fixture uses an owned loaded idle product");
    const auto enterText = [](QLineEdit *editor, const QString &text) {
        editor->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
        QKeyEvent selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
        QCoreApplication::sendEvent(editor, &select);
        QCoreApplication::sendEvent(editor, &selected);
        for (const QChar character : text) {
            QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character));
            QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
            QCoreApplication::sendEvent(editor, &press);
            QCoreApplication::sendEvent(editor, &release);
        }
    };
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    const QString prefix = target + QStringLiteral("/");
    const QString oldPath = ini.value(prefix + PROCESSINFO_FILEPATH).toString();
    const QString oldIcon = ini.value(prefix + PROCESSINFO_CUSTOMICONPATH).toString();
    const QString incomingIcon = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("incoming75.png"));
    const QString keptIcon = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("kept75.png"));
    QVariantMap expected;
    const QList<QPair<const char *, const char *>> textFields{{PROCESSINFO_FILENAME, "processLineEdit"},
        {PROCESSINFO_WINDOWTITLE, "windowTitleLineEdit"}, {PROCESSINFO_CLASSNAME, "classNameLineEdit"}, {PROCESSINFO_DESCRIPTION, "descriptionLineEdit"}};
    const QList<QPair<const char *, const char *>> indexFields{{PROCESSINFO_FILENAME_MATCH_INDEX, "checkProcessComboBox"},
        {PROCESSINFO_WINDOWTITLE_MATCH_INDEX, "checkWindowTitleComboBox"}, {PROCESSINFO_CLASSNAME_MATCH_INDEX, "checkClassNameComboBox"},
        {PROCESSINFO_DISPLAYMODE_MATCH_INDEX, "checkDisplayModeComboBox"}};
    if (!cold) {
        if (variant == QStringLiteral("draft_fallback")) {
            QKeyEvent home(QEvent::KeyPress, Qt::Key_Home, Qt::NoModifier);
            QKeyEvent homeReleased(QEvent::KeyRelease, Qt::Key_Home, Qt::NoModifier);
            QCoreApplication::sendEvent(selector, &home);
            QCoreApplication::sendEvent(selector, &homeReleased);
            check(selector->currentIndex() == EMPTYSETTING_INDEX && mapper->m_MapProcessInfo.FilePath.isEmpty(),
                "GUI combo keyboard activation resets to a blank draft without a synthetic load call");
            enterText(process, QStringLiteral("  fixture75.exe  "));
        }
        if (variant == QStringLiteral("missing_icon")) {
            check(mapper->m_MapProcessInfo.CustomIconPath == incomingIcon && QFile::exists(incomingIcon)
                && QFile::remove(incomingIcon), "only the owned incoming icon disappears after normal startup loaded it");
        }
        if (!global) enterText(name, target);
    }
    for (const auto &field : textFields) {
        auto *editor = mapper->findChild<QLineEdit *>(QLatin1String(field.second));
        if (!editor) return {{QStringLiteral("passed"), false}};
        expected.insert(QString::fromLatin1(field.first), global ? ini.value(prefix + field.first) : QVariant(editor->text()));
    }
    for (const auto &field : indexFields) {
        auto *combo = mapper->findChild<QComboBox *>(QLatin1String(field.second));
        if (!combo) return {{QStringLiteral("passed"), false}};
        expected.insert(QString::fromLatin1(field.first), global ? ini.value(prefix + field.first) : QVariant(combo->currentIndex()));
    }
    OrderedMap<QString, QVariant> matchValues;
    if (!cold) {
        const bool dirty = mapper->m_SaveSettingDirty;
        const quint64 load = mapper->m_MappingLoadGeneration;
        const quint64 source = mapper->m_AutomationSourceEpoch;
        if (!global) matchValues = mapper->collectWindowMatchSaveValues(oldPath);
        const auto repeatedValues = global ? OrderedMap<QString, QVariant>() : mapper->collectWindowMatchSaveValues(oldPath);
        bool repeated = matchValues.keys() == repeatedValues.keys();
        for (auto it = matchValues.begin(); it != matchValues.end(); ++it) {
            repeated = repeated && it.value() == repeatedValues.value(it.key())
                && it.value().userType() == repeatedValues.value(it.key()).userType();
        }
        const int count = global ? 0 : (variant == QStringLiteral("missing_icon") ? 8
            : (variant == QStringLiteral("keep_path") ? 9 : 10));
        check(matchValues.size() == count && repeated,
            "window-match collection retains conditional key presence, order and Qt value types");
        check(disk() == before && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
            && mapper->m_AutomationSourceEpoch == source,
            "window-match collection changes no disk, dirty, load generation or source epoch");
        int replies = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            if (box->objectName() == QLatin1String("settingRenameSaveConfirmBox")) {
                if (auto *saveAs = box->findChild<QPushButton *>(QStringLiteral("saveAsNewButton"))) {
                    answer.stop(); clickMappingButton(saveAs);
                }
                return;
            }
            if (box->button(QMessageBox::Yes)) { answer.stop(); ++replies; clickMappingButton(box->button(QMessageBox::Yes)); }
        });
        answer.start(10);
        clickMappingButton(save);
        answer.stop();
        check(replies == (overwrite ? 1 : 0), "existing-profile overwrite uses the real modal confirmation only when needed");
    }
    ini.sync();
    bool fieldsMatch = true;
    for (auto it = expected.cbegin(); it != expected.cend(); ++it) fieldsMatch = fieldsMatch && ini.value(prefix + it.key()) == it.value();
    check(fieldsMatch, "all window matching text and index fields follow the GUI or global no-write scope");
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == target
        && mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty,
        "GUI save or independent cold startup completes the exact target profile");
    const QString expectedPath = global ? oldPath : (overwrite ? QStringLiteral("C:/QkmProfile75/keep.exe")
        : (variant == QStringLiteral("draft_fallback") ? QStringLiteral("fixture75.exe") : QStringLiteral("C:/QkmProfile75/current.exe")));
    const QString expectedIcon = global ? oldIcon : (variant == QStringLiteral("metadata") ? incomingIcon
        : (variant == QStringLiteral("missing_icon") ? keptIcon : QString()));
    check(ini.value(prefix + PROCESSINFO_FILEPATH).toString() == expectedPath, "absolute path, preserved old path or trimmed draft fallback follows the original GUI rule");
    check(ini.contains(prefix + PROCESSINFO_CUSTOMICONPATH) && ini.value(prefix + PROCESSINFO_CUSTOMICONPATH).toString() == expectedIcon,
        "existing, empty and disappeared custom icon paths preserve their distinct write rules");
    if (!cold) {
        bool persisted = true;
        for (auto it = matchValues.begin(); it != matchValues.end(); ++it) {
            persisted = persisted && ini.contains(prefix + it.key()) && ini.value(prefix + it.key()) == it.value();
        }
        check(persisted, "ordinary GUI Save persists every collected window-match value");
    }
    if (cold) check(disk() == before, "cold metadata verification does not rewrite the INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete metadata GUI save bytes match the independent old baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::sequenceContext150(QKeyMapper *mapper)
{
    using Worker = QKeyMapper_Worker;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool ok, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), ok}});
        passed = passed && ok;
    };
    auto *worker = Worker::getInstance();
    auto *original = QKeyMapper::KeyMappingDataList;
    const int hook = Worker::s_AtomicHookProcState.loadAcquire();
    const auto originalValues = *original;
    const bool dirty = mapper->m_SaveSettingDirty;
    const auto load = mapper->m_MappingLoadGeneration;
    const QString key = QStringLiteral("QkmSequence150");
    const QString segment = key + QStringLiteral(":KeySequence1");
    QList<MAP_KEYDATA> source{MAP_KEYDATA(), MAP_KEYDATA()}, other = source;
    source[1].Original_Key = other[1].Original_Key = key;
    source[1].Mapping_Keys = QStringList{QStringLiteral("QkmNoOp150a"), QStringLiteral("QkmNoOp150b")};
    source[1].FloatingButton_Enable = true;
    QSemaphore entered, release;
    QThreadPool *pool = nullptr;
    const bool disconnected = QObject::disconnect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys);
    const auto restore = qScopeGuard([&] {
        release.release(4);
        if (pool) pool->waitForDone();
        SendInputTask::clearSendInputTaskControllerMap();
        Worker::s_runningKeySequenceOrikeyList.clear(); Worker::s_KeySequenceRepeatCount.clear();
        { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex); Worker::pressedMappingKeysMap.clear(); }
        QKeyMapper::KeyMappingDataList = original; Worker::s_AtomicHookProcState.storeRelease(hook);
        if (disconnected) QObject::connect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys, Qt::QueuedConnection);
    });
    check(disconnected && SendInputWorkItem::outstanding() == 0 && SendInputTask::s_SendInputTaskControllerMap.isEmpty(),
        "idle fixture owns all synthetic contexts and disconnects native dispatch");
    QKeyMapper::KeyMappingDataList = &source;
    { SendInputTask seed(1, {QStringLiteral("QkmNoOp150a")}, KEY_DOWN, key, SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &source, 0); }
    auto a = QSharedPointer<KeySequenceContext>::create(); a->source = &source; a->row = 1;
    const auto seed = [&](const QSharedPointer<KeySequenceContext> &owner) {
        QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
        auto &controller = SendInputTask::s_SendInputTaskControllerMap[key];
        controller.sequence = controller.activeSequence = owner; owner->cancelled.storeRelease(0);
        controller.task_stop_flag->storeRelease(INPUTSTOP_NONE); pool = controller.task_threadpool;
        Worker::s_runningKeySequenceOrikeyList = QStringList{key}; Worker::s_KeySequenceRepeatCount[key] = 1;
        QMutexLocker mappingLock(&Worker::s_PressedMappingKeysMapMutex);
        Worker::pressedMappingKeysMap.insert(segment, {QStringLiteral("QkmNoOp150a")});
    };
    const auto block = [&] {
        pool->start(QRunnable::create([&] { entered.release(); release.acquire(); }));
        return entered.tryAcquire(1, 1000);
    };
    int oldSourceNotifications = 0;
    const auto observer = QObject::connect(worker, &Worker::updateFloatingButtonPressedState_Signal, worker,
        [&](int row, bool down) { if (row == 1 && !down) ++oldSourceNotifications; }, Qt::DirectConnection);
    const auto unwatch = qScopeGuard([&] { QObject::disconnect(observer); });
    seed(a); check(block(), "owned pool blocker enters before cleanup submission");
    Worker::breakRunningKeySequence(key);
    check(SendInputWorkItem::outstanding() == 1, "queued tail owns a counted work item before native execution");
    QKeyMapper::KeyMappingDataList = &other;
    release.release(); check(pool->waitForDone(3000), "original pool actually drains");
    check(SendInputWorkItem::outstanding() == 0 && oldSourceNotifications == 1
        && !Worker::s_runningKeySequenceOrikeyList.contains(key) && !Worker::s_KeySequenceRepeatCount.contains(key)
        && Worker::pressedMappingKeysMap.isEmpty(), "tail uses captured original row and source after current table changes");
    QKeyMapper::KeyMappingDataList = &source;
    seed(a); check(block(), "queue-discard blocker enters");
    Worker::breakRunningKeySequence(key); pool->clear();
    check(SendInputWorkItem::outstanding() == 0 && !pool->waitForDone(0)
        && Worker::pressedMappingKeysMap.contains(segment), "discarded tail returns its work marker but does not claim cleanup or pool completion");
    release.release(); check(pool->waitForDone(3000), "discarded-queue blocker exits normally");
    Worker::breakRunningKeySequence(key); check(pool->waitForDone(3000), "remaining synthetic cleanup is explicitly drained");
    seed(a); check(block(), "obsolete-tail blocker enters"); Worker::breakRunningKeySequence(key);
    auto b = QSharedPointer<KeySequenceContext>::create(); b->source = &other; b->row = 1;
    {
        QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
        auto &controller = SendInputTask::s_SendInputTaskControllerMap[key]; controller.sequence = controller.activeSequence = b;
        controller.task_stop_flag->storeRelease(INPUTSTOP_SINGLE); Worker::s_KeySequenceRepeatCount[key] = 7;
    }
    release.release(); check(pool->waitForDone(3000), "obsolete tail exits without using a replacement context");
    check(Worker::pressedMappingKeysMap.contains(segment) && Worker::s_KeySequenceRepeatCount.value(key) == 7
        && *SendInputTask::s_SendInputTaskControllerMap[key].task_stop_flag == INPUTSTOP_SINGLE,
        "old cleanup cannot remove new state or consume a different stop flag");
    struct Request { int row; QStringList keys; int direction; QString original; int mode; int state; QList<MAP_KEYDATA> *source;
        quint64 generation; QSharedPointer<SendInputWorkItem> work; };
    QList<Request> requests;
    const auto capture = QObject::connect(worker, &Worker::sendInputKeys_Signal, worker,
        [&](int row, QStringList keys, int direction, QString originalKey, int mode, int state,
            QList<MAP_KEYDATA> *table, quint64 generation, QSharedPointer<SendInputWorkItem> work) {
            requests.append({row, keys, direction, originalKey, mode, state, table, generation, work});
        }, Qt::DirectConnection);
    const auto uncapture = qScopeGuard([&] { QObject::disconnect(capture); });
    seed(a);
    worker->emit_sendInputKeysSignal_Wrapper(1, source[1].Mapping_Keys, KEY_DOWN, source[1].Original_Key,
        SENDMODE_KEYSEQ_REPEAT, SENDVIRTUALKEY_STATE_KEYSEQ_REPEAT, &source, a);
    check(requests.size() == 1 && requests.first().work->sequence == a, "repeat emission carries the exact original owner");
    const auto oldRepeat = requests.first();
    worker->emit_sendInputKeysSignal_Wrapper(1, source[1].Mapping_Keys, KEY_DOWN, source[1].Original_Key,
        SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &source);
    const auto fresh = requests.last().work->sequence;
    { SendInputTask root(1, source[1].Mapping_Keys, KEY_DOWN, key, SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &source, 0, fresh); root.run(); }
    Worker::s_KeySequenceRepeatCount[key] = 7;
    const auto pending = SendInputWorkItem::outstanding(); const int emitted = requests.size();
    worker->onSendInputKeys(oldRepeat.row, oldRepeat.keys, oldRepeat.direction, oldRepeat.original, oldRepeat.mode,
        oldRepeat.state, oldRepeat.source, oldRepeat.generation, oldRepeat.work);
    worker->emit_sendInputKeysSignal_Wrapper(1, source[1].Mapping_Keys, KEY_DOWN, source[1].Original_Key,
        SENDMODE_KEYSEQ_REPEAT, SENDVIRTUALKEY_STATE_KEYSEQ_REPEAT, &source, a);
    check(fresh && fresh != a && a->cancelled.loadAcquire() && requests.size() == emitted
        && SendInputWorkItem::outstanding() == pending && Worker::s_KeySequenceRepeatCount.value(key) == 7
        && SendInputTask::s_SendInputTaskControllerMap[key].activeSequence == fresh,
        "after a new root actually runs, a late old repeat is rejected at emission and consumption without changing the new run");
    requests.clear();
    QKeyMapper::KeyMappingDataList = original;
    check(*original == originalValues && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load,
        "configuration, dirty and load identity are unchanged");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("native_dispatch_disconnected"), disconnected}, {QStringLiteral("synthetic_contexts"), true}};
}

#if defined(QKM_IBINPUT_OUTPUT_PROBE) && defined(FAKERINPUT_SUPPORT)
namespace {
struct FakerInputEchoMirror150 {
    static inline BYTE s_prevShift = 0;
    static inline BYTE s_prevCodes[KBD_KEY_CODES]{};
    static inline BYTE s_prevMouse = 0;

    static void reset()
    {
        s_prevShift = 0;
        std::memset(s_prevCodes, 0, sizeof(s_prevCodes));
        s_prevMouse = 0;
    }

    static bool hidCodeContains(const BYTE codes[KBD_KEY_CODES], BYTE target)
    {
        for (int i = 0; i < KBD_KEY_CODES; ++i) {
            if (codes[i] == target) {
                return true;
            }
        }
        return false;
    }

    static void injectKey(BYTE vk, bool up)
    {
        KBDLLHOOKSTRUCT kbd{};
        kbd.vkCode = vk;
        kbd.scanCode = static_cast<DWORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
        kbd.flags = LLKHF_INJECTED | (up ? LLKHF_UP : 0);
        kbd.dwExtraInfo = 0;
        QKeyMapper_Worker::LowLevelKeyboardHookProc(HC_ACTION, up ? WM_KEYUP : WM_KEYDOWN, reinterpret_cast<LPARAM>(&kbd));
    }

    static void onKeyboard(BYTE shiftFlags, const BYTE keyCodes[KBD_KEY_CODES])
    {
        const bool wasCtrl = (s_prevShift & KBD_LCONTROL_BIT) != 0;
        const bool nowCtrl = (shiftFlags & KBD_LCONTROL_BIT) != 0;
        if (wasCtrl != nowCtrl) {
            injectKey(VK_LCONTROL, !nowCtrl);
        }
        struct TrackedKey { BYTE hid; BYTE vk; };
        static constexpr TrackedKey tracked[] = {
            {0x59, VK_NUMPAD1},
            {0x5A, VK_NUMPAD2},
            {0x62, VK_NUMPAD0}
        };
        for (const TrackedKey &entry : tracked) {
            const bool wasDown = hidCodeContains(s_prevCodes, entry.hid);
            const bool nowDown = hidCodeContains(keyCodes, entry.hid);
            if (wasDown != nowDown) {
                injectKey(entry.vk, !nowDown);
            }
        }
        s_prevShift = shiftFlags;
        std::memcpy(s_prevCodes, keyCodes, sizeof(s_prevCodes));
    }

    static void onMouse(BYTE button)
    {
        const bool wasLeft = (s_prevMouse & FAKERINPUT_MOUSE_BUTTON_LEFT) != 0;
        const bool nowLeft = (button & FAKERINPUT_MOUSE_BUTTON_LEFT) != 0;
        if (wasLeft != nowLeft) {
            MSLLHOOKSTRUCT mouse{};
            mouse.flags = LLMHF_INJECTED;
            mouse.dwExtraInfo = 0;
            QKeyMapper_Worker::LowLevelMouseHookProc(HC_ACTION, nowLeft ? WM_LBUTTONDOWN : WM_LBUTTONUP, reinterpret_cast<LPARAM>(&mouse));
        }
        s_prevMouse = button;
    }
};
}
#endif

QJsonObject QkmMappingAdditionTestAccess::sequenceRelease150()
{
#ifndef QKM_IBINPUT_OUTPUT_PROBE
    return {{QStringLiteral("passed"), false}, {QStringLiteral("requires_substituted_native_boundaries"), true}};
#else
    using Worker = QKeyMapper_Worker;
    auto *worker = Worker::getInstance();
    auto *mapper = QKeyMapper::getInstance();
    const int previousHook = Worker::s_AtomicHookProcState.loadAcquire();
    const bool previousInterceptionStart = Interception_Worker::s_InterceptStart;
    const auto previousKeyMapStatus = mapper->m_KeyMapStatus;
    auto *previousMappingTable = QKeyMapper::KeyMappingDataList;
    Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
    Interception_Worker::s_InterceptStart = false;
    mapper->m_KeyMapStatus = QKeyMapper::KEYMAP_IDLE;
#ifdef FAKERINPUT_SUPPORT
    const auto previousFakerClient = Worker::s_FakerInputClient;
    const auto previousFakerConnectState = Worker::s_FakerInputClient_ConnectState;
    const BYTE previousShiftFlags = Worker::s_FakerInputKeyboardReport_ShiftFlags;
    BYTE previousKeyCodes[KBD_KEY_CODES]{};
    std::memcpy(previousKeyCodes, Worker::s_FakerInputKeyboardReport_KeyCodes, sizeof(previousKeyCodes));
    const BYTE previousMouseButtons = Worker::s_FakerInputMouseReport_Buttons;
#endif
    QList<MAP_KEYDATA> source{MAP_KEYDATA()}; source[0].Original_Key = QStringLiteral("QkmSequence150");
    const QString own = QStringLiteral("QkmSequence150:KeySequence1"), borrower = QStringLiteral("QkmBorrower150");
    Worker::clearPressedVirtualKeysList(); Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num1"));
    Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num2"));
    Worker::updatePressedRealKeysList(QStringLiteral("Num2"), KEY_DOWN);
    const auto restore = qScopeGuard([&] {
        QkmNativeOutputProbe::reset();
        SendInputTask::clearSendInputTaskControllerMap();
        QKeyMapper::KeyMappingDataList = previousMappingTable;
#ifdef FAKERINPUT_SUPPORT
        QkmNativeOutputProbe::setFakerInputObservers(nullptr, nullptr);
        QkmNativeOutputProbe::resetFakerInput();
        {
            QMutexLocker fakerLock(&Worker::s_FakerInputClient_Mutex);
            Worker::s_FakerInputKeyboardReport_ShiftFlags = previousShiftFlags;
            std::memcpy(Worker::s_FakerInputKeyboardReport_KeyCodes, previousKeyCodes, sizeof(previousKeyCodes));
            Worker::s_FakerInputMouseReport_Buttons = previousMouseButtons;
            Worker::s_FakerInputClient = previousFakerClient;
            Worker::s_FakerInputClient_ConnectState = previousFakerConnectState;
        }
#endif
        Worker::s_runningKeySequenceOrikeyList.clear();
        Worker::s_KeySequenceRepeatCount.clear();
        for (const QString &realKey : {QStringLiteral("Num0"), QStringLiteral("Num1"), QStringLiteral("Num2"),
                 QStringLiteral("L-Ctrl"), QStringLiteral("W"), QStringLiteral("Mouse-L")}) {
            Worker::updatePressedRealKeysList(realKey, KEY_UP);
        }
        Worker::clearPressedVirtualKeysList();
        {
            QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
            Worker::pressedMappingKeysMap.clear();
        }
        QKeyMapper::KeyMappingDataList = previousMappingTable;
        mapper->m_KeyMapStatus = previousKeyMapStatus;
        Interception_Worker::s_InterceptStart = previousInterceptionStart;
        Worker::s_AtomicHookProcState.storeRelease(previousHook);
    });
    const auto seed = [&] { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
        Worker::pressedMappingKeysMap[own] = QStringList{QStringLiteral("Num1+Num2⏱400")}; };
    { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
      Worker::pressedMappingKeysMap[borrower] = QStringList{QStringLiteral("Num1+QkmNoOp150⏱20")}; }
    seed(); QkmNativeOutputProbe::reset();
    Worker::getInstance()->cleanupInterruptedKeySequenceState(source[0].Original_Key, 0, &source, 0);
    const bool protectedBoth = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0;
    Worker::updatePressedRealKeysList(QStringLiteral("Num2"), KEY_UP); seed(); QkmNativeOutputProbe::reset();
    Worker::getInstance()->cleanupInterruptedKeySequenceState(source[0].Original_Key, 0, &source, 0);
    const bool releasedOwn = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 1;
    { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex); Worker::pressedMappingKeysMap.remove(borrower); }
    { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex); Worker::pressedMappingKeysMap[own] = QStringList{QStringLiteral("Num1")}; }
    QkmNativeOutputProbe::reset(); Worker::getInstance()->cleanupInterruptedKeySequenceState(source[0].Original_Key, 0, &source, 0);
    const bool releasedLast = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 1;
    Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num1")); Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num2"));
    source[0].Mapping_Keys = QStringList{QStringLiteral("Num1+Num2")};
    { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex); Worker::pressedMappingKeysMap[own] = source[0].Mapping_Keys; }
    { SendInputTask seedTask(0, source[0].Mapping_Keys, KEY_UP, own, SENDMODE_KEYSEQ_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &source, 0); }
    auto controller = SendInputTask::s_SendInputTaskControllerMap[source[0].Original_Key];
    QkmNativeOutputProbe::reset(); QkmNativeOutputProbe::breakAfterUp(controller.task_stop_flag, VK_NUMPAD1, INPUTSTOP_KEYSEQ);
    Worker::getInstance()->sendInputKeys(0, source[0].Mapping_Keys, KEY_UP, own, SENDMODE_KEYSEQ_NORMAL, controller, &source, 0);
    const bool noDuplicate = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 2;
    QkmNativeOutputProbe::reset();
    Worker::clearPressedVirtualKeysList();
    controller.activeSequence = QSharedPointer<KeySequenceContext>::create();
    controller.activeSequence->source = &source; controller.activeSequence->row = 0;
    controller.task_stop_flag->storeRelease(INPUTSTOP_KEYSEQ); QkmNativeOutputProbe::reset();
    Worker::getInstance()->sendInputKeys(0, source[0].Mapping_Keys, KEY_UP, own, SENDMODE_KEYSEQ_NORMAL, controller, &source, 0);
    const bool noUnsentUp = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0;
    QkmNativeOutputProbe::reset();
    Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num1"));
    source[0].Mapping_Keys = QStringList{QStringLiteral("Num1")};
    controller.activeSequence = QSharedPointer<KeySequenceContext>::create();
    controller.activeSequence->source = &source; controller.activeSequence->row = 0;
    controller.task_stop_flag->storeRelease(INPUTSTOP_NONE);
    { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex); Worker::pressedMappingKeysMap[borrower] = source[0].Mapping_Keys; }
    QkmNativeOutputProbe::reset();
    Worker::getInstance()->sendInputKeys(0, source[0].Mapping_Keys, KEY_DOWN, own, SENDMODE_KEYSEQ_NORMAL, controller, &source, 0);
    const bool loaned = controller.activeSequence->heldKeys.contains(QStringLiteral("Num1"))
        && QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0;
    { QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex); Worker::pressedMappingKeysMap.remove(borrower); }
    Worker::getInstance()->cleanupInterruptedKeySequenceState(source[0].Original_Key, 0, &source, 0, controller.activeSequence);
    const bool lastContextRelease = loaned && QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 1;
    controller.activeSequence->cancelled.storeRelease(1);
    { QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
      auto &current=SendInputTask::s_SendInputTaskControllerMap[source[0].Original_Key];
      current.sequence=current.activeSequence=controller.activeSequence; }
    QkmNativeOutputProbe::reset();
    { SendInputTask late(0, source[0].Mapping_Keys, KEY_UP, own, SENDMODE_KEYSEQ_NORMAL, SENDVIRTUALKEY_STATE_NORMAL,
        &source, 0, controller.activeSequence); late.run(); }
    const bool lateUpRejected = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0;
    QkmNativeOutputProbe::reset();

    // Boundary 1: mixed single-key and KeySequence on the same mapping row (SendTiming Normal+KeyUp).
    bool keyseqWithSingleKeyup = false;
    bool singleKeydownWithKeyseqKeyup = false;
    {
        struct EmittedRequest {
            int row = -1;
            QStringList keys;
            int direction = 0;
            QString original;
            int mode = 0;
            int state = 0;
            QList<MAP_KEYDATA> *table = nullptr;
            quint64 generation = 0;
            QSharedPointer<SendInputWorkItem> work;
        };
        QList<EmittedRequest> requests;
        const bool disconnected = QObject::disconnect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys);
        const auto capture = QObject::connect(worker, &Worker::sendInputKeys_Signal, worker,
            [&](int row, QStringList keys, int direction, QString originalKey, int mode, int state,
                QList<MAP_KEYDATA> *table, quint64 generation, QSharedPointer<SendInputWorkItem> work) {
                requests.append({row, keys, direction, originalKey, mode, state, table, generation, work});
            }, Qt::DirectConnection);
        const auto reconnect = qScopeGuard([&] {
            requests.clear();
            QObject::disconnect(capture);
            if (disconnected) {
                QObject::connect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys, Qt::QueuedConnection);
            }
        });

        QList<MAP_KEYDATA> timingSource{MAP_KEYDATA()};
        timingSource[0].Original_Key = QStringLiteral("QkmBoundary1A");
        timingSource[0].Mapping_Keys = QStringList{QStringLiteral("Num1⏱400"), QStringLiteral("Num2")};
        timingSource[0].MappingKeys_KeyUp = QStringList{QStringLiteral("Esc")};
        timingSource[0].SendTiming = SENDTIMING_NORMAL_AND_KEYUP;
        timingSource[0].RepeatMode = REPEAT_MODE_BYKEY;
        QKeyMapper::KeyMappingDataList = &timingSource;
        Worker::clearPressedVirtualKeysList();
        SendInputTask::clearSendInputTaskControllerMap();

        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].Mapping_Keys, KEY_DOWN, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        QSharedPointer<KeySequenceContext> s1 = requests.isEmpty() ? nullptr : requests.last().work->sequence;
        if (s1) {
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            auto &c = SendInputTask::s_SendInputTaskControllerMap[timingSource[0].Original_Key];
            c.sequence = c.activeSequence = s1;
        }
        Worker::s_runningKeySequenceOrikeyList = QStringList{timingSource[0].Original_Key};
        requests.clear();

        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].Mapping_Keys, KEY_UP, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].MappingKeys_KeyUp, KEY_DOWN, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].MappingKeys_KeyUp, KEY_UP, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        const bool wrapperUnbound = requests.size() == 3 && !requests.at(1).work->sequence && !requests.at(2).work->sequence;
        QkmNativeOutputProbe::reset();
        for (const EmittedRequest &req : std::as_const(requests)) {
            const int downsBefore = QkmNativeOutputProbe::sendInputDownCount(VK_ESCAPE);
            const int upsBefore = QkmNativeOutputProbe::sendInputUpCount(VK_ESCAPE);
            SendInputTask task(req.row, req.keys, req.direction, req.original, req.mode, req.state,
                req.table, req.generation, req.work ? req.work->sequence : nullptr);
            task.run();
            if (req.direction == KEY_DOWN && QkmNativeOutputProbe::sendInputDownCount(VK_ESCAPE) > downsBefore) {
                Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Esc"));
            }
            if (req.direction == KEY_UP && QkmNativeOutputProbe::sendInputUpCount(VK_ESCAPE) > upsBefore) {
                Worker::removePressedVirtualKey(QStringLiteral("Esc"));
            }
        }
        if (s1) {
            s1->cancelled.storeRelease(1);
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            auto &c = SendInputTask::s_SendInputTaskControllerMap[timingSource[0].Original_Key];
            c.sequence = c.activeSequence = s1;
        }
        {
            const int downsBefore = QkmNativeOutputProbe::sendInputDownCount(VK_ESCAPE);
            SendInputTask directDown(0, timingSource[0].MappingKeys_KeyUp, KEY_DOWN, timingSource[0].Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource, 0);
            directDown.run();
            if (QkmNativeOutputProbe::sendInputDownCount(VK_ESCAPE) > downsBefore) {
                Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Esc"));
            }
            const int upsBefore = QkmNativeOutputProbe::sendInputUpCount(VK_ESCAPE);
            SendInputTask directUp(0, timingSource[0].MappingKeys_KeyUp, KEY_UP, timingSource[0].Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource, 0);
            directUp.run();
            if (QkmNativeOutputProbe::sendInputUpCount(VK_ESCAPE) > upsBefore) {
                Worker::removePressedVirtualKey(QStringLiteral("Esc"));
            }
        }
        keyseqWithSingleKeyup = disconnected && wrapperUnbound && s1
            && QkmNativeOutputProbe::sendInputDownCount(VK_ESCAPE) == 2
            && QkmNativeOutputProbe::sendInputUpCount(VK_ESCAPE) == 2;

        // Reverse: single-key Mapping_Keys + KeySequence MappingKeys_KeyUp after KeyUp interruption.
        requests.clear();
        SendInputTask::clearSendInputTaskControllerMap();
        Worker::s_runningKeySequenceOrikeyList.clear();
        Worker::clearPressedVirtualKeysList();
        timingSource[0].Original_Key = QStringLiteral("QkmBoundary1B");
        timingSource[0].Mapping_Keys = QStringList{QStringLiteral("Num1")};
        timingSource[0].MappingKeys_KeyUp = QStringList{QStringLiteral("Esc"), QStringLiteral("Enter")};
        timingSource[0].RepeatMode = REPEAT_MODE_NONE;

        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].MappingKeys_KeyUp, KEY_DOWN, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        QSharedPointer<KeySequenceContext> sKu = requests.isEmpty() ? nullptr : requests.last().work->sequence;
        if (sKu) {
            sKu->cancelled.storeRelease(1);
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            auto &c = SendInputTask::s_SendInputTaskControllerMap[timingSource[0].Original_Key];
            c.sequence = c.activeSequence = sKu;
        }
        requests.clear();
        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].Mapping_Keys, KEY_DOWN, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        worker->emit_sendInputKeysSignal_Wrapper(0, timingSource[0].Mapping_Keys, KEY_UP, timingSource[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource);
        const bool reverseUnbound = requests.size() == 2 && !requests.at(0).work->sequence && !requests.at(1).work->sequence;
        QkmNativeOutputProbe::reset();
        for (const EmittedRequest &req : std::as_const(requests)) {
            const int downsBefore = QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD1);
            const int upsBefore = QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1);
            SendInputTask task(req.row, req.keys, req.direction, req.original, req.mode, req.state,
                req.table, req.generation, req.work ? req.work->sequence : nullptr);
            task.run();
            if (req.direction == KEY_DOWN && QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD1) > downsBefore) {
                Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num1"));
            }
            if (req.direction == KEY_UP && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) > upsBefore) {
                Worker::removePressedVirtualKey(QStringLiteral("Num1"));
            }
        }
        {
            const int downsBefore = QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD1);
            SendInputTask directDown(0, timingSource[0].Mapping_Keys, KEY_DOWN, timingSource[0].Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource, 0);
            directDown.run();
            if (QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD1) > downsBefore) {
                Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num1"));
            }
            const int upsBefore = QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1);
            SendInputTask directUp(0, timingSource[0].Mapping_Keys, KEY_UP, timingSource[0].Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &timingSource, 0);
            directUp.run();
            if (QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) > upsBefore) {
                Worker::removePressedVirtualKey(QStringLiteral("Num1"));
            }
        }
        singleKeydownWithKeyseqKeyup = disconnected && reverseUnbound && sKu
            && QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD1) == 2
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 2;

        requests.clear();
        SendInputTask::clearSendInputTaskControllerMap();
        QKeyMapper::KeyMappingDataList = &source;
        Worker::s_runningKeySequenceOrikeyList.clear();
        Worker::clearPressedVirtualKeysList();
        singleKeydownWithKeyseqKeyup = singleKeydownWithKeyseqKeyup && SendInputWorkItem::outstanding() == 0;
    }

    // Boundary 3: explicit UP operator (↓Num1 » ↑Num1+Num2⏱200) must drop Num1 from heldKeys before break cleanup.
    bool explicitUpBeforeBreak = false;
    bool failedExplicitUpRetained = false;
    {
        QList<MAP_KEYDATA> mixedSource{MAP_KEYDATA()};
        mixedSource[0].Original_Key = QStringLiteral("QkmBoundary3");
        mixedSource[0].Mapping_Keys = QStringList{QStringLiteral("↓Num1"), QStringLiteral("↑Num1+Num2⏱200")};
        const QString step1Key = QStringLiteral("QkmBoundary3:KeySequence1");
        const QString step2Key = QStringLiteral("QkmBoundary3:KeySequence2");
        QKeyMapper::KeyMappingDataList = &mixedSource;
        Worker::clearPressedVirtualKeysList();
        SendInputTask::clearSendInputTaskControllerMap();
        {
            SendInputTask seedCtrl(0, mixedSource[0].Mapping_Keys, KEY_DOWN, mixedSource[0].Original_Key,
                SENDMODE_KEYSEQ_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &mixedSource, 0);
        }
        auto mixedController = SendInputTask::s_SendInputTaskControllerMap[mixedSource[0].Original_Key];
        mixedController.activeSequence = QSharedPointer<KeySequenceContext>::create();
        mixedController.activeSequence->source = &mixedSource;
        mixedController.activeSequence->row = 0;
        mixedController.task_stop_flag->storeRelease(INPUTSTOP_NONE);
        QkmNativeOutputProbe::reset();

        worker->sendInputKeys(0, QStringList{QStringLiteral("↓Num1")}, KEY_DOWN, step1Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        worker->sendInputKeys(0, QStringList{QStringLiteral("↓Num1")}, KEY_UP, step1Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        const bool step1Held = mixedController.activeSequence->heldKeys.contains(QStringLiteral("Num1"))
            && QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD1) == 1
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 0;

        QkmNativeOutputProbe::breakAfterDown(mixedController.task_stop_flag, VK_NUMPAD2, INPUTSTOP_KEYSEQ);
        worker->sendInputKeys(0, QStringList{QStringLiteral("↑Num1+Num2⏱200")}, KEY_DOWN, step2Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        const bool step2DroppedHeld = !mixedController.activeSequence->heldKeys.contains(QStringLiteral("Num1"))
            && !mixedController.activeSequence->heldKeys.contains(QStringLiteral("Num2"));
        worker->cleanupInterruptedKeySequenceState(mixedSource[0].Original_Key, 0, &mixedSource, 0, mixedController.activeSequence);
        const bool noExtraUpOnBreak = QkmNativeOutputProbe::sendInputDownCount(VK_NUMPAD2) == 1
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD2) == 1
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 1;

        // Cross-step cleanup right before Step 2 KEY_UP (after Step 1 finishes its no-op KEY_UP).
        Worker::clearPressedVirtualKeysList();
        mixedController.activeSequence->heldKeys.clear();
        mixedController.task_stop_flag->storeRelease(INPUTSTOP_NONE);
        QkmNativeOutputProbe::reset();
        worker->sendInputKeys(0, QStringList{QStringLiteral("↓Num1")}, KEY_DOWN, step1Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        worker->sendInputKeys(0, QStringList{QStringLiteral("↓Num1")}, KEY_UP, step1Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        worker->sendInputKeys(0, QStringList{QStringLiteral("↑Num1+Num2")}, KEY_DOWN, step2Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        const bool crossStepHeldOnlyNum2 = !mixedController.activeSequence->heldKeys.contains(QStringLiteral("Num1"))
            && mixedController.activeSequence->heldKeys.contains(QStringLiteral("Num2"));
        QkmNativeOutputProbe::reset();
        worker->cleanupInterruptedKeySequenceState(mixedSource[0].Original_Key, 0, &mixedSource, 0, mixedController.activeSequence);
        const bool crossStepSingleUp = QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 0
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD2) == 1;

        explicitUpBeforeBreak = step1Held && step2DroppedHeld && noExtraUpOnBreak
            && crossStepHeldOnlyNum2 && crossStepSingleUp;

        // A rejected explicit UP must remain owned until a later admitted cleanup succeeds.
        mixedController.task_stop_flag->storeRelease(INPUTSTOP_NONE);
        QkmNativeOutputProbe::reset();
        worker->sendInputKeys(0, {QStringLiteral("↓Num1")}, KEY_DOWN, step1Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        QkmNativeOutputProbe::failNextSendInputUp(VK_NUMPAD1);
        worker->sendInputKeys(0, {QStringLiteral("↑Num1")}, KEY_DOWN, step2Key,
            SENDMODE_KEYSEQ_NORMAL, mixedController, &mixedSource, 0);
        const bool retainedAfterFailure = mixedController.activeSequence->heldKeys.contains(QStringLiteral("Num1"))
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 0;
        worker->cleanupInterruptedKeySequenceState(mixedSource[0].Original_Key, 0, &mixedSource, 0, mixedController.activeSequence);
        failedExplicitUpRetained = retainedAfterFailure && mixedController.activeSequence->heldKeys.isEmpty()
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 1;
        QKeyMapper::KeyMappingDataList = &source;
        SendInputTask::clearSendInputTaskControllerMap();
        Worker::clearPressedVirtualKeysList();
    }

#ifdef FAKERINPUT_SUPPORT
    // Boundary 2: FakerInput sequences emit dwExtraInfo == 0 hook echoes into pressedRealKeysListRemoveMultiInput.
    // Release uses the local HID report and row method, preserving unrelated real-key bookkeeping
    // and borrower rows while keeping ordinary SendInput rows isolated from FakerInput reports.
    bool fakerKeyboardBreakRelease = false;
    bool fakerMouseBreakRelease = false;
    bool fakerBorrowerProtected = false;
    bool fakerSendInputIsolation = false;
    bool fakerFallbackPendingReleased = false;
    bool fakerMissingReportNoFallback = false;
    {
        FakerInputEchoMirror150::reset();
        QkmNativeOutputProbe::resetFakerInput();
        {
            QMutexLocker fakerLock(&Worker::s_FakerInputClient_Mutex);
            Worker::s_FakerInputKeyboardReport_ShiftFlags = 0;
            std::memset(Worker::s_FakerInputKeyboardReport_KeyCodes, 0, sizeof(Worker::s_FakerInputKeyboardReport_KeyCodes));
            Worker::s_FakerInputMouseReport_Buttons = 0;
        }
        Worker::FakerInputClient_Alloc();
        Worker::FakerInputClient_Connect();
        QkmNativeOutputProbe::setFakerInputObservers(&FakerInputEchoMirror150::onKeyboard, &FakerInputEchoMirror150::onMouse);

        QList<MAP_KEYDATA> fakerSource{MAP_KEYDATA()};
        fakerSource[0].Original_Key = QStringLiteral("QkmFakerSeq150");
        fakerSource[0].Mapping_Keys = QStringList{QStringLiteral("L-Ctrl+Num1+Num2⏱400"), QStringLiteral("Num0⏱25")};
        fakerSource[0].SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_FAKERINPUT;
        const QString fakerOwn = QStringLiteral("QkmFakerSeq150:KeySequence1");
        const QString fakerBorrower = QStringLiteral("QkmFakerBorrower150");
        QKeyMapper::KeyMappingDataList = &fakerSource;
        Worker::clearPressedVirtualKeysList();
        SendInputTask::clearSendInputTaskControllerMap();

        // Seed unrelated real-key bookkeeping; this is not a physical keyboard test.
        Worker::updatePressedRealKeysList(QStringLiteral("W"), KEY_DOWN);

        {
            SendInputTask seedCtrl(0, fakerSource[0].Mapping_Keys, KEY_DOWN, fakerSource[0].Original_Key,
                SENDMODE_KEYSEQ_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &fakerSource, 0);
        }
        auto fakerController = SendInputTask::s_SendInputTaskControllerMap[fakerSource[0].Original_Key];
        fakerController.activeSequence = QSharedPointer<KeySequenceContext>::create();
        fakerController.activeSequence->source = &fakerSource;
        fakerController.activeSequence->row = 0;
        fakerController.task_stop_flag->storeRelease(INPUTSTOP_NONE);
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();

        worker->sendInputKeys(0, QStringList{QStringLiteral("L-Ctrl+Num1+Num2")}, KEY_DOWN, fakerOwn,
            SENDMODE_KEYSEQ_NORMAL, fakerController, &fakerSource, 0);
        const bool echoPolluted = Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("L-Ctrl"))
            && Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Num1"))
            && Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Num2"))
            && Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("W"));

        // Interrupt cross-step (simulating Break during wait) with dwExtraInfo==0 echo still present.
        worker->cleanupInterruptedKeySequenceState(fakerSource[0].Original_Key, 0, &fakerSource, 0, fakerController.activeSequence);
        const QList<BYTE> kbdAfterCleanup = QkmNativeOutputProbe::lastFakerInputKeyCodes();
        bool kbdReportCleared = QkmNativeOutputProbe::lastFakerInputShiftFlags() == 0;
        for (BYTE code : kbdAfterCleanup) {
            kbdReportCleared = kbdReportCleared && code == 0;
        }
        const bool unrelatedPhysicalIntact = Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("W"))
            && QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0;
        fakerKeyboardBreakRelease = echoPolluted && kbdReportCleared && unrelatedPhysicalIntact
            && !Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Num1"))
            && !Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Num2"))
            && !Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("L-Ctrl"));

        // Mouse button + keyboard combination inside FakerInput sequence.
        FakerInputEchoMirror150::reset();
        Worker::clearPressedVirtualKeysList();
        fakerSource[0].Mapping_Keys = QStringList{QStringLiteral("Mouse-L+Num1⏱400"), QStringLiteral("Num0")};
        fakerController.activeSequence = QSharedPointer<KeySequenceContext>::create();
        fakerController.activeSequence->source = &fakerSource;
        fakerController.activeSequence->row = 0;
        fakerController.task_stop_flag->storeRelease(INPUTSTOP_NONE);
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->sendInputKeys(0, QStringList{QStringLiteral("Mouse-L+Num1")}, KEY_DOWN, fakerOwn,
            SENDMODE_KEYSEQ_NORMAL, fakerController, &fakerSource, 0);
        const bool mouseEchoPolluted = Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Mouse-L"))
            && (QkmNativeOutputProbe::lastFakerInputMouseButtons() & FAKERINPUT_MOUSE_BUTTON_LEFT) != 0;
        worker->cleanupInterruptedKeySequenceState(fakerSource[0].Original_Key, 0, &fakerSource, 0, fakerController.activeSequence);
        const QList<BYTE> kbdAfterMouseCleanup = QkmNativeOutputProbe::lastFakerInputKeyCodes();
        bool mouseKbdZero = true;
        for (BYTE code : kbdAfterMouseCleanup) {
            mouseKbdZero = mouseKbdZero && code == 0;
        }
        fakerMouseBreakRelease = mouseEchoPolluted && mouseKbdZero
            && QkmNativeOutputProbe::lastFakerInputMouseButtons() == 0
            && !Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Mouse-L"))
            && !Worker::isPressedRealKeysRemoveMultiInputContains(QStringLiteral("Num1"));

        // Borrower protection: active borrower holds Num1; only Num2 releases on break, Num1 stays down until last borrower leaves.
        FakerInputEchoMirror150::reset();
        Worker::clearPressedVirtualKeysList();
        fakerSource[0].Mapping_Keys = QStringList{QStringLiteral("Num1+Num2⏱400"), QStringLiteral("Num0")};
        fakerController.activeSequence = QSharedPointer<KeySequenceContext>::create();
        fakerController.activeSequence->source = &fakerSource;
        fakerController.activeSequence->row = 0;
        {
            QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
            Worker::pressedMappingKeysMap[fakerBorrower] = QStringList{QStringLiteral("Num1")};
        }
        QkmNativeOutputProbe::resetFakerInput();
        worker->sendInputKeys(0, QStringList{QStringLiteral("Num1+Num2")}, KEY_DOWN, fakerOwn,
            SENDMODE_KEYSEQ_NORMAL, fakerController, &fakerSource, 0);
        worker->cleanupInterruptedKeySequenceState(fakerSource[0].Original_Key, 0, &fakerSource, 0, fakerController.activeSequence);
        const QList<BYTE> codesWhileBorrowed = QkmNativeOutputProbe::lastFakerInputKeyCodes();
        const bool num1HeldWhileBorrowed = codesWhileBorrowed.contains(Worker::VirtualKeyCodeToHIDUsageCode(VK_NUMPAD1))
            && !codesWhileBorrowed.contains(Worker::VirtualKeyCodeToHIDUsageCode(VK_NUMPAD2));
        {
            QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
            Worker::pressedMappingKeysMap.remove(fakerBorrower);
            Worker::pressedMappingKeysMap[fakerOwn] = QStringList{QStringLiteral("Num1")};
        }
        worker->cleanupInterruptedKeySequenceState(fakerSource[0].Original_Key, 0, &fakerSource, 0, fakerController.activeSequence);
        bool allReleasedAfterBorrower = true;
        for (BYTE code : QkmNativeOutputProbe::lastFakerInputKeyCodes()) {
            allReleasedAfterBorrower = allReleasedAfterBorrower && code == 0;
        }
        fakerBorrowerProtected = num1HeldWhileBorrowed && allReleasedAfterBorrower;

        // An accepted control-key fallback DOWN needs an UP even before its Hook echo arrives.
        QkmNativeOutputProbe::setFakerInputObservers(nullptr, nullptr);
        Worker::clearPressedVirtualKeysList();
        fakerController.activeSequence = QSharedPointer<KeySequenceContext>::create();
        fakerController.activeSequence->source = &fakerSource;
        fakerController.activeSequence->row = 0;
        fakerController.task_stop_flag->storeRelease(INPUTSTOP_NONE);
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        QkmNativeOutputProbe::breakAfterDown(fakerController.task_stop_flag, VK_KEY2MOUSE_UP, INPUTSTOP_KEYSEQ);
        worker->sendInputKeys(0, {QStringLiteral("Key2Mouse-Up⏱400")}, KEY_DOWN, fakerOwn,
            SENDMODE_KEYSEQ_NORMAL, fakerController, &fakerSource, 0);
        fakerFallbackPendingReleased = QkmNativeOutputProbe::sendInputDownCount(VK_KEY2MOUSE_UP) == 1
            && QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 1
            && QkmNativeOutputProbe::fakerInputCounts().value(QStringLiteral("keyboardUpdates")).toInt() == 0
            && QkmNativeOutputProbe::fakerInputCounts().value(QStringLiteral("relativeMouseUpdates")).toInt() == 0
            && Worker::getPressedVirtualKeysListSnapshot().isEmpty() && fakerController.activeSequence->heldKeys.isEmpty();

        // A stale virtual marker for an ordinary HID key is not evidence of a native fallback DOWN.
        Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Esc"));
        QkmNativeOutputProbe::reset();
        fakerController.activeSequence->heldKeys = QStringList{QStringLiteral("Esc")};
        {
            QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
            Worker::pressedMappingKeysMap[fakerOwn] = QStringList{QStringLiteral("Esc")};
        }
        worker->cleanupInterruptedKeySequenceState(fakerSource[0].Original_Key, 0, &fakerSource, 0, fakerController.activeSequence);
        fakerMissingReportNoFallback = QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0;
        Worker::removePressedVirtualKey(QStringLiteral("Esc"));

        // A SendInput row must not touch HID reports and must retain the seeded real-key Num1 safeguard.
        FakerInputEchoMirror150::reset();
        QkmNativeOutputProbe::setFakerInputObservers(nullptr, nullptr);
        Worker::updatePressedRealKeysList(QStringLiteral("Num1"), KEY_DOWN);
        fakerSource[0].Original_Key = QStringLiteral("QkmSendInputSeq150");
        fakerSource[0].SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        Worker::clearPressedVirtualKeysList();
        Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num1"));
        Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Num2"));
        {
            SendInputTask seedCtrl(0, fakerSource[0].Mapping_Keys, KEY_DOWN, fakerSource[0].Original_Key,
                SENDMODE_KEYSEQ_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &fakerSource, 0);
        }
        {
            QMutexLocker lock(&Worker::s_PressedMappingKeysMapMutex);
            Worker::pressedMappingKeysMap[QStringLiteral("QkmSendInputSeq150:KeySequence1")] = QStringList{QStringLiteral("Num1+Num2")};
        }
        auto sendInputController = SendInputTask::s_SendInputTaskControllerMap[fakerSource[0].Original_Key];
        sendInputController.activeSequence = QSharedPointer<KeySequenceContext>::create();
        sendInputController.activeSequence->source = &fakerSource;
        sendInputController.activeSequence->row = 0;
        sendInputController.activeSequence->heldKeys = QStringList{QStringLiteral("Num1"), QStringLiteral("Num2")};
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->cleanupInterruptedKeySequenceState(fakerSource[0].Original_Key, 0, &fakerSource, 0, sendInputController.activeSequence);
        fakerSendInputIsolation = QkmNativeOutputProbe::fakerInputCounts().value(QStringLiteral("keyboardUpdates")).toInt() == 0
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD1) == 0
            && QkmNativeOutputProbe::sendInputUpCount(VK_NUMPAD2) == 1;

        Worker::updatePressedRealKeysList(QStringLiteral("Num1"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("W"), KEY_UP);
        QkmNativeOutputProbe::reset();
        SendInputTask::clearSendInputTaskControllerMap();
        QKeyMapper::KeyMappingDataList = &source;
        Worker::clearPressedVirtualKeysList();
    }
#else
    const bool fakerKeyboardBreakRelease = true;
    const bool fakerMouseBreakRelease = true;
    const bool fakerBorrowerProtected = true;
    const bool fakerSendInputIsolation = true;
    const bool fakerFallbackPendingReleased = true;
    const bool fakerMissingReportNoFallback = true;
#endif

    QkmNativeOutputProbe::reset();
    return {{QStringLiteral("passed"), protectedBoth && releasedOwn && releasedLast && noDuplicate && noUnsentUp
        && lastContextRelease && lateUpRejected
        && keyseqWithSingleKeyup && singleKeydownWithKeyseqKeyup && explicitUpBeforeBreak
        && failedExplicitUpRetained && fakerKeyboardBreakRelease && fakerMouseBreakRelease && fakerBorrowerProtected
        && fakerSendInputIsolation && fakerFallbackPendingReleased && fakerMissingReportNoFallback},
        {QStringLiteral("borrower_and_physical_protected"), protectedBoth}, {QStringLiteral("unborrowed_own_release"), releasedOwn},
        {QStringLiteral("last_borrower_release"), releasedLast}, {QStringLiteral("delayed_up_echo_no_duplicate"), noDuplicate}, {QStringLiteral("cancel_before_down_no_up"), noUnsentUp},
        {QStringLiteral("last_borrower_context_release"), lastContextRelease}, {QStringLiteral("late_cancelled_up_no_replay"), lateUpRejected},
        {QStringLiteral("keyseq_with_single_keyup"), keyseqWithSingleKeyup},
        {QStringLiteral("single_keydown_with_keyseq_keyup"), singleKeydownWithKeyseqKeyup},
        {QStringLiteral("sequence_explicit_up_before_break"), explicitUpBeforeBreak},
        {QStringLiteral("failed_explicit_up_retained"), failedExplicitUpRetained},
        {QStringLiteral("fakerinput_keyboard_break_release"), fakerKeyboardBreakRelease},
        {QStringLiteral("fakerinput_mouse_break_release"), fakerMouseBreakRelease},
        {QStringLiteral("fakerinput_borrower_protected"), fakerBorrowerProtected},
        {QStringLiteral("fakerinput_sendinput_row_isolation"), fakerSendInputIsolation},
        {QStringLiteral("fakerinput_fallback_pending_released"), fakerFallbackPendingReleased},
        {QStringLiteral("fakerinput_missing_report_no_fallback"), fakerMissingReportNoFallback},
        {QStringLiteral("substituted_native_boundaries"), true}};
#endif
}

QJsonObject QkmMappingAdditionTestAccess::pressedState149(QKeyMapper *mapper)
{
    using Worker = QKeyMapper_Worker;
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool ok, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), ok}});
        passed = passed && ok;
    };
    auto *worker = Worker::getInstance();
    const auto originalSource = QKeyMapper::KeyMappingDataList;
    if (!originalSource) return {{QStringLiteral("passed"), false}};
    const auto sourceValues = *originalSource;
    const bool dirty = mapper->m_SaveSettingDirty;
    const auto load = mapper->m_MappingLoadGeneration;
    QFile file(QString::fromLatin1(CONFIG_FILENAME));
    if (!file.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    const auto disk = file.readAll(); file.close();
    const auto hook = Worker::s_AtomicHookProcState.loadAcquire();
    const auto oldLong = Worker::longPressOriginalKeysMap;
    const auto oldDouble = Worker::doublePressOriginalKeysMap;
    const bool disconnected = QObject::disconnect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys);
    QList<MAP_KEYDATA> empty, timed;
    const auto restore = qScopeGuard([&] {
        QKeyMapper::KeyMappingDataList = originalSource;
        Worker::s_AtomicHookProcState.storeRelease(hook);
        Worker::longPressOriginalKeysMap = oldLong; Worker::doublePressOriginalKeysMap = oldDouble;
        if (disconnected) QObject::connect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys, Qt::QueuedConnection);
    });
    QKeyMapper::KeyMappingDataList = &empty;
    Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
    check(disconnected && Worker::getPressedRealKeysListSnapshot().isEmpty()
        && Worker::getPressedLongPressKeysListSnapshot().isEmpty() && Worker::getPressedDoublePressKeysListSnapshot().isEmpty(),
        "isolated idle fixture has no held state and disconnects native task dispatch");
    std::atomic<int> remaining{2};
    std::thread first([&] { for (int i = 0; i < 1000; ++i) { Worker::updatePressedRealKeysList(QStringLiteral("F16@0"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("F16@0"), KEY_UP); } --remaining; });
    std::thread second([&] { for (int i = 0; i < 1000; ++i) { Worker::updatePressedRealKeysList(QStringLiteral("F17@1"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("F17@1"), KEY_UP); } --remaining; });
    bool consistent = true;
    int snapshots = 0;
    do {
        QStringList raw, normalized;
        Worker::getPressedRealKeysSnapshots(raw, normalized);
        QStringList expected;
        for (const auto &key : raw) { const auto base = Worker::getKeycodeStringRemoveMultiInput(key); if (!expected.contains(base)) expected.append(base); }
        consistent = consistent && expected == normalized;
        ++snapshots;
    } while (remaining.load() != 0);
    first.join(); second.join();
    QCoreApplication::processEvents();
    check(consistent && snapshots > 0 && Worker::getPressedRealKeysListSnapshot().isEmpty()
        && Worker::getPressedRealKeysListRemoveMultiInputSnapshot().isEmpty(), "two real producers and paired readers retain atomic list consistency and release their own keys");
    int realCallbacks = 0, timedCallbacks = 0;
    const auto realObserver = QObject::connect(mapper, &QKeyMapper::updateKeyLineEditWithRealKeyListChanged_Signal, mapper, [&] {
        QStringList raw, normalized; Worker::getPressedRealKeysSnapshots(raw, normalized); ++realCallbacks;
    }, Qt::DirectConnection);
    const auto timedObserver = QObject::connect(worker, &Worker::sendInputKeys_Signal, worker, [&] {
        (void)Worker::getPressedLongPressKeysListSnapshot(); (void)Worker::getPressedDoublePressKeysListSnapshot();
        (void)Worker::getPressedRealKeysListSnapshot(); ++timedCallbacks;
    }, Qt::DirectConnection);
    const auto unwatch = qScopeGuard([&] { QObject::disconnect(realObserver); QObject::disconnect(timedObserver); });
    auto *line = mapper->findChild<QLineEdit *>(QStringLiteral("originalKeyRecordLineEdit"));
    auto *item = mapper->m_ItemSetupDialog;
    auto *itemLine = item ? item->findChild<QLineEdit *>(QStringLiteral("keyRecordLineEdit")) : nullptr;
    if (!line || !itemLine) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto mainText = line->text(), itemText = itemLine->text();
    const QScopedValueRollback<int> mode(mapper->m_OriginalKeyEditMode, KEYRECORD_EDITMODE_CAPTURE);
    const auto restoreText = qScopeGuard([&] { line->setText(mainText); itemLine->setText(itemText); });
    mapper->activateWindow(); QCoreApplication::processEvents();
    line->setFocus(Qt::OtherFocusReason); QCoreApplication::processEvents();
    Worker::updatePressedRealKeysList(QStringLiteral("F8"), KEY_DOWN); QCoreApplication::processEvents();
    item->updateKeyRecordLineEditWithRealKeyListChanged(QStringLiteral("F8"), KEY_DOWN);
    Worker::updatePressedRealKeysList(QStringLiteral("F9"), KEY_DOWN); QCoreApplication::processEvents();
    item->updateKeyRecordLineEditWithRealKeyListChanged(QStringLiteral("F9"), KEY_DOWN);
    check(line->hasFocus() && line->text() == QStringLiteral("F8+F9") && itemLine->text() == QStringLiteral("F8+F9"),
        "main signal reader and Item callback render the same quiet paired snapshot; this is a component check, not a GUI input baseline");
    Worker::updatePressedRealKeysList(QStringLiteral("F8"), KEY_UP); QCoreApplication::processEvents();
    item->updateKeyRecordLineEditWithRealKeyListChanged(QStringLiteral("F8"), KEY_UP);
    Worker::updatePressedRealKeysList(QStringLiteral("F9"), KEY_UP); QCoreApplication::processEvents();
    item->updateKeyRecordLineEditWithRealKeyListChanged(QStringLiteral("F9"), KEY_UP);
    check(realCallbacks == 4 && !mapper->m_isOriginalKeyLineEdit_CapturingKey,
        "all four real-key callbacks can reenter snapshot helpers after the nonrecursive lock was released");
    MAP_KEYDATA longRow; longRow.Original_Key = QStringLiteral("F8") + SEPARATOR_LONGPRESS + QStringLiteral("50");
    longRow.Mapping_Keys = longRow.MappingKeys_KeyUp = QStringList{QStringLiteral("Unmapped149")};
    longRow.DisableFnKeySwitch = true; timed.append(longRow);
    MAP_KEYDATA doubleRow = longRow; doubleRow.Original_Key = QStringLiteral("F9✖50"); timed.append(doubleRow);
    QKeyMapper::KeyMappingDataList = &timed;
    Worker::longPressOriginalKeysMap.clear(); Worker::doublePressOriginalKeysMap.clear();
    Worker::collectLongPressOriginalKeysMap(); Worker::collectDoublePressOriginalKeysMap();
    Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
    Worker::longPressKeyProc(longRow.Original_Key, KEY_DOWN);
    Worker::doublePressKeyProc(QStringLiteral("F9✖"), KEY_DOWN);
    check(Worker::isPressedLongPressKeysContains(longRow.Original_Key)
        && Worker::isPressedDoublePressKeysContains(QStringLiteral("F9✖")), "timed DOWN inserts both independently protected states");
    Worker::longPressKeyProc(QStringLiteral("F8"), KEY_UP);
    Worker::doublePressKeyProc(QStringLiteral("F9"), KEY_UP);
    check(Worker::getPressedLongPressKeysListSnapshot().isEmpty() && Worker::getPressedDoublePressKeysListSnapshot().isEmpty()
        && timedCallbacks == 4, "timed UP removes matching states and every DOWN/UP callback safely reenters all snapshot helpers");
    QKeyMapper::KeyMappingDataList = originalSource;
    Worker::s_AtomicHookProcState.storeRelease(hook);
    check(*originalSource == sourceValues && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
        && file.open(QIODevice::ReadOnly) && file.readAll() == disk, "the component checks leave the actual configuration, dirty, load and disk unchanged");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("paired_snapshots"), snapshots},
        {QStringLiteral("real_callbacks"), realCallbacks}, {QStringLiteral("timed_callbacks"), timedCallbacks},
        {QStringLiteral("formal_gui_baseline"), false}, {QStringLiteral("native_dispatch_disconnected"), disconnected}};
}

QJsonObject QkmMappingAdditionTestAccess::mappingOriginalConflictGui(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks, notifications;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
    const QStringList variants{QStringLiteral("normal_duplicate"), QStringLiteral("normal_common"),
        QStringLiteral("common_no"), QStringLiteral("common_yes"), QStringLiteral("common_disabled_no"), QStringLiteral("common_disabled_yes"),
        QStringLiteral("common_self"), QStringLiteral("common_self_disabled")};
    if (!mapper || !variants.contains(variant)) return {{QStringLiteral("passed"), false}};
    const bool common = variant.startsWith(QStringLiteral("common_"));
    const bool commonSelf = variant.startsWith(QStringLiteral("common_self"));
    const bool confirmOtherRows = common && !commonSelf;
    const bool cancelled = confirmOtherRows && variant.endsWith(QStringLiteral("_no"));
    const bool initiallyDisabled = variant.startsWith(QStringLiteral("common_disabled_")) || variant == QStringLiteral("common_self_disabled");
    const QString newOriginal = variant == QStringLiteral("normal_common") ? QStringLiteral("E") : QStringLiteral("C");
    const auto click = [](QWidget *target, const QPoint &point, bool twice = false) {
        const QPointF top = target->mapTo(target->window(), point), screen = target->mapToGlobal(point);
        for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease,
                               QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease}) {
            if (!twice && type == QEvent::MouseButtonDblClick) break;
            QMouseEvent event(type, point, top, screen, Qt::LeftButton,
                type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(target, &event);
        }
    };
    const auto key = [](QObject *target, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString &text = QString()) {
        QKeyEvent press(QEvent::KeyPress, code, modifiers, text), release(QEvent::KeyRelease, code, modifiers, text);
        QCoreApplication::sendEvent(target, &press); QCoreApplication::sendEvent(target, &release);
    };
    const auto edit = [&](QLineEdit *line, const QString &text) {
        click(line, line->rect().center()); key(line, Qt::Key_A, Qt::ControlModifier);
        for (QChar ch : text) key(line, ch.unicode(), Qt::ShiftModifier, QString(ch));
    };
    const auto patch = [](QJsonArray &sources, int tab, int row, const QString &part, const QJsonObject &values) {
        auto source = sources.at(tab).toObject(); auto rows = source.value(QStringLiteral("rows")).toArray();
        auto item = rows.at(row).toObject(); auto fields = item.value(part).toObject();
        for (auto it = values.constBegin(); it != values.constEnd(); ++it) fields.insert(it.key(), it.value());
        item.insert(part, fields); rows[row] = item; source.insert(QStringLiteral("rows"), rows); sources[tab] = source;
    };
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray ini = disk();
    const quint64 load = mapper->m_MappingLoadGeneration;
    const int target = common ? QKeyMapper::findCommonMappingTabIndex() : QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
    if (common) {
        auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
        if (!tabs || target < 0) return {{QStringLiteral("passed"), false}};
        click(tabs->tabBar(), tabs->tabBar()->tabRect(target).center());
    }
    QString error;
    const auto before = mapper->collectAutomationSourceSnapshot(error);
    const auto sources = before.value(QStringLiteral("sources")).toArray();
    if (!error.isEmpty() || sources.size() != 2 || target < 0 || target >= sources.size()
        || !QKeyMapper::KeyMappingDataList || QKeyMapper::KeyMappingDataList->size() != 2)
        return {{QStringLiteral("passed"), false}};
    const auto old = QKeyMapper::KeyMappingDataList->first();
    check(!ini.isEmpty() && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Edit141Seed")
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && !mapper->m_SaveSettingDirty
        && QKeyMapper::s_KeyMappingTabWidgetCurrentIndex == target, "startup selects the dedicated clean idle source");
    check(old.Original_Key == (common ? QStringLiteral("F13") : QStringLiteral("A"))
        && old.Mapping_Keys == QStringList{QStringLiteral("B")} && old.Disabled == initiallyDisabled
        && old.SendMappingKeyMethod == 3 && sources.first().toObject().value(QStringLiteral("include_common")).toBool()
            == (!commonSelf && variant != QStringLiteral("normal_duplicate")), "the fixture has the intended independent target and Common policy");
    if (!passed) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}, {QStringLiteral("before"), before}};
    const quint64 epoch = mapper->m_AutomationSourceEpoch;
    const auto analysis = mapper->analyzeOriginalKeyConflict(target, 0, newOriginal, old.Disabled);
    QList<QPair<int, int>> expectedOtherRows;
    if (confirmOtherRows) expectedOtherRows.append(qMakePair(0, 1));
    check(analysis.sourceAvailable && analysis.disableCurrentRow == (!confirmOtherRows && !initiallyDisabled)
        && analysis.disableOtherRows == expectedOtherRows,
        "pure analysis predicts the original GUI current-row and other-row conflict effects, including disabled Common");
    const auto invalidTab = mapper->analyzeOriginalKeyConflict(-1, 0, newOriginal, false);
    const auto missingTab = mapper->analyzeOriginalKeyConflict(QKeyMapper::s_KeyMappingTabInfoList.size(), 0, newOriginal, false);
    const auto invalidRow = mapper->analyzeOriginalKeyConflict(target, QKeyMapper::KeyMappingDataList->size(), newOriginal, false);
    check(!invalidTab.sourceAvailable && !missingTab.sourceAvailable && !invalidRow.sourceAvailable
        && invalidTab.disableOtherRows.isEmpty() && invalidRow.confirmationMessage.isEmpty(),
        "out-of-range source positions are unavailable, never an approved no-conflict plan");
    check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty() && !mapper->m_SaveSettingDirty
        && mapper->m_AutomationSourceEpoch == epoch && mapper->m_MappingLoadGeneration == load && disk() == ini
        && !QApplication::activeModalWidget(), "analysis leaves the complete source, revision, dirty, disk and UI unchanged");
    auto *table = mapper->m_KeyMappingDataTable;
    if (!table || table->isRowHidden(0)) return {{QStringLiteral("passed"), false}};
    click(table->viewport(), table->visualRect(table->model()->index(0, ORIGINAL_KEY_COLUMN)).center(), true);
    auto *dialog = mapper->m_ItemSetupDialog;
    auto *original = dialog->findChild<QLineEdit *>(QStringLiteral("originalKeyLineEdit"));
    auto *mapping = dialog->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKeyLineEdit"));
    auto *update = dialog->findChild<QPushButton *>(QStringLiteral("updateMappingInfoButton"));
    const auto close = qScopeGuard([&] { if (dialog->isVisible()) key(dialog, Qt::Key_Escape); });
    if (!dialog->isVisible() || !original || !mapping || !update) return {{QStringLiteral("passed"), false}};
    check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty(), "real double click opens the original source without changes");
    edit(original, newOriginal); edit(mapping, QStringLiteral("Z"));
    check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty() && !mapper->m_SaveSettingDirty,
        "real original and mapping key input remain an uncommitted draft");
    const auto connection = QObject::connect(mapper, &QKeyMapper::keyMappingTableItemCheckStateChanged_Signal,
        mapper, [&](int row, int column, bool checked) {
            notifications.append(QJsonObject{{QStringLiteral("row"), row}, {QStringLiteral("column"), column}, {QStringLiteral("checked"), checked}});
        });
    const auto unwatch = qScopeGuard([&] { QObject::disconnect(connection); });
    QJsonObject during, confirmation;
    QJsonValue dirtyDuring;
    int replies = 0;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box || box->parentWidget() != mapper || box->windowTitle() != QString::fromLatin1(PROGRAM_NAME)
            || !box->button(QMessageBox::Yes) || !box->button(QMessageBox::No)
            || !box->text().contains(newOriginal) || !box->text().contains(QStringLiteral("Normal"))) return;
        answer.stop(); ++replies;
        confirmation = {{QStringLiteral("default_no"), box->defaultButton() == box->button(QMessageBox::No)},
            {QStringLiteral("owned_parent"), true}, {QStringLiteral("text"), box->text()}};
        during = mapper->collectAutomationSourceSnapshot(error);
        dirtyDuring = mapper->m_SaveSettingDirty;
        click(box->button(cancelled ? QMessageBox::No : QMessageBox::Yes), box->button(cancelled ? QMessageBox::No : QMessageBox::Yes)->rect().center());
    });
    answer.start(10);
    click(update, update->rect().center());
    answer.stop();
    const auto after = mapper->collectAutomationSourceSnapshot(error);
    check(error.isEmpty() && replies == (confirmOtherRows ? 1 : 0), "a Common original-key change that disables ordinary rows asks for its modal decision");
    if (confirmOtherRows) {
        auto tentative = sources;
        patch(tentative, target, 0, QStringLiteral("fields"), {{QString::fromLatin1(KEYMAPDATA_ORIGINALKEYS), newOriginal}});
        check(during.value(QStringLiteral("sources")).toArray() == tentative && dirtyDuring == QJsonValue(false)
            && confirmation.value(QStringLiteral("default_no")).toBool(),
            "the original GUI exposes its tentative original key before a default-No decision, with other rows and dirty unchanged");
    }
    check(analysis.confirmationMessage == confirmation.value(QStringLiteral("text")).toString(),
        "pure analysis predicts the independently displayed GUI confirmation text, or no confirmation");
    auto expected = sources;
    if (!cancelled) {
        patch(expected, target, 0, QStringLiteral("fields"), {
            {QString::fromLatin1(KEYMAPDATA_ORIGINALKEYS), newOriginal}, {QString::fromLatin1(KEYMAPDATA_MAPPINGKEYS), QJsonArray{QStringLiteral("Z")}},
            {QString::fromLatin1(KEYMAPDATA_MAPPINGKEYS_COMMENTS), QJsonArray{QString()}},
            {QString::fromLatin1(KEYMAPDATA_DISABLED), initiallyDisabled || !confirmOtherRows}});
        patch(expected, target, 0, QStringLiteral("derived"), {{QStringLiteral("pure_mapping_keys"), QJsonArray{QStringLiteral("Z")}}});
        if (confirmOtherRows) patch(expected, 0, 1, QStringLiteral("fields"), {{QString::fromLatin1(KEYMAPDATA_DISABLED), true}});
    }
    check(after.value(QStringLiteral("sources")).toArray() == expected,
        "the final original, mapping, disabled patches and every other source field and derived sample match the actual decision");
    const int expectedNotifications = cancelled || (commonSelf && initiallyDisabled) ? 0 : 1;
    check(notifications.size() == expectedNotifications && (notifications.isEmpty()
        || (notifications.first().toObject().value(QStringLiteral("column")).toInt() == DISABLED_COLUMN
            && notifications.first().toObject().value(QStringLiteral("checked")).toBool())),
        "only the accepted disable emits one actual checkbox notification");
    check(mapper->m_SaveSettingDirty == !cancelled && mapper->m_MappingLoadGeneration == load && disk() == ini,
        "accepted decisions dirty only memory; refusal, load generation and disk retain their original state");
    if (cancelled) check(after == before && original->text() == newOriginal && mapping->text() == QStringLiteral("Z"),
        "No restores the complete model and dirty while retaining both user drafts for review");
    key(dialog, Qt::Key_Escape);
    check(!dialog->isVisible() && mapper->collectAutomationSourceSnapshot(error) == after && error.isEmpty() && disk() == ini,
        "Escape preserves the final accepted or refused model and disk");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("before"), before}, {QStringLiteral("after"), after}, {QStringLiteral("during_confirmation"), confirmOtherRows ? QJsonValue(during) : QJsonValue()},
        {QStringLiteral("dirty_during_confirmation"), dirtyDuring}, {QStringLiteral("confirmation"), confirmation},
        {QStringLiteral("replies"), replies}, {QStringLiteral("notifications"), notifications},
        {QStringLiteral("analysis"), QJsonObject{{QStringLiteral("source_available"), analysis.sourceAvailable},
            {QStringLiteral("disable_current"), analysis.disableCurrentRow}, {QStringLiteral("other_row_count"), analysis.disableOtherRows.size()},
            {QStringLiteral("confirmation"), analysis.confirmationMessage}}},
        {QStringLiteral("target_source"), target}, {QStringLiteral("formal_mcp_update"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::mappingDisabledGui(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
    const bool common = variant == QStringLiteral("common"), hidden = variant == QStringLiteral("hidden");
    const bool initialDisabled = variant == QStringLiteral("disabled");
    if (!mapper || (!common && !hidden && !initialDisabled && variant != QStringLiteral("normal")))
        return {{QStringLiteral("passed"), false}};
    const auto click = [](QWidget *target, const QPoint &point, bool twice = false) {
        const QPointF top = target->mapTo(target->window(), point), screen = target->mapToGlobal(point);
        for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease,
                               QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease}) {
            if (!twice && type == QEvent::MouseButtonDblClick) break;
            QMouseEvent event(type, point, top, screen, Qt::LeftButton,
                type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(target, &event);
        }
    };
    const auto escape = [](QWidget *target) {
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), release(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(target, &press); QCoreApplication::sendEvent(target, &release);
    };
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray ini = disk();
    const quint64 load = mapper->m_MappingLoadGeneration;
    const int target = common ? QKeyMapper::findCommonMappingTabIndex() : QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
    if (common) {
        auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
        if (!tabs || target < 0) return {{QStringLiteral("passed"), false}};
        click(tabs->tabBar(), tabs->tabBar()->tabRect(target).center());
    }
    QString error;
    const auto before = mapper->collectAutomationSourceSnapshot(error);
    if (!error.isEmpty() || target < 0 || !QKeyMapper::KeyMappingDataList || QKeyMapper::KeyMappingDataList->size() != 2)
        return {{QStringLiteral("passed"), false}};
    check(!ini.isEmpty() && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && !mapper->m_SaveSettingDirty
        && QKeyMapper::s_KeyMappingTabWidgetCurrentIndex == target && mapper->m_HideDisabled == hidden,
        "normal startup has the intended clean idle source and visibility policy");
    const auto old = QKeyMapper::KeyMappingDataList->first();
    check(old.Disabled == initialDisabled && old.SendMappingKeyMethod == 3
        && old.Original_Key == (common ? QStringLiteral("F13") : QStringLiteral("A")),
        "the dedicated source has the expected disabled flag and unused IbInput method");
    auto expectedSources = before.value(QStringLiteral("sources")).toArray();
    auto source = expectedSources.at(target).toObject();
    auto rows = source.value(QStringLiteral("rows")).toArray();
    auto row = rows.first().toObject(), fields = row.value(QStringLiteral("fields")).toObject();
    fields.insert(QString::fromLatin1(KEYMAPDATA_DISABLED), !initialDisabled);
    row.insert(QStringLiteral("fields"), fields); rows[0] = row;
    source.insert(QStringLiteral("rows"), rows); expectedSources[target] = source;
    auto *table = mapper->m_KeyMappingDataTable;
    if (!table || table->isRowHidden(0)) return {{QStringLiteral("passed"), false}};
    click(table->viewport(), table->visualRect(table->model()->index(0, ORIGINAL_KEY_COLUMN)).center(), true);
    auto *dialog = mapper->m_ItemSetupDialog;
    auto *box = dialog->findChild<QCheckBox *>(QStringLiteral("disabledCheckBox"));
    const auto close = qScopeGuard([&] { if (dialog->isVisible()) escape(dialog); });
    if (!dialog->isVisible() || !box) return {{QStringLiteral("passed"), false}};
    check(box->isChecked() == initialDisabled && mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty(),
        "real table double click opens the source without changing data or dirty");
    QStyleOptionButton option;
    option.initFrom(box); option.text = box->text();
    const QPoint indicator = box->style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, box).center();
    click(box, indicator);
    const auto afterItem = mapper->collectAutomationSourceSnapshot(error);
    check(error.isEmpty() && afterItem.value(QStringLiteral("sources")).toArray() == expectedSources
        && mapper->m_SaveSettingDirty && box->isChecked() != initialDisabled,
        "the actual Item checkbox immediately changes only Disabled without pressing Update");
    check(table->item(0, DISABLED_COLUMN)->checkState() == (initialDisabled ? Qt::Unchecked : Qt::Checked)
        && table->isRowHidden(0) == hidden, "the Item action synchronizes the table checkbox and row visibility");
    if (hidden) {
        click(box, indicator);
        check(mapper->collectAutomationSourceSnapshot(error).value(QStringLiteral("sources")) == before.value(QStringLiteral("sources"))
            && error.isEmpty() && !table->isRowHidden(0), "the still-open Item can re-enable and redisplay its hidden row");
    }
    const auto beforeEscape = mapper->collectAutomationSourceSnapshot(error);
    escape(dialog);
    check(!dialog->isVisible() && mapper->collectAutomationSourceSnapshot(error) == beforeEscape && error.isEmpty(),
        "Escape preserves the checkbox's already accepted state");
    table = mapper->m_KeyMappingDataTable;
    const auto index = table->model()->index(0, DISABLED_COLUMN);
    QStyleOptionViewItem cell;
    cell.initFrom(table); cell.rect = table->visualRect(index); cell.features = QStyleOptionViewItem::HasCheckIndicator;
    cell.checkState = table->item(0, DISABLED_COLUMN)->checkState();
    const QRect hit = table->style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &cell, table);
    if (hit.isEmpty() || !cell.rect.contains(hit.center()) || table->isRowHidden(0)) return {{QStringLiteral("passed"), false}};
    click(table->viewport(), hit.center());
    const auto afterTable = mapper->collectAutomationSourceSnapshot(error);
    const auto finalSources = hidden ? expectedSources : before.value(QStringLiteral("sources")).toArray();
    check(error.isEmpty() && afterTable.value(QStringLiteral("sources")).toArray() == finalSources,
        "the real table checkbox changes only Disabled, retaining all other rows, fields and derived values");
    check(QKeyMapper::KeyMappingDataList->first().Disabled == (hidden || initialDisabled)
        && table->isRowHidden(0) == hidden, "the table action applies its actual flag and visibility result");
    check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && disk() == ini
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE,
        "accepted GUI toggles dirty memory without save, reload or mapping startup");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("before"), before}, {QStringLiteral("after_item"), afterItem}, {QStringLiteral("after_table"), afterTable},
        {QStringLiteral("target_source"), target}, {QStringLiteral("formal_mcp_update"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::mappingEditGui(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
    const bool common = variant == QStringLiteral("common");
    const bool clearUp = variant == QStringLiteral("normal_clear_up");
    if (!mapper || (!common && !clearUp && variant != QStringLiteral("normal") && variant != QStringLiteral("disabled")))
        return {{QStringLiteral("passed"), false}};
    const auto key = [](QObject *target, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString &text = QString()) {
        QKeyEvent press(QEvent::KeyPress, code, modifiers, text), release(QEvent::KeyRelease, code, modifiers, text);
        QCoreApplication::sendEvent(target, &press); QCoreApplication::sendEvent(target, &release);
    };
    const auto click = [](QWidget *target, const QPoint &point, bool twice = false) {
        const QPointF top = target->mapTo(target->window(), point), screen = target->mapToGlobal(point);
        for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease,
                               QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease}) {
            if (!twice && type == QEvent::MouseButtonDblClick) break;
            QMouseEvent event(type, point, top, screen, Qt::LeftButton,
                type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(target, &event);
        }
    };
    const auto edit = [&](QLineEdit *line, const QString &text) {
        click(line, line->rect().center());
        key(line, Qt::Key_A, Qt::ControlModifier);
        if (text.isEmpty()) key(line, Qt::Key_Backspace);
        else for (QChar ch : text) key(line, ch.toUpper().unicode(), Qt::ShiftModifier, QString(ch));
    };
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray ini = disk();
    const quint64 load = mapper->m_MappingLoadGeneration;
    const int target = common ? QKeyMapper::findCommonMappingTabIndex() : QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
    if (common) {
        auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
        if (!tabs || target < 0) return {{QStringLiteral("passed"), false}};
        click(tabs->tabBar(), tabs->tabBar()->tabRect(target).center());
    }
    check(!ini.isEmpty() && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && !mapper->m_SaveSettingDirty
        && QKeyMapper::s_KeyMappingTabWidgetCurrentIndex == target, "normal startup selects the intended clean idle source");
    QString error;
    const auto before = mapper->collectAutomationSourceSnapshot(error);
    if (!error.isEmpty() || before.isEmpty() || target < 0 || !QKeyMapper::KeyMappingDataList
        || QKeyMapper::KeyMappingDataList->size() != 2) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto sources = before.value(QStringLiteral("sources")).toArray();
    const auto oldRow = sources.at(target).toObject().value(QStringLiteral("rows")).toArray().first().toObject();
    const auto old = QKeyMapper::KeyMappingDataList->first();
    if (variant == QStringLiteral("normal")) {
        MAP_KEYDATA candidate = old;
        QKeyMapper::updateMappingKeyValues(candidate, QStringLiteral("C»D+C»C"), false);
        check(candidate.Mapping_Keys == QStringList{QStringLiteral("C"), QStringLiteral("D+C"), QStringLiteral("C")}
            && candidate.Pure_MappingKeys == QStringList{QStringLiteral("C"), QStringLiteral("D")}
            && candidate.MappingKeys_KeyUp == old.MappingKeys_KeyUp
            && candidate.Pure_MappingKeys_KeyUp == old.Pure_MappingKeys_KeyUp,
            "candidate press values split sequences and deduplicate pure keys without changing key-up values");
        const auto pressSegments = candidate.Mapping_Keys;
        const auto pressPure = candidate.Pure_MappingKeys;
        QKeyMapper::updateMappingKeyValues(candidate, QStringLiteral("F»G+F"), true);
        check(candidate.MappingKeys_KeyUp == QStringList{QStringLiteral("F"), QStringLiteral("G+F")}
            && candidate.Pure_MappingKeys_KeyUp == QStringList{QStringLiteral("F"), QStringLiteral("G")}
            && candidate.Mapping_Keys == pressSegments && candidate.Pure_MappingKeys == pressPure,
            "candidate key-up values do not overwrite the prepared press side");
        QKeyMapper::updateMappingKeyValues(candidate, old.Mapping_Keys.join(SEPARATOR_NEXTARROW), false);
        QKeyMapper::updateMappingKeyValues(candidate, old.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW), true);
        check(candidate == old && candidate.Pure_MappingKeys == old.Pure_MappingKeys
            && candidate.Pure_MappingKeys_KeyUp == old.Pure_MappingKeys_KeyUp
            && candidate.Pure_OriginalKeys == old.Pure_OriginalKeys && candidate.LockState == old.LockState,
            "candidate round trip preserves every other field, comment, original-key sample and lock state");
        QKeyMapper::updateKeyMappingDataListMappingKeys(-1, QStringLiteral("Z"));
        QKeyMapper::updateKeyMappingDataListKeyUpMappingKeys(QKeyMapper::KeyMappingDataList->size(), QStringLiteral("Z"));
        check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty() && !mapper->m_SaveSettingDirty,
            "candidate preparation and rejected global row indices leave all live sources and dirty unchanged");
    }
    check(old.Original_Key == (common ? QStringLiteral("F13") : QStringLiteral("A"))
        && old.Mapping_Keys == QStringList{QStringLiteral("B")}
        && old.Disabled == (variant == QStringLiteral("disabled")) && old.SendMappingKeyMethod == 3,
        "fixture has the expected key pair, disabled choice and IbInput method without starting it");
    auto *table = mapper->m_KeyMappingDataTable;
    if (!table || table->isRowHidden(0)) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    click(table->viewport(), table->visualRect(table->model()->index(0, ORIGINAL_KEY_COLUMN)).center(), true);
    auto *dialog = mapper->m_ItemSetupDialog;
    auto *original = dialog->findChild<QLineEdit *>(QStringLiteral("originalKeyLineEdit"));
    auto *mapping = dialog->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKeyLineEdit"));
    auto *up = dialog->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKey_KeyUpLineEdit"));
    auto *update = dialog->findChild<QPushButton *>(QStringLiteral("updateMappingInfoButton"));
    const auto close = qScopeGuard([&] { if (dialog->isVisible()) key(dialog, Qt::Key_Escape); });
    if (!dialog->isVisible() || !original || !mapping || !up || !update)
        return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    check(original->text() == old.Original_Key && mapping->text() == QStringLiteral("B")
        && mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty(),
        "real table double click opens the source row without modifying its complete snapshot");
    edit(original, QStringLiteral("NoSuchKey141"));
    click(update, update->rect().center());
    check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty() && !mapper->m_SaveSettingDirty,
        "invalid original-key draft is rejected without any model or dirty change");
    edit(original, QStringLiteral("E"));
    edit(mapping, QStringLiteral("C"));
    if (clearUp) {
        edit(up, QString());
        check(up->isEnabled() && up->text().isEmpty(), "the selected send timing permits an actually empty key-up draft");
    }
    check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty(),
        "real text input remains a draft until the original Update button");
    click(update, update->rect().center());
    const auto after = mapper->collectAutomationSourceSnapshot(error);
    const auto updatedSources = after.value(QStringLiteral("sources")).toArray();
    if (!error.isEmpty() || updatedSources.size() != sources.size())
        return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto updatedRows = updatedSources.at(target).toObject().value(QStringLiteral("rows")).toArray();
    if (updatedRows.size() != 2) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto &row = QKeyMapper::KeyMappingDataList->first();
    const QStringList expectedUp = clearUp ? QStringList{QStringLiteral("C")} : old.MappingKeys_KeyUp;
    check(row.Original_Key == QStringLiteral("E") && row.Mapping_Keys == QStringList{QStringLiteral("C")}
        && row.Pure_MappingKeys == QStringList{QStringLiteral("C")}
        && row.MappingKeys_KeyUp == expectedUp && row.Pure_MappingKeys_KeyUp == expectedUp,
        "Update commits key values and derived mapping lists, retaining key-up unless explicitly cleared");
    auto preserved = updatedRows.first().toObject();
    auto fields = preserved.value(QStringLiteral("fields")).toObject();
    const auto originalFields = oldRow.value(QStringLiteral("fields")).toObject();
    for (const auto *name : {KEYMAPDATA_ORIGINALKEYS, KEYMAPDATA_MAPPINGKEYS, KEYMAPDATA_MAPPINGKEYS_KEYUP,
                            KEYMAPDATA_MAPPINGKEYS_COMMENTS, KEYMAPDATA_MAPPINGKEYS_KEYUP_COMMENTS}) {
        fields.insert(QString::fromLatin1(name), originalFields.value(QString::fromLatin1(name)));
    }
    preserved.insert(QStringLiteral("fields"), fields);
    preserved.insert(QStringLiteral("derived"), oldRow.value(QStringLiteral("derived")));
    bool others = preserved == oldRow && updatedRows.at(1) == sources.at(target).toObject().value(QStringLiteral("rows")).toArray().at(1);
    for (int index = 0; index < sources.size() && others; ++index)
        if (index != target) others = sources.at(index) == updatedSources.at(index);
    check(others, "every unrelated field, lock sample, other row and other source is preserved");
    check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && disk() == ini,
        "successful GUI update only dirties memory and does not save or reload");
    edit(mapping, QStringLiteral("NoSuchKey141"));
    click(update, update->rect().center());
    check(mapper->collectAutomationSourceSnapshot(error) == after && error.isEmpty(),
        "invalid mapping draft cannot partially overwrite the accepted row");
    key(dialog, Qt::Key_Escape);
    check(!dialog->isVisible() && mapper->collectAutomationSourceSnapshot(error) == after && error.isEmpty()
        && disk() == ini, "Escape discards only the invalid draft, preserving the accepted in-memory row and disk");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("before"), before}, {QStringLiteral("after"), after}, {QStringLiteral("target_source"), target},
        {QStringLiteral("formal_mcp_update"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::mappingRemovalGui(QKeyMapper *mapper)
{
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
    const bool common = variant.startsWith(QStringLiteral("common_"));
    const bool all = variant != QStringLiteral("common_first");
    if (!mapper || (variant != QStringLiteral("normal_last") && variant != QStringLiteral("common_first")
        && variant != QStringLiteral("common_all"))) return {{QStringLiteral("passed"), false}};
    const auto key = [](QObject *target, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        QKeyEvent press(QEvent::KeyPress, code, modifiers), release(QEvent::KeyRelease, code, modifiers);
        QCoreApplication::sendEvent(target, &press); QCoreApplication::sendEvent(target, &release);
    };
    const auto click = [](QWidget *target, const QPoint &point) {
        const QPointF top = target->mapTo(target->window(), point), screen = target->mapToGlobal(point);
        QMouseEvent press(QEvent::MouseButtonPress, point, top, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, point, top, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(target, &press); QCoreApplication::sendEvent(target, &release);
    };
    const auto disk = [] { QFile file(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray ini = disk();
    const quint64 load = mapper->m_MappingLoadGeneration;
    const int target = common ? QKeyMapper::findCommonMappingTabIndex() : QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
    if (common) {
        auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
        if (!tabs || target < 0) return {{QStringLiteral("passed"), false}};
        click(tabs->tabBar(), tabs->tabBar()->tabRect(target).center());
    }
    check(!ini.isEmpty() && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
        && QKeyMapper::s_KeyMappingTabWidgetCurrentIndex == target, "normal startup and actual Qt tab click select the intended idle source");
    QString error;
    const auto before = mapper->collectAutomationSourceSnapshot(error);
    if (!error.isEmpty() || before.isEmpty() || target < 0) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto sources = before.value(QStringLiteral("sources")).toArray();
    if (target >= sources.size()) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    auto expectedRows = sources.at(target).toObject().value(QStringLiteral("rows")).toArray();
    check(expectedRows.size() == (common ? 2 : 1), "synthetic normal and common row counts match the fixed fixture");
    auto *table = mapper->m_KeyMappingDataTable;
    if (!table || expectedRows.isEmpty()) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    click(table->viewport(), table->visualRect(table->model()->index(0, 0)).center());
    if (all) key(table, Qt::Key_A, Qt::ControlModifier);
    check(table->currentRow() == 0 && !table->selectedItems().isEmpty(), "real Qt table events select the deletion target");
    key(table, Qt::Key_Delete);
    if (all) expectedRows = QJsonArray(); else expectedRows.removeAt(0);
    const auto after = mapper->collectAutomationSourceSnapshot(error);
    const auto afterSources = after.value(QStringLiteral("sources")).toArray();
    check(error.isEmpty() && afterSources.size() == sources.size()
        && afterSources.at(target).toObject().value(QStringLiteral("rows")).toArray() == expectedRows,
        "original GUI Delete removes the intended full source row and retains every remaining field and derived sample");
    bool others = afterSources.size() == sources.size();
    for (int i = 0; i < sources.size() && others; ++i) if (i != target) others = afterSources.at(i) == sources.at(i);
    check(others, "all non-target source tables remain byte-equivalent JSON snapshots");
    check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && disk() == ini,
        "GUI deletion is dirty in memory without a load or INI write");
    check(table->rowCount() == expectedRows.size() && (expectedRows.isEmpty()
        ? table->selectedItems().isEmpty() : table->currentRow() == 0), "GUI refresh keeps an empty selection or the nearest remaining row");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("before"), before}, {QStringLiteral("after"), after}, {QStringLiteral("target_source"), target},
        {QStringLiteral("current_row"), table->currentRow()}, {QStringLiteral("current_column"), table->currentColumn()},
        {QStringLiteral("load_generation"), QString::number(load)}, {QStringLiteral("formal_mcp_delete"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::mappingRemovalShared(QKeyMapper *mapper)
{
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!mapper) return {{QStringLiteral("passed"), false}};
    const auto disk = [] { QFile file(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray ini = disk();
    QString error;
    const auto before = mapper->collectAutomationSourceSnapshot(error);
    const int common = QKeyMapper::findCommonMappingTabIndex();
    const int current = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
    if (!error.isEmpty() || before.isEmpty() || common < 0 || current < 0 || common == current
        || QKeyMapper::s_KeyMappingTabInfoList.at(common).KeyMappingData->size() != 2)
        return {{QStringLiteral("passed"), false}};
    const bool dirty = mapper->m_SaveSettingDirty;
    const quint64 load = mapper->m_MappingLoadGeneration;
    const int row = mapper->m_KeyMappingDataTable->currentRow();
    const int column = mapper->m_KeyMappingDataTable->currentColumn();
    bool threadRejected = false;
    auto *probe = QThread::create([&] { threadRejected = !mapper->removeMappingRows(common, {0}, 0); });
    probe->start();
    probe->wait();
    delete probe;
    check(threadRejected, "off-GUI-thread call is rejected before model access");
    check(!mapper->removeMappingRows(-1, {0}, 0), "negative source is rejected");
    check(!mapper->removeMappingRows(QKeyMapper::s_KeyMappingTabInfoList.size(), {0}, 0), "past-end source is rejected");
    check(!mapper->removeMappingRows(common, {}, 0), "empty row list is rejected");
    check(!mapper->removeMappingRows(common, {-1}, 0), "negative row is rejected");
    check(!mapper->removeMappingRows(common, {2}, 0), "past-end row is rejected");
    check(!mapper->removeMappingRows(common, {0, 2}, 0), "all rows are checked before any mutation");
    auto *commonData = QKeyMapper::s_KeyMappingTabInfoList[common].KeyMappingData;
    QKeyMapper::s_KeyMappingTabInfoList[common].KeyMappingData = Q_NULLPTR;
    const bool nullRejected = !mapper->removeMappingRows(common, {0}, 0);
    QKeyMapper::s_KeyMappingTabInfoList[common].KeyMappingData = commonData;
    check(nullRejected, "missing source data is rejected without refresh");
    check(mapper->collectAutomationSourceSnapshot(error) == before && error.isEmpty()
        && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load && disk() == ini
        && mapper->m_KeyMappingDataTable->currentRow() == row && mapper->m_KeyMappingDataTable->currentColumn() == column,
        "all rejected calls preserve the full source, dirty, load, disk and current cell");
    check(mapper->removeMappingRows(common, {1, 0, 1}, 0), "descending duplicate row list removes each intended row once");
    const auto after = mapper->collectAutomationSourceSnapshot(error);
    const auto sources = before.value(QStringLiteral("sources")).toArray();
    const auto afterSources = after.value(QStringLiteral("sources")).toArray();
    bool others = sources.size() == afterSources.size();
    for (int i = 0; i < sources.size() && others; ++i) if (i != common) others = sources.at(i) == afterSources.at(i);
    check(error.isEmpty() && others && afterSources.at(common).toObject().value(QStringLiteral("rows")).toArray().isEmpty(),
        "only the target common source changes and all other full rows remain intact");
    check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && disk() == ini
        && mapper->m_KeyMappingDataTable->currentRow() == 0 && QKeyMapper::KeyMappingDataList->size() == 1,
        "shared deletion keeps current normal GUI, marks dirty and never loads or writes the INI");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("before"), before}, {QStringLiteral("after"), after}, {QStringLiteral("formal_mcp_delete"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::commonSave(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_COMMON_VARIANT");
    const bool detached = variant == QStringLiteral("detached");
    const bool empty = variant == QStringLiteral("empty");
    if ((!detached && !empty && variant != QStringLiteral("attached")) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    const QString target = QStringLiteral("Map76Common");
    check(!before.isEmpty() && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
        && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED
        && mapper->m_LoadedMappingSettingGroup == (cold ? target : QStringLiteral("Common76Seed")),
        "common fixture is independently loaded by normal startup while idle");
    const auto key = [](QObject *object, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString &text = QString()) {
        QKeyEvent press(QEvent::KeyPress, code, modifiers, text);
        QKeyEvent release(QEvent::KeyRelease, code, modifiers, text);
        QCoreApplication::sendEvent(object, &press); QCoreApplication::sendEvent(object, &release);
    };
    QVariantList encoded;
    if (!cold) {
        int common = QKeyMapper::findCommonMappingTabIndex();
        if (common < 0) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
        const auto *source = QKeyMapper::s_KeyMappingTabInfoList.at(common).KeyMappingData;
        check(source && source->size() == 2 && source->first().Original_Key == QStringLiteral("F13")
            && source->last().Original_Key == QStringLiteral("F14") && mapper->m_CommonMappingData.size() == 1
            && mapper->m_CommonMappingData.first().Original_Key == QStringLiteral("F20"),
            "attached two-row source and deliberately stale standalone backup remain distinct before Save");
        if (detached) {
            auto *entry = mapper->findChild<QPushButton *>(QStringLiteral("mappingAdvancedSettingButton"));
            auto *enabled = mapper->m_MappingAdvancedDialog->findChild<QCheckBox *>(QStringLiteral("enableCommonMappingTableCheckBox"));
            if (!entry || !enabled || !enabled->isChecked()) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
            clickMappingButton(entry);
            check(mapper->m_MappingAdvancedDialog->isVisible(), "real mapping-advanced entry displays the common feature control");
            clickMappingButton(enabled);
            key(mapper->m_MappingAdvancedDialog, Qt::Key_Escape);
            check(!enabled->isChecked() && QKeyMapper::findCommonMappingTabIndex() < 0 && mapper->m_CommonMappingData.size() == 2,
                "GUI checkbox detaches the common source and retains its full backup");
        } else if (empty) {
            auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
            if (!tabs) return {{QStringLiteral("passed"), false}};
            auto *bar = tabs->tabBar();
            const QPoint local = bar->tabRect(tabs->indexOf(QKeyMapper::s_KeyMappingTabInfoList.at(common).KeyMappingDataTable)).center();
            QMouseEvent press(QEvent::MouseButtonPress, local, bar->mapTo(bar->window(), local), bar->mapToGlobal(local), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, local, bar->mapTo(bar->window(), local), bar->mapToGlobal(local), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &press); QCoreApplication::sendEvent(bar, &release);
            check(QKeyMapper::s_KeyMappingTabWidgetCurrentIndex == common && QKeyMapper::KeyMappingDataList->size() == 2,
                "Qt tab click selects the actual common source");
            key(mapper->m_KeyMappingDataTable, Qt::Key_A, Qt::ControlModifier);
            key(mapper->m_KeyMappingDataTable, Qt::Key_Delete);
            check(QKeyMapper::KeyMappingDataList->isEmpty(), "ordinary table selection and Delete remove all common rows");
        }
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !save || !save->isEnabled()) return {{QStringLiteral("passed"), false}};
        name->setFocus();
        key(name, Qt::Key_A, Qt::ControlModifier);
        for (const QChar character : target) key(name, 0, Qt::NoModifier, QString(character));
        common = QKeyMapper::findCommonMappingTabIndex();
        const auto data = common >= 0 ? *QKeyMapper::s_KeyMappingTabInfoList.at(common).KeyMappingData : mapper->m_CommonMappingData;
        const QByteArray beforeCollection = disk();
        const bool dirty = mapper->m_SaveSettingDirty;
        const quint64 load = mapper->m_MappingLoadGeneration, sourceEpoch = mapper->m_AutomationSourceEpoch;
        const auto backup = mapper->m_CommonMappingData;
        encoded = mapper->serializeCommonMappingData(data);
        const auto repeated = mapper->serializeCommonMappingData(data);
        bool typed = encoded == repeated && encoded.size() == data.size();
        for (int i = 0; i < encoded.size(); ++i) {
            const auto fields = encoded.at(i).toMap(), repeatedFields = repeated.at(i).toMap();
            typed = typed && fields.size() == 74;
            for (auto it = fields.cbegin(); it != fields.cend(); ++it) typed = typed && it.value().userType() == repeatedFields.value(it.key()).userType();
        }
        check(typed, "common serialization retains all 74 typed fields and repeated row order");
        check(disk() == beforeCollection && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
            && mapper->m_AutomationSourceEpoch == sourceEpoch && mapper->m_CommonMappingData == backup,
            "pure common serialization leaves disk, dirty, generations and the pre-sync backup unchanged");
        clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    }
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    const auto stored = ini.value(target + QLatin1Char('/') + COMMONMAPPINGDATA).toList();
    check(ini.status() == QSettings::NoError && ini.contains(target + QLatin1Char('/') + COMMONMAPPINGDATA)
        && stored.size() == (empty ? 0 : 2) && mapper->m_CommonMappingData.size() == stored.size(),
        "standalone backup is always written, including an empty list that clears stale data");
    check(mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty
        && ini.value(SETTINGSELECT).toString() == target && (QKeyMapper::findCommonMappingTabIndex() < 0) == detached,
        "saved or cold-loaded profile retains the intended common attachment");
    if (!cold) check(stored == encoded, "ordinary GUI Save writes the exact full common payload, including empty lists");
    if (!empty && stored.size() == 2) {
        const auto first = stored.first().toMap(), second = stored.last().toMap();
        const auto &loaded = mapper->m_CommonMappingData.first();
        check(first.value(KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("F13")
            && second.value(KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("F14")
            && first.value(KEYMAPDATA_MAPPINGKEYS).toStringList() == QStringList{QStringLiteral("C"), QStringLiteral("D")}
            && first.value(KEYMAPDATA_MAPPINGKEYS_KEYUP).toStringList() == QStringList{QStringLiteral("E"), QStringLiteral("F")},
            "row and down/up sequence order survives common serialization and reload");
        check(loaded.MappingKeys_Comments == QStringList{QStringLiteral("中文😀\npress"), QString()}
            && loaded.MappingKeys_KeyUp_Comments == QStringList{QStringLiteral("release\\0"), QStringLiteral("日本語")}
            && first.value(KEYMAPDATA_MAPPINGKEYS_COMMENTS).toStringList() == loaded.MappingKeys_Comments
            && first.value(KEYMAPDATA_MAPPINGKEYS_KEYUP_COMMENTS).toStringList() == loaded.MappingKeys_KeyUp_Comments,
            "optional sequence comments retain Unicode, empty positions and escaped text");
        check(loaded.Note == QStringLiteral("Common note") && loaded.Category == QStringLiteral("分类")
            && loaded.FloatingButton_SyncGroupId == 17 && loaded.FloatingButton_Width == 93
            && loaded.Crosshair_CenterColor == QColor(QStringLiteral("#123456")) && loaded.Crosshair_X_Offset == -7,
            "independently seeded notes, category, sync group and typed styles survive");
    }
    if (cold) check(disk() == before, "independent common cold read does not rewrite the INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete common save INI matches the independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::notificationSave(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_NOTIFICATION_VARIANT");
    const bool enabled = variant == QStringLiteral("enabled"), loaded = variant == QStringLiteral("loaded"), overwrite = variant == QStringLiteral("target");
    if ((!enabled && !loaded && !overwrite && variant != QStringLiteral("absent")) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath() || !mapper->m_CustomNotificationSetupDialog) return {{QStringLiteral("passed"), false}};
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    const QString target = QStringLiteral("Map77Notify"), prefix = target + QLatin1Char('/');
    const QList<const char *> styleKeys{CUSTOM_NOTIFICATION_FONTCOLOR, CUSTOM_NOTIFICATION_BACKGROUNDCOLOR, CUSTOM_NOTIFICATION_FONTFAMILY,
        CUSTOM_NOTIFICATION_FONTSIZE, CUSTOM_NOTIFICATION_FONTWEIGHT, CUSTOM_NOTIFICATION_FONTITALIC, CUSTOM_NOTIFICATION_DISPLAYDURATION,
        CUSTOM_NOTIFICATION_FADEINDURATION, CUSTOM_NOTIFICATION_FADEOUTDURATION, CUSTOM_NOTIFICATION_BORDERRADIUS,
        CUSTOM_NOTIFICATION_PADDING, CUSTOM_NOTIFICATION_OPACITY, CUSTOM_NOTIFICATION_X_OFFSET, CUSTOM_NOTIFICATION_Y_OFFSET};
    check(!before.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold ? target : QStringLiteral("Notify77Seed"))
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "notification fixture is independently loaded by ordinary startup while idle");
    check(mapper->m_MappingAdvancedDialog->getCustomNotificationEnabled() == enabled
        && mapper->m_CustomNotificationStyleInitialized == (cold ? variant != QStringLiteral("absent") : loaded),
        "initialization and enabled state follow the independent current profile");
    OrderedMap<QString, QVariant> styleValues;
    const auto settings = mapper->m_CustomNotificationSetupDialog->getNotificationSettings();
    if (loaded) check(settings.fontColor == QColor(QStringLiteral("#123456")) && settings.backgroundColor == QColor(QStringLiteral("#80336699"))
        && settings.fontFamily == QStringLiteral("Arial") && settings.fontSize == 27 && settings.fontWeight == 2 && settings.fontItalic
        && settings.displayDuration == 1234 && settings.fadeInDuration == 111 && settings.fadeOutDuration == 222
        && settings.borderRadius == 13 && settings.padding == 9 && qFuzzyCompare(settings.opacity, 0.63)
        && settings.xOffset == -17 && settings.yOffset == 23,
        "all fourteen nondefault notification style fields restore from the independent INI");
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    if (!cold) {
        check(mapper->hasStoredCustomNotificationStyle(ini, prefix) == overwrite,
            "target stored-style dependency is distinct from the current profile initialization");
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !save || !save->isEnabled()) return {{QStringLiteral("passed"), false}};
        name->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
        QCoreApplication::sendEvent(name, &select); QCoreApplication::sendEvent(name, &selected);
        for (const QChar character : target) {
            QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
            QCoreApplication::sendEvent(name, &press); QCoreApplication::sendEvent(name, &release);
        }
        const bool dirty = mapper->m_SaveSettingDirty, initialized = mapper->m_CustomNotificationStyleInitialized;
        const quint64 load = mapper->m_MappingLoadGeneration, source = mapper->m_AutomationSourceEpoch;
        styleValues = mapper->collectCustomNotificationStyleSaveValues(ini, prefix);
        const auto repeated = mapper->collectCustomNotificationStyleSaveValues(ini, prefix);
        bool same = styleValues.keys() == repeated.keys();
        for (auto it = styleValues.begin(); it != styleValues.end(); ++it) {
            same = same && it.value() == repeated.value(it.key()) && it.value().userType() == repeated.value(it.key()).userType();
        }
        check(same && styleValues.size() == (variant == QStringLiteral("absent") ? 0 : 14),
            "notification collection preserves conditional ordered keys and all Qt value types");
        check(disk() == before && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
            && mapper->m_AutomationSourceEpoch == source && mapper->m_CustomNotificationStyleInitialized == initialized
            && mapper->m_MappingAdvancedDialog->getCustomNotificationEnabled() == enabled,
            "notification collection changes no disk, dirty, generations, initialization or enabled state");
        int replies = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            if (box->objectName() == QLatin1String("settingRenameSaveConfirmBox")) {
                if (auto *saveAs = box->findChild<QPushButton *>(QStringLiteral("saveAsNewButton"))) {
                    answer.stop(); clickMappingButton(saveAs);
                }
                return;
            }
            if (box->button(QMessageBox::Yes)) { answer.stop(); ++replies; clickMappingButton(box->button(QMessageBox::Yes)); }
        });
        answer.start(10);
        clickMappingButton(save);
        answer.stop();
        check(replies == (overwrite ? 1 : 0), "only the existing target uses the actual overwrite confirmation");
    }
    ini.sync();
    int count = 0;
    for (const auto *key : styleKeys) count += ini.contains(prefix + key) ? 1 : 0;
    check(count == (variant == QStringLiteral("absent") ? 0 : 14),
        "style omission and all-fourteen-field writing retain the original conditional scope");
    if (!cold) {
        bool persisted = true;
        for (auto it = styleValues.begin(); it != styleValues.end(); ++it) persisted = persisted && ini.value(prefix + it.key()) == it.value();
        check(persisted, "GUI Save writes every collected notification style value");
    }
    check(ini.status() == QSettings::NoError && mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty
        && ini.value(SETTINGSELECT).toString() == target && ini.value(prefix + CUSTOM_NOTIFICATION_ENABLED).toBool() == enabled
        && ini.value(prefix + CUSTOM_NOTIFICATION_POSITION).toInt() == 2,
        "GUI Save or cold load completes the exact target, enabled flag and notification position");
    if (count == 14) check(ini.value(prefix + CUSTOM_NOTIFICATION_FONTFAMILY).toString() == settings.fontFamily
        && ini.value(prefix + CUSTOM_NOTIFICATION_FONTSIZE).toInt() == settings.fontSize
        && ini.value(prefix + CUSTOM_NOTIFICATION_BACKGROUNDCOLOR).toString() == settings.backgroundColor.name(QColor::HexArgb)
        && qFuzzyCompare(ini.value(prefix + CUSTOM_NOTIFICATION_OPACITY).toDouble(), settings.opacity),
        "stored style uses the current effective values, not an overwritten target's stale style");
    if (cold) check(disk() == before, "independent notification cold read does not rewrite the INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete notification INI matches the independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::profileOptionSave(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_OPTIONS_VARIANT");
    const bool rich = variant == QStringLiteral("rich");
    if ((!rich && variant != QStringLiteral("default")) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath() || !mapper->m_VButtonPanel) return {{QStringLiteral("passed"), false}};
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    const QString target = QStringLiteral("Map78Profile"), prefix = target + QLatin1Char('/');
    auto *panel = mapper->m_VButtonPanel;
    const auto initialOffsets = panel->panelOffsets();
    const auto initialSettings = mapper->m_VButtonPanelSettings;
    OrderedMap<QString, QVariant> optionValues, inputValues, panelValues;
    auto *automatic = mapper->findChild<QCheckBox *>(QStringLiteral("autoStartMappingCheckBox"));
    check(!before.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold ? target : QStringLiteral("Profile78Seed"))
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED
        && automatic && automatic->checkState() == Qt::Unchecked && !mapper->getEnableSystemFilterKeyChecked()
        && !mapper->getDisableFilterKeyClickSoundOnEnableChecked(),
        "owned option fixture is loaded normally with mapping and system FilterKeys disabled");
    if (rich) check(initialSettings.columns == 4 && initialSettings.maxRows == 3 && initialSettings.btnWidth == 91 && initialSettings.btnHeight == 37
        && qFuzzyCompare(initialSettings.opacity, 0.72) && !initialSettings.alwaysOnTop && !initialSettings.defaultShow
        && initialSettings.margin == 9 && initialSettings.radius == 11 && initialSettings.dragEnabled && initialSettings.referencePoint == 0
        && initialSettings.bgColor == QColor(QStringLiteral("#80334455")) && initialSettings.btnColor == QColor(QStringLiteral("#aa223344"))
        && initialSettings.pressedColor == QColor(QStringLiteral("#bb334455")) && initialSettings.lockedColor == QColor(QStringLiteral("#cc445566"))
        && initialSettings.textColor == QColor(QStringLiteral("#dd556677")) && initialSettings.btnFontSize == 12
        && initialSettings.btnFontWeight == 2 && initialSettings.btnFontFamily == QStringLiteral("Arial"),
        "independent nondefault panel layout, colors, font and behavior restore");
    int buttonSignals = 0;
    const auto connection = QObject::connect(panel, &QVButtonPanel::triggerVButtonKey_Signal, panel, [&](const QString &, bool) { ++buttonSignals; });
    const auto disconnect = qScopeGuard([connection] { QObject::disconnect(connection); });
    QPoint savedOffsets = initialOffsets;
    if (!cold) {
        if (rich) {
            // Display preparation uses the existing filtered entry; Save remains the independent GUI path.
            mapper->onShowVButtonPanelRequested(true);
            check(panel->isVisible() && panel->buttonCount() == 1 && QKeyMapper::s_CurrentMappingHWND == nullptr,
                "existing filtered show entry displays only the owned VButton panel without mapping");
            const QPoint local(1, 1), global = panel->mapToGlobal(local), delta(37, 29);
            QMouseEvent press(QEvent::MouseButtonPress, local, local, global, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
            QMouseEvent move(QEvent::MouseMove, local + delta, local + delta, global + delta, Qt::NoButton, Qt::LeftButton, Qt::ControlModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, local + delta, local + delta, global + delta, Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
            QCoreApplication::sendEvent(panel, &press); QCoreApplication::sendEvent(panel, &move); QCoreApplication::sendEvent(panel, &release);
            savedOffsets = panel->panelOffsets();
            check(savedOffsets == initialOffsets + delta && mapper->m_VButtonPanelSettings.offsetX == initialSettings.offsetX
                && mapper->m_VButtonPanelSettings.offsetY == initialSettings.offsetY && QWidget::mouseGrabber() != panel && buttonSignals == 0,
                "Qt background Ctrl-drag changes live offsets without changing cached settings or dispatching virtual buttons");
        }
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !save || !save->isEnabled()) return {{QStringLiteral("passed"), false}};
        name->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
        QCoreApplication::sendEvent(name, &select); QCoreApplication::sendEvent(name, &selected);
        for (const QChar character : target) {
            QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
            QCoreApplication::sendEvent(name, &press); QCoreApplication::sendEvent(name, &release);
        }
        const bool dirty = mapper->m_SaveSettingDirty, visible = panel->isVisible();
        const quint64 load = mapper->m_MappingLoadGeneration, source = mapper->m_AutomationSourceEpoch;
        const auto same = [](const auto &values, const auto &repeated) {
            bool equal = values.keys() == repeated.keys();
            for (auto it = values.begin(); it != values.end(); ++it) {
                equal = equal && it.value() == repeated.value(it.key()) && it.value().userType() == repeated.value(it.key()).userType();
            }
            return equal;
        };
        optionValues = mapper->collectProfileMappingOptionSaveValues();
        inputValues = mapper->collectProfileInputSaveValues();
        panelValues = mapper->collectVButtonPanelSaveValues();
        int inputCount = 4;
#ifdef VIGEM_CLIENT_SUPPORT
        inputCount = 6;
#endif
        check(optionValues.size() == 9 && inputValues.size() == inputCount && panelValues.size() == 21
            && same(optionValues, mapper->collectProfileMappingOptionSaveValues())
            && same(inputValues, mapper->collectProfileInputSaveValues()) && same(panelValues, mapper->collectVButtonPanelSaveValues()),
            "all option, feature-conditional input and panel values retain ordered Qt types and repeatability");
        if (rich) {
            const QScopedValueRollback<QVButtonPanel *> noPanel(mapper->m_VButtonPanel, nullptr);
            const auto fallback = mapper->collectVButtonPanelSaveValues();
            check(fallback.size() == 21 && fallback.value(VBTNPANEL_OFFSETX).toInt() == initialSettings.offsetX
                && fallback.value(VBTNPANEL_OFFSETY).toInt() == initialSettings.offsetY,
                "component-only missing-panel branch reads cached offsets without changing the real panel");
        }
        check(disk() == before && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
            && mapper->m_AutomationSourceEpoch == source && panel->isVisible() == visible && panel->panelOffsets() == savedOffsets
            && mapper->m_VButtonPanelSettings.offsetX == initialSettings.offsetX && mapper->m_VButtonPanelSettings.offsetY == initialSettings.offsetY
            && buttonSignals == 0, "pure collection changes no disk, dirty, generations, cached/live offsets, visibility or panel input");
        clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    }
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    check(ini.status() == QSettings::NoError && mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty
        && ini.value(SETTINGSELECT).toString() == target && buttonSignals == 0 && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE,
        "GUI Save or cold load completes the exact profile without starting mapping or dispatching panel keys");
    check(ini.value(prefix + VBTNPANEL_OFFSETX).toInt() == savedOffsets.x() && ini.value(prefix + VBTNPANEL_OFFSETY).toInt() == savedOffsets.y()
        && panel->panelOffsets() == savedOffsets, "actual panel offsets take priority and restore after save or cold load");
    check(ini.value(prefix + VBTNPANEL_COLUMNS).toInt() == initialSettings.columns
        && ini.value(prefix + VBTNPANEL_BGCOLOR).toString() == initialSettings.bgColor.name(QColor::HexArgb)
        && ini.value(prefix + VBTNPANEL_TEXTCOLOR).toString() == initialSettings.textColor.name(QColor::HexArgb)
        && ini.value(prefix + VBTNPANEL_BTNFONTFAMILY).toString() == initialSettings.btnFontFamily
        && qFuzzyCompare(ini.value(prefix + VBTNPANEL_OPACITY).toDouble(), initialSettings.opacity),
        "GUI writes effective panel style values with unchanged ARGB and scalar encodings");
    if (!cold) {
        bool persisted = true;
        for (const auto &values : {optionValues, inputValues, panelValues}) {
            for (auto it = values.begin(); it != values.end(); ++it) persisted = persisted && ini.value(prefix + it.key()) == it.value();
        }
        check(persisted, "ordinary GUI Save persists every collected option, input and panel value");
    }
    check(ini.value(prefix + AUTOSTARTMAPPING_CHECKED).toInt() == 0 && !ini.value(prefix + ENABLESYSTEMFILTERKEY_CHECKED).toBool()
        && !ini.value(prefix + DISABLEFILTERKEYCLICKSOUND_CHECKED).toBool() && ini.value(prefix + FILTER_KEYS).toBool() == !rich
        && ini.value(prefix + SENDTOSAMEWINDOWS_CHECKED).toBool() == rich
        && ini.value(prefix + ACCEPTVIRTUALGAMEPADINPUT_CHECKED).toBool() == rich
        && ini.value(prefix + PROCESSICON_AS_TRAYICON_CHECKED).toBool() == rich
        && ini.value(prefix + MAPPINGTABLE_COMMON_ENABLED).toBool() == rich,
        "profile switches preserve independent true/false expectations and disabled system FilterKeys");
    if (rich) check(ini.value(prefix + DATAPORT_NUMBER).toInt() == 5307
        && qFuzzyCompare(ini.value(prefix + GRIP_THRESHOLD_BRAKE).toDouble(), 1.23457)
        && qFuzzyCompare(ini.value(prefix + GRIP_THRESHOLD_ACCEL).toDouble(), 2.98765),
        "port and threshold values retain the original five-decimal normalization");
#ifdef VIGEM_CLIENT_SUPPORT
    check(ini.value(prefix + MOUSE2VJOY_LOCKCURSOR).toBool() == rich && ini.value(prefix + MOUSE2VJOY_DIRECTMODE).toBool() == rich,
        "enabled ViGEm build retains both per-profile mouse-to-stick flags without starting mapping");
#endif
    if (cold) check(disk() == before, "independent option/panel cold read does not rewrite the INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete option/panel INI matches the independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}, {QStringLiteral("panel_key_signals"), buttonSignals}};
}

QJsonObject QkmMappingAdditionTestAccess::saveResult(QKeyMapper *mapper, bool cold, bool guiOnly,
    const QkmAutomation::AutomationRequest *request)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    QJsonObject execution;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_RESULT_VARIANT");
    const QStringList variants{QStringLiteral("current"), QStringLiteral("new"), QStringLiteral("no"), QStringLiteral("invalid"),
        QStringLiteral("format"), QStringLiteral("write_current"), QStringLiteral("write_new"), QStringLiteral("reload"), QStringLiteral("backup"),
        QStringLiteral("global"), QStringLiteral("overwrite")};
    if (!variants.contains(variant) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const bool writeFailure = variant.startsWith(QStringLiteral("write_"));
    const bool reloaded = variant == QStringLiteral("current") || variant == QStringLiteral("new") || variant == QStringLiteral("backup")
        || variant == QStringLiteral("global") || variant == QStringLiteral("overwrite");
    const bool saved = reloaded || variant == QStringLiteral("reload");
    const QString source = variant == QStringLiteral("global") ? QString::fromLatin1(GROUPNAME_GLOBALSETTING) : QStringLiteral("Payload82Seed");
    const QString target = variant == QStringLiteral("current") || variant == QStringLiteral("write_current") ? source
        : variant == QStringLiteral("global") ? source
        : (variant == QStringLiteral("no") || variant == QStringLiteral("overwrite") ? QStringLiteral("Existing82") : QStringLiteral("A86Saved"));
    const QString path = QFileInfo(QString::fromLatin1(CONFIG_FILENAME)).absoluteFilePath();
    const auto disk = [&]() { QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const auto original = disk();
    const auto dirty = mapper->m_SaveSettingDirty;
    const auto load = mapper->m_MappingLoadGeneration;
    QVariantMap originalValues;
    {
        QSettings ini(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini);
        for (const auto &key : ini.allKeys()) originalValues.insert(key, ini.value(key));
    }
    check(!original.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold && saved ? target : source)
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE, "independent result fixture is loaded and idle");
    if (!cold) {
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !save) return {{QStringLiteral("passed"), false}};
        const QString requested = variant == QStringLiteral("invalid") ? QStringLiteral("bad[]") : target;
        const QString nameBefore = name->text();
        if (!request && variant != QStringLiteral("global")) {
            name->setFocus();
            QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
            QCoreApplication::sendEvent(name, &select); QCoreApplication::sendEvent(name, &selected);
            for (const QChar character : requested) {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                QCoreApplication::sendEvent(name, &press); QCoreApplication::sendEvent(name, &release);
            }
            check(name->text() == requested, "Qt input enters the independent save target");
        }
        if (variant == QStringLiteral("reload")) {
            if (!QKeyMapper::KeyMappingDataList || QKeyMapper::KeyMappingDataList->isEmpty()) return {{QStringLiteral("passed"), false}};
            // Component fault injection; ordinary GUI editors reject this source value.
            QKeyMapper::KeyMappingDataList->first().Original_Key = QStringLiteral("INVALID_RELOAD86");
        }
        const QString backup = QString::fromLatin1(CONFIG_LATEST_FILENAME);
        if (variant == QStringLiteral("backup") && !QDir().mkdir(backup)) return {{QStringLiteral("passed"), false}};
        const auto removeBackupDirectory = qScopeGuard([&]() { if (variant == QStringLiteral("backup")) QDir().rmdir(backup); });
        QByteArray beforeSave = original;
        if (variant == QStringLiteral("format")) {
            beforeSave = QByteArray("[Broken\nvalue=1\n");
            QSaveFile malformed(path);
            if (!malformed.open(QIODevice::WriteOnly) || malformed.write(beforeSave) != beforeSave.size() || !malformed.commit()) return {{QStringLiteral("passed"), false}};
        }
        HANDLE blocker = INVALID_HANDLE_VALUE;
        const auto releaseBlocker = qScopeGuard([&]() { if (blocker != INVALID_HANDLE_VALUE) CloseHandle(blocker); });
        if (writeFailure) {
            blocker = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (blocker == INVALID_HANDLE_VALUE) return {{QStringLiteral("passed"), false}};
        }
        int replies = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&]() {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            if (box->objectName() == QLatin1String("settingRenameSaveConfirmBox")) {
                if (auto *saveAs = box->findChild<QPushButton *>(QStringLiteral("saveAsNewButton"))) {
                    answer.stop(); clickMappingButton(saveAs);
                }
                return;
            }
            const auto choice = variant == QStringLiteral("overwrite") ? QMessageBox::Yes : QMessageBox::No;
            if (box->button(choice)) { answer.stop(); ++replies; clickMappingButton(box->button(choice)); }
        });
        answer.start(10);
        QKeyMapper::SettingSaveResult outcome;
        if (request) {
            const auto candidate = mapper->prepareAutomationSettingSave(*request, requested);
            check(candidate.ok() && candidate.save.target.settingName == target && name->text() == nameBefore,
                "real authorized request prepares an explicit target without editing the GUI name");
            if (!candidate.ok()) { answer.stop(); return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}}; }
            auto invalid = candidate.save;
            invalid.revision.clear();
            const auto refused = mapper->savePreparedSettingWithResult(invalid, true);
            check(refused.failure == QKeyMapper::SettingSaveResult::Failure::ConfigurationUnavailable
                && !refused.diskSaved && !refused.reloaded && disk() == beforeSave
                && mapper->m_MappingLoadGeneration == load && name->text() == nameBefore,
                "invalid prepared input is refused without disk, GUI-name or load changes");
            if (variant == QStringLiteral("current")) {
                invalid = candidate.save;
                invalid.configurationPath += QStringLiteral(".other");
                const auto wrongPath = mapper->savePreparedSettingWithResult(invalid, true);
                check(wrongPath.failure == QKeyMapper::SettingSaveResult::Failure::ConfigurationUnavailable
                    && disk() == beforeSave && mapper->m_MappingLoadGeneration == load,
                    "the persistence primitive cannot redirect a prepared payload to another file");
                const auto statusBefore = mapper->m_KeyMapStatus;
                mapper->m_KeyMapStatus = QKeyMapper::KEYMAP_STOPPING;
                const auto stopping = mapper->savePreparedSettingWithResult(candidate.save, true);
                mapper->m_KeyMapStatus = statusBefore;
                check(stopping.failure == QKeyMapper::SettingSaveResult::Failure::StateRejected
                    && disk() == beforeSave && mapper->m_MappingLoadGeneration == load,
                    "a component stopping-state sample rejects persistence without pretending to exercise actual cleanup");
                const QByteArray changed = beforeSave + QByteArray("\n; prepared92 external disk revision\n");
                const auto replaceDisk = [&](const QByteArray &bytes) {
                    QSaveFile file(path);
                    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
                };
                if (!replaceDisk(changed)) return {{QStringLiteral("passed"), false}};
                const auto staleDisk = mapper->savePreparedSettingWithResult(candidate.save, true);
                const bool rejectedDisk = staleDisk.failure == QKeyMapper::SettingSaveResult::Failure::ConfigurationUnavailable
                    && disk() == changed && mapper->m_MappingLoadGeneration == load;
                if (!replaceDisk(beforeSave)) return {{QStringLiteral("passed"), false}};
                check(rejectedDisk, "changed raw disk bytes reject the prepared payload before a real QSettings is constructed");
            }
            outcome = mapper->savePreparedSettingWithResult(candidate.save, true);
            if (!reloaded) check(name->text() == (saved ? QString() : nameBefore),
                "write failure preserves the prior GUI name and reload failure retains the shared clear behavior");
        }
        else if (guiOnly) clickMappingButton(save);
        else outcome = mapper->saveKeyMapSettingWithResult(true);
        using Failure = QKeyMapper::SettingSaveResult::Failure;
        const Failure expected = variant == QStringLiteral("no") ? Failure::OverwriteCancelled
            : (variant == QStringLiteral("invalid") ? Failure::InvalidTarget
            : (variant == QStringLiteral("format") ? Failure::ConfigurationUnavailable
            : (writeFailure ? Failure::WriteFailed : (variant == QStringLiteral("reload") ? Failure::ReloadFailed : Failure::None))));
        if (!guiOnly) {
            check(outcome.failure == expected && outcome.settingName == (variant == QStringLiteral("invalid") ? QString() : target),
                "structured save outcome retains the precise phase and accepted target");
            check(outcome.diskSaved == saved && outcome.reloaded == reloaded
                && outcome.backupAttempted == reloaded && outcome.backupSucceeded == (reloaded && variant != QStringLiteral("backup")),
                "disk sync, reload and backup results are independent and match actual outcomes");
            execution = {{QStringLiteral("failure"), int(outcome.failure)}, {QStringLiteral("setting_name"), outcome.settingName},
                {QStringLiteral("disk_saved"), outcome.diskSaved}, {QStringLiteral("reloaded"), outcome.reloaded},
                {QStringLiteral("backup_attempted"), outcome.backupAttempted}, {QStringLiteral("backup_succeeded"), outcome.backupSucceeded}};
        }
        answer.stop();
        check(replies == (variant == QStringLiteral("no") || variant == QStringLiteral("overwrite") ? 1 : 0),
            "real overwrite confirmation remains independent of the save result representation");
        if (!saved) check(disk() == beforeSave && mapper->m_MappingLoadGeneration == load && mapper->m_LoadedMappingSettingGroup == source,
            "refusal or write failure does not reload or change the original file");
        if (blocker != INVALID_HANDLE_VALUE) { CloseHandle(blocker); blocker = INVALID_HANDLE_VALUE; }
        if (writeFailure) {
            QSettings reader(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(reader); reader.sync();
            QVariantMap afterUnlock;
            for (const auto &key : reader.allKeys()) afterUnlock.insert(key, reader.value(key));
            check(reader.status() == QSettings::NoError && afterUnlock == originalValues, "unlock and a later reader do not commit a failed save from shared pending cache");
        }
        if (variant == QStringLiteral("format")) check(disk() == beforeSave, "malformed source bytes remain intact on refusal");
    }
    QSettings ini(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini); ini.sync();
    if (saved) {
        check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == target
            && ini.value(target + QLatin1Char('/') + KEYMAPDATA_ORIGINALKEYS).toString().startsWith(variant == QStringLiteral("reload")
                ? QStringLiteral("INVALID_RELOAD86") : QStringLiteral("A")), "disk contains the accepted target even when reload cannot accept its injected invalid data");
        check(mapper->m_MappingSourceLoadAccepted == reloaded && (reloaded ? !mapper->m_SaveSettingDirty : true), "reload acceptance and dirty clearing remain separate from disk save");
    }
    else if (variant != QStringLiteral("format")) check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == source,
        "refused saves preserve the original disk selection");
    if (reloaded && variant != QStringLiteral("backup") && !cold) {
        QFile latest(QString::fromLatin1(CONFIG_LATEST_FILENAME));
        check(latest.open(QIODevice::ReadOnly) && latest.readAll() == disk(), "successful reload still creates the exact latest backup");
    }
    if (cold) check(disk() == original, "independent result cold read does not rewrite the INI");
    Q_UNUSED(dirty);
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}, {QStringLiteral("shared_execution"), !cold && !guiOnly},
        {QStringLiteral("save_result"), execution}, {QStringLiteral("gui_baseline"), guiOnly},
        {QStringLiteral("prepared_execution"), request != nullptr}};
}

QJsonObject QkmMappingAdditionTestAccess::phase2SequenceHistoryPreview(QKeyMapper *mapper)
{
    QJsonObject evidence{{QStringLiteral("passed"), false}};
    if (!mapper || !mapper->m_MappingSequenceEdit || !mapper->m_ItemSetupDialog
        || !mapper->m_AutomationWindows || !mapper->m_McpControlDialog) {
        evidence.insert(QStringLiteral("reason"), QStringLiteral("missing_dialogs"));
        return evidence;
    }
    auto *seq = mapper->m_MappingSequenceEdit;
    auto *table = seq->findChild<QTableWidget *>(QStringLiteral("mappingSequenceEditTable"));
    auto *lineEdit = seq->findChild<QLineEdit *>(QStringLiteral("MappingSequenceEdit_MappingKeyLineEdit"));
    auto *combo = seq->findChild<QComboBox *>(QStringLiteral("MappingSequenceEdit_MappingKeyListComboBox"));
    auto *confirmBtn = seq->findChild<QPushButton *>(QStringLiteral("confirmButton"));
    auto *cancelBtn = seq->findChild<QPushButton *>(QStringLiteral("cancelButton"));
    auto *insertBtn = seq->findChild<QPushButton *>(QStringLiteral("insertMappingKeyButton"));
    auto *itemDlg = mapper->m_ItemSetupDialog;
    auto *itemLineEdit = itemDlg->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKeyLineEdit"));
    auto *itemSeqBtn = itemDlg->findChild<QPushButton *>(QStringLiteral("mappingKey_SequenceEditButton"));
    if (!table || !lineEdit || !combo || !confirmBtn || !cancelBtn || !insertBtn
        || !itemLineEdit || !itemSeqBtn || combo->count() < 3) {
        evidence.insert(QStringLiteral("reason"), QStringLiteral("missing_controls"));
        return evidence;
    }
    auto &server = mapper->m_McpControlDialog->server();
    const QString inst = server.instanceId().size() == 32 ? server.instanceId() : QString(32, QLatin1Char('1'));
    const QString pairId = QString(32, QLatin1Char('a'));
    const quint64 epoch = 1;
    const QString sourceRef = QString(64, QLatin1Char('b')) + QStringLiteral(":source:0");
    const QString seqRole = QStringLiteral("mapping_sequence_edit");
    const QString expectedNeutralTitle = QMappingSequenceEdit::tr("Mapping Sequence Edit");
    const bool dirtyBefore = mapper->hasUnsavedSettingChanges();
    const QString prevItemText = itemLineEdit->text();

    const auto querySeqRef = [&]() -> QString {
        const auto res = mapper->m_AutomationWindows->query(inst, pairId, epoch,
            {{QStringLiteral("entity"), QStringLiteral("windows")}, {QStringLiteral("window_role"), seqRole}});
        if (!res.ok()) return {};
        return res.page.value(QStringLiteral("items")).toArray().first().toObject().value(QStringLiteral("window_ref")).toString();
    };
    const auto resolveSeqRef = [&](const QString &ref) -> QWidget * {
        return mapper->m_AutomationWindows->resolve(seqRole, ref, inst, pairId, epoch);
    };

    // 1. Seed realistic historical edit state (sequence + comments + macro title + lineEdit + combo).
    const QString histTitle = QStringLiteral("Mapping Sequence Edit : Macro");
    const QString histSeq = QStringLiteral("A") + QString::fromUtf8(QKeyMapperConstants::SEPARATOR_NEXTARROW)
        + QStringLiteral("B") + QString::fromUtf8(QKeyMapperConstants::SEPARATOR_NEXTARROW) + QStringLiteral("C");
    const QStringList histComments{QStringLiteral("hist_step_1"), QStringLiteral("hist_step_2"), QStringLiteral("hist_step_3")};
    const auto matchesHistory = [&]() -> bool {
        const auto snap = seq->captureAutomationPreviewState();
        return seq->isHidden()
            && !seq->isVisible()
            && !seq->isAutomationPreviewActive()
            && snap.windowTitle == histTitle
            && seq->joinCurentMappingSequenceTable() == histSeq
            && snap.mappingCommentList == histComments
            && snap.editType == QKeyMapperConstants::MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT_DIRECT
            && snap.directMacroName == QStringLiteral("SecretUserMacro")
            && snap.mappingKeyLineText == QStringLiteral("L-Shift+Z")
            && snap.mappingKeyComboIndex == 2
            && table->rowCount() == 3
            && mapper->hasUnsavedSettingChanges() == dirtyBefore;
    };
    const auto openPreviewAs = [&](const QString &connId) -> QString {
        mapper->m_AutomationSavedSequenceEditState = seq->captureAutomationPreviewState();
        seq->applyAutomationCleanPreviewState();
        mapper->showMappingSequenceEdit();
        QCoreApplication::processEvents();
        const QByteArray fp = QkmAutomation::windowInputFingerprint(seq);
        mapper->m_AutomationWindows->rememberEditor(sourceRef, fp, seqRole, connId);
        return querySeqRef();
    };

    seq->setTitle(histTitle);
    seq->setMappingSequenceWithComments(histSeq, histComments);
    seq->setMappingSequenceEditType(QKeyMapperConstants::MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT_DIRECT);
    seq->setDirectMacroName(QStringLiteral("SecretUserMacro"));
    lineEdit->setText(QStringLiteral("L-Shift+Z"));
    combo->setCurrentIndex(2);
    seq->show();
    QCoreApplication::processEvents();

    // 1a. Existing live user editor: must block MCP AND stay untouched on sessionClosed / enabledChanged(false).
    const bool liveBlocked = mapper->hasOpenMappingEditor(nullptr);
    const bool histPopulated = table->rowCount() == 3 && seq->windowTitle() == histTitle;
    emit server.sessionClosed();
    emit server.enabledChanged(false);
    QCoreApplication::processEvents();
    const bool existingUserEditorUntouched = seq->isVisible()
        && table->rowCount() == 3
        && seq->joinCurentMappingSequenceTable() == histSeq
        && lineEdit->text() == QStringLiteral("L-Shift+Z")
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;

    seq->close();
    QCoreApplication::processEvents();
    // Re-seed direct macro name to also prove hidden pre-close fields survive save/restore intact.
    seq->setDirectMacroName(QStringLiteral("SecretUserMacro"));
    const bool leftoverPresent = matchesHistory();

    // 2. Direct Confirm close during neutral preview: auto-restores WITHOUT any manual restore call, old ref invalid.
    const QString refConfirm = openPreviewAs(QStringLiteral("conn-a"));
    const bool previewClean = seq->isVisible()
        && seq->isAutomationPreviewPristine()
        && seq->windowTitle() == expectedNeutralTitle
        && table->rowCount() == 0
        && seq->joinCurentMappingSequenceTable().isEmpty()
        && lineEdit->text().isEmpty()
        && combo->currentIndex() == 0
        && !refConfirm.isEmpty()
        && resolveSeqRef(refConfirm) == seq
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;
    const auto captured = QkmAutomation::captureOwnWindow(seq, QkmAutomation::MaxTransportWindowImageBytes);
    {
        QSignalBlocker blockItem(itemLineEdit);
        itemLineEdit->setText(QStringLiteral("SentinelUserDraftKey"));
    }
    confirmBtn->click();
    QCoreApplication::processEvents();
    const bool confirmAutoRestored = matchesHistory()
        && itemLineEdit->text() == QStringLiteral("SentinelUserDraftKey")
        && resolveSeqRef(refConfirm) == nullptr
        && !mapper->hasOpenMappingEditor(nullptr);
    {
        QSignalBlocker blockItem(itemLineEdit);
        itemLineEdit->setText(prevItemText);
    }

    // 3. Same-session reopen immediately after direct Confirm, then direct Cancel close: preserves original history!
    const QString refCancel = openPreviewAs(QStringLiteral("conn-a"));
    const bool reopenAfterConfirmClean = seq->isVisible()
        && seq->isAutomationPreviewPristine()
        && table->rowCount() == 0
        && seq->windowTitle() == expectedNeutralTitle
        && !refCancel.isEmpty()
        && refCancel != refConfirm;
    cancelBtn->click();
    QCoreApplication::processEvents();
    const bool cancelAutoRestored = matchesHistory()
        && resolveSeqRef(refCancel) == nullptr
        && !mapper->hasOpenMappingEditor(nullptr);

    // 4. Same-session reopen, then Escape key close (QDialog::reject -> hideEvent): auto-restores original history!
    const QString refEscape = openPreviewAs(QStringLiteral("conn-a"));
    const bool escapeRefValidBefore = !refEscape.isEmpty() && resolveSeqRef(refEscape) == seq;
    QKeyEvent escPress(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(seq, &escPress);
    QCoreApplication::processEvents();
    const bool escapeAutoRestored = escapeRefValidBefore
        && matchesHistory()
        && resolveSeqRef(refEscape) == nullptr
        && !mapper->hasOpenMappingEditor(nullptr);

    // 5. Visible preview + sessionClosed (disconnect): hides first, restores history, invalidates ref, unblocks new session, no cross-conn ownership!
    const QString refDisconnect = openPreviewAs(QStringLiteral("conn-a"));
    const bool disconnectRefValidBefore = !refDisconnect.isEmpty() && resolveSeqRef(refDisconnect) == seq;
    const bool connAOwnsNotB = mapper->m_AutomationWindows->ownsEditor(sourceRef, seqRole, QStringLiteral("conn-a"))
        && !mapper->m_AutomationWindows->ownsEditor(sourceRef, seqRole, QStringLiteral("conn-b"));
    emit server.sessionClosed();
    QCoreApplication::processEvents();
    const bool disconnectAutoCleaned = disconnectRefValidBefore
        && connAOwnsNotB
        && matchesHistory()
        && resolveSeqRef(refDisconnect) == nullptr
        && !mapper->m_AutomationWindows->hasOwnedEditor(seqRole)
        && !mapper->hasOpenMappingEditor(nullptr);

    // 6. Visible preview + enabledChanged(false) (MCP disable): hides first, restores history, invalidates ref, unblocks!
    const QString refDisable = openPreviewAs(QStringLiteral("conn-b"));
    const bool disableRefValidBefore = !refDisable.isEmpty() && resolveSeqRef(refDisable) == seq;
    emit server.enabledChanged(false);
    QCoreApplication::processEvents();
    const bool disableAutoCleaned = disableRefValidBefore
        && matchesHistory()
        && resolveSeqRef(refDisable) == nullptr
        && !mapper->m_AutomationWindows->hasOwnedEditor(seqRole)
        && !mapper->hasOpenMappingEditor(nullptr);

    // 7a. R1-03: User types into visible preview (table still empty) + sessionClosed ->
    //     visible draft preserved, new connection cannot take over, real Confirm click MUST NOT write back to ItemSetupDialog!
    {
        QSignalBlocker blockItem(itemLineEdit);
        itemLineEdit->setText(QStringLiteral("SentinelUserDraftKey"));
    }
    const QByteArray itemFpBeforeTextOnly = itemDlg->automationEditorFingerprint();
    const QString refUserEdited = openPreviewAs(QStringLiteral("conn-c"));
    lineEdit->setText(QStringLiteral("UserEditedPreviewKey"));
    QCoreApplication::processEvents();
    emit server.sessionClosed();
    QCoreApplication::processEvents();
    const bool editedDisconnectDraftKept = seq->isVisible()
        && !seq->isAutomationPreviewActive()
        && seq->isAutomationPreviewTargetless()
        && lineEdit->text() == QStringLiteral("UserEditedPreviewKey")
        && !refUserEdited.isEmpty()
        && !mapper->m_AutomationWindows->ownsEditor(sourceRef, seqRole, QStringLiteral("conn-d"))
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;
    confirmBtn->click();
    QCoreApplication::processEvents();
    const bool editedDisconnectConfirmNoWriteback = editedDisconnectDraftKept
        && seq->isHidden()
        && !seq->isAutomationPreviewTargetless()
        && itemLineEdit->text() == QStringLiteral("SentinelUserDraftKey")
        && !itemFpBeforeTextOnly.isEmpty()
        && itemDlg->automationEditorFingerprint() == itemFpBeforeTextOnly
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;

    // 7b. R1-03: User inserts sequence segment "A" + comment "LeakPreviewComment" into visible preview + enabledChanged(false) ->
    //     visible draft preserved, real Confirm click MUST NOT mutate ItemSetupDialog text, pending comments/segments, or fingerprint!
    const QByteArray itemFpBeforeSegment = itemDlg->automationEditorFingerprint();
    const QString refSegmentEdited = openPreviewAs(QStringLiteral("conn-d"));
    lineEdit->setText(QStringLiteral("A"));
    insertBtn->click();
    QCoreApplication::processEvents();
    if (table->rowCount() >= 1 && table->item(0, QKeyMapperConstants::MAPPINGSEQUENCEEDIT_COMMENT_COLUMN)) {
        table->item(0, QKeyMapperConstants::MAPPINGSEQUENCEEDIT_COMMENT_COLUMN)->setText(QStringLiteral("LeakPreviewComment"));
        QCoreApplication::processEvents();
    }
    const bool segmentSeeded = table->rowCount() == 1
        && seq->joinCurentMappingSequenceTable() == QStringLiteral("A")
        && seq->captureAutomationPreviewState().mappingCommentList == QStringList{QStringLiteral("LeakPreviewComment")};
    emit server.enabledChanged(false);
    QCoreApplication::processEvents();
    const bool editedDisableDraftKept = segmentSeeded
        && seq->isVisible()
        && !seq->isAutomationPreviewActive()
        && seq->isAutomationPreviewTargetless()
        && !refSegmentEdited.isEmpty()
        && !mapper->m_AutomationWindows->ownsEditor(sourceRef, seqRole, QStringLiteral("conn-e"))
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;
    confirmBtn->click();
    QCoreApplication::processEvents();
    const bool editedDisableSegmentCommentNoWriteback = editedDisableDraftKept
        && seq->isHidden()
        && !seq->isAutomationPreviewTargetless()
        && itemLineEdit->text() == QStringLiteral("SentinelUserDraftKey")
        && !itemFpBeforeSegment.isEmpty()
        && itemDlg->automationEditorFingerprint() == itemFpBeforeSegment
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;

    // 7c. R1-03: Detached edited preview + reopenMappingSequenceEditConfirm() closes cleanly without prompting or write-back.
    const QByteArray itemFpBeforeReopen = itemDlg->automationEditorFingerprint();
    (void)openPreviewAs(QStringLiteral("conn-e"));
    lineEdit->setText(QStringLiteral("DetachedReopenDraft"));
    QCoreApplication::processEvents();
    emit server.sessionClosed();
    QCoreApplication::processEvents();
    const bool detachedBeforeReopen = seq->isVisible() && !seq->isAutomationPreviewActive() && seq->isAutomationPreviewTargetless();
    seq->reopenMappingSequenceEditConfirm();
    QCoreApplication::processEvents();
    const bool detachedReopenNoWriteback = detachedBeforeReopen
        && seq->isHidden()
        && !seq->isAutomationPreviewTargetless()
        && itemLineEdit->text() == QStringLiteral("SentinelUserDraftKey")
        && itemDlg->automationEditorFingerprint() == itemFpBeforeReopen
        && mapper->hasUnsavedSettingChanges() == dirtyBefore;

    // 7d. R1-03: Next real mapping with the same key "A" must NOT inherit "LeakPreviewComment",
    //     and normal Confirm on a real bound editor must still write back properly.
    bool nextSameKeyMappingNoCommentLeak = false;
    if (QKeyMapper::KeyMappingDataList) {
        const auto savedRows = *QKeyMapper::KeyMappingDataList;
        MAP_KEYDATA probeRow;
        probeRow.Original_Key = QStringLiteral("X");
        probeRow.Mapping_Keys = QStringList{QStringLiteral("A")};
        probeRow.MappingKeys_Comments.clear();
        QKeyMapper::KeyMappingDataList->append(probeRow);
        const int probeIdx = QKeyMapper::KeyMappingDataList->size() - 1;
        itemDlg->setTabIndex(0);
        itemDlg->setItemRow(probeIdx);
        itemDlg->show();
        QCoreApplication::processEvents();
        itemSeqBtn->click();
        QCoreApplication::processEvents();
        const QString openedComment = (table->rowCount() >= 1 && table->item(0, QKeyMapperConstants::MAPPINGSEQUENCEEDIT_COMMENT_COLUMN))
            ? table->item(0, QKeyMapperConstants::MAPPINGSEQUENCEEDIT_COMMENT_COLUMN)->text()
            : QStringLiteral("<missing>");
        const bool realEditorClean = seq->isVisible()
            && !seq->isAutomationPreviewActive()
            && !seq->isAutomationPreviewTargetless()
            && table->rowCount() == 1
            && seq->joinCurentMappingSequenceTable() == QStringLiteral("A")
            && openedComment.isEmpty();
        // Verify normal Confirm write-back still works once bound to a real target.
        lineEdit->setText(QStringLiteral("B"));
        insertBtn->click();
        QCoreApplication::processEvents();
        confirmBtn->click();
        QCoreApplication::processEvents();
        const QString expectedJoined = QStringLiteral("A")
            + QString::fromUtf8(QKeyMapperConstants::SEPARATOR_NEXTARROW) + QStringLiteral("B");
        const bool realConfirmWorked = seq->isHidden()
            && itemLineEdit->text() == expectedJoined;
        itemDlg->close();
        QCoreApplication::processEvents();
        *QKeyMapper::KeyMappingDataList = savedRows;
        nextSameKeyMappingNoCommentLeak = realEditorClean && realConfirmWorked;
    }
    {
        QSignalBlocker blockItem(itemLineEdit);
        itemLineEdit->setText(prevItemText);
    }

    evidence.insert(QStringLiteral("liveBlocked"), liveBlocked);
    evidence.insert(QStringLiteral("histPopulated"), histPopulated);
    evidence.insert(QStringLiteral("existingUserEditorUntouched"), existingUserEditorUntouched);
    evidence.insert(QStringLiteral("leftoverPresent"), leftoverPresent);
    evidence.insert(QStringLiteral("previewClean"), previewClean);
    evidence.insert(QStringLiteral("captureOk"), captured.ok());
    evidence.insert(QStringLiteral("captureBytes"), int(captured.png.size()));
    evidence.insert(QStringLiteral("confirmAutoRestored"), confirmAutoRestored);
    evidence.insert(QStringLiteral("reopenAfterConfirmClean"), reopenAfterConfirmClean);
    evidence.insert(QStringLiteral("cancelAutoRestored"), cancelAutoRestored);
    evidence.insert(QStringLiteral("escapeAutoRestored"), escapeAutoRestored);
    evidence.insert(QStringLiteral("disconnectAutoCleaned"), disconnectAutoCleaned);
    evidence.insert(QStringLiteral("disableAutoCleaned"), disableAutoCleaned);
    evidence.insert(QStringLiteral("editedDisconnectConfirmNoWriteback"), editedDisconnectConfirmNoWriteback);
    evidence.insert(QStringLiteral("editedDisableSegmentCommentNoWriteback"), editedDisableSegmentCommentNoWriteback);
    evidence.insert(QStringLiteral("detachedReopenNoWriteback"), detachedReopenNoWriteback);
    evidence.insert(QStringLiteral("nextSameKeyMappingNoCommentLeak"), nextSameKeyMappingNoCommentLeak);
    evidence.insert(QStringLiteral("passed"), liveBlocked && histPopulated && existingUserEditorUntouched
        && leftoverPresent && previewClean && captured.ok() && confirmAutoRestored && reopenAfterConfirmClean
        && cancelAutoRestored && escapeAutoRestored && disconnectAutoCleaned && disableAutoCleaned
        && editedDisconnectConfirmNoWriteback && editedDisableSegmentCommentNoWriteback
        && detachedReopenNoWriteback && nextSameKeyMappingNoCommentLeak);
    return evidence;
}

void QkmMappingAdditionTestAccess::managementProbe(QKeyMapper *mapper)
{
    const QString output = qEnvironmentVariable("QKM_LIFECYCLE_RESULT");
    if (!output.contains(QStringLiteral("/out/")) || !QkmAutomation::currentThreadOnPrivateDesktop()) { finish(false); return; }
    auto *control = mapper->m_McpControlDialog;
    auto *advanced = mapper->findChild<QPushButton *>(QStringLiteral("generalAdvancedButton"));
    auto *button = mapper->m_GeneralAdvancedDialog->findChild<QPushButton *>(QStringLiteral("mcpControlButton"));
    auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("settingTabWidget"));
    if (!control || !advanced || !button || !tabs || control->server().isEnabled() || control->isVisible()) { finish(false); return; }
    const auto selectTab = [tabs](int index) {
        const QPoint point = tabs->tabBar()->tabRect(index).center();
        const QPointF top = tabs->tabBar()->mapTo(tabs->window(), point), screen = tabs->tabBar()->mapToGlobal(point);
        QMouseEvent press(QEvent::MouseButtonPress, point, top, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, point, top, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(tabs->tabBar(), &press); QCoreApplication::sendEvent(tabs->tabBar(), &release);
    };
    const int beforeTab = tabs->currentIndex();
    QWidget *page = advanced;
    while (page && tabs->indexOf(page) < 0) page = page->parentWidget();
    if (!page) { finish(false); return; }
    if (tabs->indexOf(page) != beforeTab) selectTab(tabs->indexOf(page));
    if (!advanced->isVisible() || !advanced->isEnabled()) { finish(false); return; }
    clickMappingButton(advanced);
    if (!button->isVisible() || !button->isEnabled()) { finish(false); return; }
    clickMappingButton(button);
    const bool baseline = control->isVisible() && !control->server().isEnabled();
    QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), release(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(control, &press); QCoreApplication::sendEvent(control, &release);
    if (mapper->m_GeneralAdvancedDialog->isVisible()) {
        QKeyEvent close(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(mapper->m_GeneralAdvancedDialog, &close);
    }
    if (tabs->currentIndex() != beforeTab) selectTab(beforeTab);
    if (!baseline || control->isVisible()) { finish(false); return; }
    QFile ini(QString::fromLatin1(CONFIG_FILENAME));
    if (!ini.open(QIODevice::ReadOnly)) { finish(false); return; }
    const QByteArray disk = ini.readAll();
    const bool dirty = mapper->m_SaveSettingDirty;
    const quint64 load = mapper->m_MappingLoadGeneration;
    QString error;
    const QJsonObject sources = mapper->collectAutomationSourceSnapshot(error);
    if (!error.isEmpty()) { finish(false); return; }
    QSaveFile ready(output + QStringLiteral(".ready"));
    const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("gui_button_baseline"), baseline},
        {QStringLiteral("mcp_enabled"), false}, {QStringLiteral("management_visible"), false}}).toJson();
    if (!ready.open(QIODevice::WriteOnly) || ready.write(bytes) != bytes.size() || !ready.commit()) { finish(false); return; }
    auto *poll = new QTimer(mapper);
    const auto elapsed = QSharedPointer<QElapsedTimer>::create();
    elapsed->start();
    QObject::connect(poll, &QTimer::timeout, mapper, [=] {
        QFile requested(output + QStringLiteral(".management-requested"));
        if (!requested.open(QIODevice::ReadOnly)) {
            if (elapsed->elapsed() < 15000) return;
            poll->stop(); finish(false); return;
        }
        poll->stop();
        QString failure;
        QFile after(QString::fromLatin1(CONFIG_FILENAME));
        const bool accepted = QJsonDocument::fromJson(requested.readAll()).object().value(QStringLiteral("passed")).toBool();
        const QJsonArray checks{
            QJsonObject{{QStringLiteral("passed"), baseline}, {QStringLiteral("assertion"), QStringLiteral("real General Advanced and MCP button clicks establish the independent GUI display baseline")}},
            QJsonObject{{QStringLiteral("passed"), accepted && control->isVisible()}, {QStringLiteral("assertion"), QStringLiteral("two owned anonymous-event requests display the same management window")}},
            QJsonObject{{QStringLiteral("passed"), !control->server().isEnabled()}, {QStringLiteral("assertion"), QStringLiteral("showing management does not enable MCP or approve pairing")}},
            QJsonObject{{QStringLiteral("passed"), mapper->collectAutomationSourceSnapshot(failure) == sources && failure.isEmpty()}, {QStringLiteral("assertion"), QStringLiteral("management display preserves every source field and reference")}},
            QJsonObject{{QStringLiteral("passed"), mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load && tabs->currentIndex() == beforeTab}, {QStringLiteral("assertion"), QStringLiteral("dirty, load and the original settings page are unchanged")}},
            QJsonObject{{QStringLiteral("passed"), after.open(QIODevice::ReadOnly) && after.readAll() == disk}, {QStringLiteral("assertion"), QStringLiteral("independent GUI and owned management requests preserve the complete INI")}}
        };
        bool passed = true;
        for (const auto &check : checks) passed = passed && check.toObject().value(QStringLiteral("passed")).toBool();
        result->settingsGeneralEvidence = {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
            {QStringLiteral("system_input"), false}, {QStringLiteral("mcp_enabled"), false}, {QStringLiteral("gui_button_baseline"), baseline}};
        finish(passed);
    });
    poll->start(20);
}

void QkmMappingAdditionTestAccess::startSaveContext(QKeyMapper *mapper)
{
    using namespace QkmAutomation;
    const QString output = qEnvironmentVariable("QKM_LIFECYCLE_RESULT");
    const QString directory = QFileInfo(output).absolutePath();
    const bool publicApply = qEnvironmentVariable("QKM_LIFECYCLE_CASE") == QStringLiteral("settings_save_apply");
    const bool publicPreview = qEnvironmentVariable("QKM_LIFECYCLE_CASE") == QStringLiteral("settings_save_preview") || publicApply;
    const QString connectionVariant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
    const bool deletionCase = publicApply && connectionVariant.startsWith(QStringLiteral("delete_"));
    const bool demoReadiness = publicApply && connectionVariant.startsWith(QStringLiteral("demo_ready"));
    const bool demoContext = publicApply && connectionVariant == QStringLiteral("demo_context");
    const bool demoContextRead = publicApply && connectionVariant == QStringLiteral("demo_context_read");
    const bool postBinding = publicApply && connectionVariant == QStringLiteral("post_binding");
    const bool postBindingRead = publicApply && connectionVariant == QStringLiteral("post_binding_read");
    const bool demoSequence = publicApply && connectionVariant == QStringLiteral("demo_sequence");
    const bool demoSequenceRead = publicApply && connectionVariant == QStringLiteral("demo_sequence_read");
    const bool settingsWindow = publicApply && connectionVariant == QStringLiteral("settings_window");
    const bool settingsNoShow = publicApply && connectionVariant == QStringLiteral("settings_no_show");
    const bool advancedGui = publicApply && (connectionVariant == QStringLiteral("advanced_gui")
        || connectionVariant == QStringLiteral("advanced_gui_no_capture") || settingsWindow);
    const bool connectionCase = publicApply && (connectionVariant == QStringLiteral("timeout_after_accept")
        || connectionVariant == QStringLiteral("disconnect_after_accept"));
    const bool cleanupReturn = publicApply && connectionVariant == QStringLiteral("cleanup_return");
    const bool demoCapture = publicApply && (connectionVariant == QStringLiteral("demo_capture")
        || connectionVariant == QStringLiteral("demo_mcp_capture") || connectionVariant == QStringLiteral("demo_mcp_editor")
        || connectionVariant == QStringLiteral("demo_mcp_close"));
    const bool cleanupCase = publicApply && (connectionVariant == QStringLiteral("cleanup_stop")
        || connectionVariant == QStringLiteral("cleanup_timeout") || cleanupReturn);
    if (!directory.contains(QStringLiteral("/out/")) || mapper->m_McpControlDialog->server().isEnabled()) {
        finish(false);
        return;
    }
    if (configurationOnlyDemo() && (!mapper->m_MappingSourceLoadAccepted || mapper->m_LoadedMappingSettingGroup.isEmpty()
        || mapper->m_McpControlDialog->server().setDemoConfiguration(mapper->m_LoadedMappingSettingGroup))) {
        finish(false);
        return;
    }
    auto *control = new ControlDialog(directory + QStringLiteral("/private_store"), QByteArray("save-context87-fixture"), mapper);
    mapper->m_McpControlDialog = control;
    auto &server = control->server();
    if (configurationOnlyDemo() && !server.setDemoConfiguration(mapper->m_LoadedMappingSettingGroup)) {
        finish(false);
        return;
    }
    auto pairingCount = QSharedPointer<int>::create(0);
    QObject::connect(&server, &AutomationSessionServer::pairingRequested, mapper,
        [&server, mapper, output, publicPreview, pairingCount, connectionCase](const PairingRequest &pending) {
            ++*pairingCount;
            if (connectionCase && *pairingCount != 1) { server.rejectPairing(pending.requestId); return; }
            if (publicPreview) {
                const QByteArray peer = QJsonDocument(QJsonObject{{QStringLiteral("pid"), QString::number(pending.peer.processId)},
                    {QStringLiteral("created"), QString::number(pending.peer.creationTime)},
                    {QStringLiteral("executable"), queryProcessExecutable(pending.peer)}}).toJson();
                QSaveFile file(output + QStringLiteral(".peer"));
                if (!file.open(QIODevice::WriteOnly) || file.write(peer) != peer.size() || !file.commit()) {
                    server.rejectPairing(pending.requestId);
                    return;
                }
                auto *approval = new QTimer(mapper);
                QObject::connect(approval, &QTimer::timeout, mapper, [approval, &server, pending, output]() {
                    QFile file(output + QStringLiteral(".client"));
                    if (!file.open(QIODevice::ReadOnly)) return;
                    const auto expected = QJsonDocument::fromJson(file.read(4096)).object();
                    if (expected.value(QStringLiteral("pid")).toString() != QString::number(pending.peer.processId)
                        || expected.value(QStringLiteral("created")).toString() != QString::number(pending.peer.creationTime)
                        || QFileInfo(expected.value(QStringLiteral("executable")).toString()).canonicalFilePath()
                            != QFileInfo(queryProcessExecutable(pending.peer)).canonicalFilePath()) return;
                    approval->stop();
                    approval->deleteLater();
                    const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
                    quint32 scopes = variant == QStringLiteral("read") || variant == QStringLiteral("delete_read")
                        || variant == QStringLiteral("demo_ready_read")
                        || variant == QStringLiteral("demo_context_read")
                        || variant == QStringLiteral("post_binding_read")
                        || variant == QStringLiteral("demo_sequence_read")
                        || variant.startsWith(QStringLiteral("cold_")) ? Read : Read | Configure;
                    if (variant == QStringLiteral("demo_mcp_capture") || variant == QStringLiteral("demo_mcp_editor")
                        || variant == QStringLiteral("demo_mcp_close") || variant == QStringLiteral("demo_ready")) scopes |= CaptureWindows;
                    if (variant == QStringLiteral("demo_mcp_editor") || variant == QStringLiteral("demo_mcp_close")
                        || variant == QStringLiteral("demo_ready")) scopes |= ShowWindows;
                    if (variant == QStringLiteral("demo_ready_nonempty") || variant == QStringLiteral("demo_ready_dirty"))
                        scopes |= ShowWindows | CaptureWindows;
                    if (variant == QStringLiteral("demo_context")) scopes |= ShowWindows | CaptureWindows;
                    if (variant == QStringLiteral("post_binding")) scopes |= ShowWindows | CaptureWindows;
                    if (variant == QStringLiteral("demo_sequence")) scopes |= ShowWindows | CaptureWindows;
                    if (variant == QStringLiteral("advanced_gui")) scopes |= ShowWindows | CaptureWindows;
                    if (variant == QStringLiteral("advanced_gui_no_capture")) scopes |= ShowWindows;
                    if (variant == QStringLiteral("settings_window")) scopes |= ShowWindows | CaptureWindows;
                    if (variant == QStringLiteral("settings_no_show")) scopes |= CaptureWindows;
                    server.approvePairing(pending.requestId, scopes);
                });
                approval->start(20);
                return;
            }
            const bool expected = QString::number(pending.peer.processId) == qEnvironmentVariable("QKM_CONTEXT_CLIENT_PID")
                && QString::number(pending.peer.creationTime) == qEnvironmentVariable("QKM_CONTEXT_CLIENT_CREATED")
                && QFileInfo(queryProcessExecutable(pending.peer)).canonicalFilePath()
                    == QFileInfo(qEnvironmentVariable("QKM_CONTEXT_CLIENT_EXE")).canonicalFilePath();
            if (!expected) { server.rejectPairing(pending.requestId); return; }
            const quint32 scopes = qEnvironmentVariable("QKM_CONTEXT_VARIANT") == QStringLiteral("read")
                ? Read : Read | Configure;
            server.approvePairing(pending.requestId, scopes);
        });
    server.setRequestHandler([mapper, &server](const AutomationRequest &request) {
        if (request.method != QStringLiteral("qkm_get_state") || !request.arguments.isEmpty()) {
            server.replyError(request.connectionId, request.requestId, QStringLiteral("invalid_arguments"), QStringLiteral("Fixed save-context fixture only."));
            return;
        }
        auto evidence = qEnvironmentVariable("QKM_LIFECYCLE_CASE") == QStringLiteral("settings_prepared_save")
            ? saveResult(mapper, false, false, &request)
            : qEnvironmentVariable("QKM_LIFECYCLE_CASE") == QStringLiteral("settings_save_execution")
                ? saveExecution(mapper, request) : saveContext(mapper, request);
        const bool replied = server.reply(request.connectionId, request.requestId, {{QStringLiteral("fixture"), true}});
        const auto consumed = mapper->prepareAutomationSettingSave(request, QStringLiteral("Payload82Seed"));
        const bool refused = replied && !consumed.ok() && consumed.errorCode == QStringLiteral("not_authorized")
            && consumed.context.isEmpty() && consumed.scope.isEmpty() && consumed.save.values.values.isEmpty() && consumed.save.revision.isEmpty();
        QkmAutomation::ConfigurationSaveBinding emptyCandidate;
        const auto consumedRecheck = mapper->revalidateAutomationSettingSave(request, emptyCandidate, true, true);
        auto checks = evidence.value(QStringLiteral("checks")).toArray();
        checks.append(QJsonObject{{QStringLiteral("check"), QStringLiteral("a completed real request cannot authorize a later candidate")}, {QStringLiteral("passed"), refused}});
        const bool recheckRefused = !consumedRecheck.ok() && consumedRecheck.errorCode == QStringLiteral("not_authorized")
            && consumedRecheck.save.values.values.isEmpty() && consumedRecheck.context.isEmpty() && consumedRecheck.scope.isEmpty();
        checks.append(QJsonObject{{QStringLiteral("check"), QStringLiteral("a completed real request cannot authorize save revalidation")}, {QStringLiteral("passed"), recheckRefused}});
        evidence.insert(QStringLiteral("checks"), checks);
        evidence.insert(QStringLiteral("passed"), evidence.value(QStringLiteral("passed")).toBool() && refused && recheckRefused);
        result->settingsGeneralEvidence = evidence;
        QTimer::singleShot(2000, QCoreApplication::instance(), [] {
            finish(result->settingsGeneralEvidence.value(QStringLiteral("passed")).toBool());
        });
    });
    if (publicPreview) {
        if (connectionVariant == QStringLiteral("demo_ready_dirty")) {
            auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
            if (!name || !name->isEnabled() || name->isReadOnly()) { finish(false); return; }
            QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
            QCoreApplication::sendEvent(name, &select); QCoreApplication::sendEvent(name, &selected);
            const QString draft = QStringLiteral("DemoReady114Draft");
            for (const QChar character : draft) {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                QCoreApplication::sendEvent(name, &press); QCoreApplication::sendEvent(name, &release);
            }
            if (name->text() != draft || !mapper->m_SaveSettingDirty) { finish(false); return; }
        }
        if (deletionCase && (connectionVariant.startsWith(QStringLiteral("delete_common"))
            || connectionVariant == QStringLiteral("delete_stale"))) {
            auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("keyMappingTabWidget"));
            const int common = QKeyMapper::findCommonMappingTabIndex();
            if (!tabs || common < 0) { finish(false); return; }
            auto *bar = tabs->tabBar();
            const QPoint point = bar->tabRect(common).center();
            const QPointF top = bar->mapTo(bar->window(), point), screen = bar->mapToGlobal(point);
            QMouseEvent press(QEvent::MouseButtonPress, point, top, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, point, top, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &press); QCoreApplication::sendEvent(bar, &release);
            if (QKeyMapper::s_KeyMappingTabWidgetCurrentIndex != common) { finish(false); return; }
        }
        if (publicApply && qEnvironmentVariable("QKM_CONTEXT_VARIANT") == QStringLiteral("reload_failure")) {
            if (!QKeyMapper::KeyMappingDataList || QKeyMapper::KeyMappingDataList->isEmpty()) { finish(false); return; }
            // Component fault injection; valid GUI editing does not create this legacy-invalid source.
            QKeyMapper::KeyMappingDataList->first().Original_Key = QStringLiteral("INVALID_RELOAD86");
        }
        QFile ini(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
        if (!ini.open(QIODevice::ReadOnly)) { finish(false); return; }
        const QByteArray diskBefore = ini.readAll();
        const bool dirty = mapper->m_SaveSettingDirty;
        const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
        const QString group = mapper->m_LoadedMappingSettingGroup;
        const QString name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text();
        auto projectionChecks = QSharedPointer<QJsonArray>::create();
        auto demoModeChecks = QSharedPointer<QJsonArray>::create();
        if (QkmAutomation::configurationOnlyDemo()) {
            auto check = [&](bool ok, const char *message) {
                demoModeChecks->append(QJsonObject{{QStringLiteral("passed"), ok}, {QStringLiteral("assertion"), QString::fromLatin1(message)}});
            };
            auto devicesAbsent = [] {
                bool absent = !Interception_Worker::getInterceptionContext() && !Interception_Worker::s_libusb_available
                    && !QKeyMapper_Hook_Proc::s_KeyHook && !QKeyMapper_Hook_Proc::s_MouseHook
                    && SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD) == 0;
#ifdef FAKERINPUT_SUPPORT
                absent = absent && !QKeyMapper_Worker::s_FakerInputClient;
#endif
#ifdef VIGEM_CLIENT_SUPPORT
                absent = absent && !QKeyMapper_Worker::s_ViGEmClient && QKeyMapper_Worker::s_ViGEmTargetList.isEmpty();
#endif
                return absent;
            };
            check(QkmAutomation::currentThreadOnPrivateDesktop() && QkmAutomation::startupAllowedScopes() == 387,
                "immutable configuration-only mode is on the observed private background desktop with no Run scope");
            check(!qApp->inherits("SingleApplication"), "configuration-only child bypasses the legacy instance activation channel");
            check(devicesAbsent(), "startup leaves Hook, Interception, libusb, SDL controller and virtual device resources uninitialized");
#ifdef QKM_IBINPUT_OUTPUT_PROBE
            for (const auto &entry : QkmNativeOutputProbe::exercise(true)) demoModeChecks->append(entry);
#endif
            const quint64 denied = QkmAutomation::demoEffectDenialsForTest();
            mapper->MappingSwitch(QKeyMapper::MAPPINGSTART_BUTTONCLICK);
            mapper->setKeyMappingRestart();
            mapper->beginMappingStop();
            mapper->startWinEventHook();
            check(!mapper->handleManualMappingSwitchRequest(QKeyMapper::MAPPINGSTART_BUTTONCLICK), "manual mapping admission is refused");
            FILTERKEYS filter{};
            check(mapper->readWindowsFilterKeys(filter)
                && !mapper->setWindowsFilterKeysEnabled((filter.dwFlags & FKF_FILTERKEYSON) != 0, (filter.dwFlags & FKF_CLICKON) != 0),
                "system settings write entry refuses even the current unchanged FilterKeys value");
            check(!Interception_Worker::doLoadInterception(), "Interception initialization entry is refused");
            bool workerDenied = false;
            QMetaObject::invokeMethod(QKeyMapper_Worker::getInstance(), [&] {
                auto *worker = QKeyMapper_Worker::getInstance();
                worker->setWorkerKeyHook(); worker->setWorkerKeyUnHook(); worker->setKeyMappingRestart(0);
                worker->onSendInputKeys(-1, {}, 0, {}, 0, 0, nullptr, 0);
                worker->doFunctionMappingProc(QStringLiteral("UNRECOGNIZED_DEMO_PROBE"));
                workerDenied = !worker->queueVButtonKey(QString(), false);
#ifdef FAKERINPUT_SUPPORT
                workerDenied = workerDenied && worker->FakerInputClient_Alloc() == -1 && worker->FakerInputClient_Connect() == -1;
#endif
#ifdef VIGEM_CLIENT_SUPPORT
                workerDenied = workerDenied && worker->ViGEmClient_Alloc() == -1 && worker->ViGEmClient_Connect() == -1;
#endif
            }, Qt::BlockingQueuedConnection);
            check(workerDenied && QkmAutomation::demoEffectDenialsForTest() >= denied + 13,
                "worker lifecycle, empty input, unknown function, virtual button and device allocation entries hit explicit denials");
            check(devicesAbsent() && SendInputTask::s_SendInputTaskControllerMap.isEmpty()
                && InputProducerWorkItem::outstanding() == 0 && SendInputWorkItem::outstanding() == 0,
                "denied actions leave no device, input controller or queued producer work");
            QFile after(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
            check(after.open(QIODevice::ReadOnly) && after.readAll() == diskBefore && mapper->m_SaveSettingDirty == dirty
                && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch
                && mapper->m_LoadedMappingSettingGroup == group && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE,
                "denied actions preserve the source generation, selection, dirty state and disk without starting mapping");
        }
        if (demoContext) {
            auto *poll = new QTimer(mapper);
            auto stage = QSharedPointer<int>::create(0);
            QObject::connect(poll, &QTimer::timeout, mapper, [=]() {
                const QString suffix = *stage == 0 ? QStringLiteral(".demo-name-change") : QStringLiteral(".demo-name-restore");
                if (*stage > 1 || !QFileInfo::exists(output + suffix)) return;
                auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
                const QString text = *stage == 0 ? QStringLiteral("DemoContext115Draft") : name;
                QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
                QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
                for (const QChar character : text) {
                    QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                    QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
                }
                const bool changed = editor->text() == text && mapper->m_SaveSettingDirty;
                QSaveFile file(output + (*stage == 0 ? QStringLiteral(".demo-name-changed") : QStringLiteral(".demo-name-restored")));
                const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), changed}}).toJson();
                ++*stage;
                if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit() || !changed) finish(false);
            });
            poll->start(10);
        }
        QString sourceError;
        const QJsonObject sourceBefore = mapper->collectAutomationSourceSnapshot(sourceError);
        if (!sourceError.isEmpty()) { finish(false); return; }
        if (deletionCase) {
            auto *poll = new QTimer(mapper);
            auto stage = QSharedPointer<int>::create(0);
            auto *popup = new QMenu(mapper);
            popup->addAction(QStringLiteral("Deletion guard component"));
            QObject::connect(poll, &QTimer::timeout, mapper, [=]() {
                QString marker;
                if (*stage == 0 && QFileInfo::exists(output + QStringLiteral(".delete-open-editor"))) {
                    auto *table = mapper->m_KeyMappingDataTable;
                    auto *view = table->viewport();
                    const QPoint point = table->visualRect(table->model()->index(0, 0)).center();
                    const QPointF top = view->mapTo(view->window(), point), screen = view->mapToGlobal(point);
                    for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease}) {
                        QMouseEvent event(type, point, top, screen, Qt::LeftButton,
                            type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QCoreApplication::sendEvent(view, &event);
                    }
                    if (!mapper->m_ItemSetupDialog->isVisible()) { finish(false); return; }
                    *stage = 1; marker = QStringLiteral(".delete-editor-opened");
                } else if (*stage == 1 && QFileInfo::exists(output + QStringLiteral(".delete-close-editor"))) {
                    QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), release(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
                    QCoreApplication::sendEvent(mapper->m_ItemSetupDialog, &press); QCoreApplication::sendEvent(mapper->m_ItemSetupDialog, &release);
                    if (mapper->m_ItemSetupDialog->isVisible()) { finish(false); return; }
                    *stage = 2; marker = QStringLiteral(".delete-editor-closed");
                } else if (*stage == 2 && QFileInfo::exists(output + QStringLiteral(".delete-table-edit"))) {
                    auto *table = mapper->m_KeyMappingDataTable;
                    // Component draft injection, separate from the independent GUI deletion baseline.
                    table->editItem(table->item(0, QKeyMapperConstants::MAPPING_KEY_COLUMN));
                    auto *editor = table->findChild<QLineEdit *>();
                    if (!table->hasActiveEditor() || !editor) { finish(false); return; }
                    QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
                    QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
                    QKeyEvent text(QEvent::KeyPress, Qt::Key_Z, Qt::NoModifier, QStringLiteral("Z")), typed(QEvent::KeyRelease, Qt::Key_Z, Qt::NoModifier, QStringLiteral("Z"));
                    QCoreApplication::sendEvent(editor, &text); QCoreApplication::sendEvent(editor, &typed);
                    if (editor->text() != QStringLiteral("Z")) { finish(false); return; }
                    *stage = 3; marker = QStringLiteral(".delete-table-editing");
                } else if (*stage == 3 && QFileInfo::exists(output + QStringLiteral(".delete-table-cancel"))) {
                    auto *editor = mapper->m_KeyMappingDataTable->findChild<QLineEdit *>();
                    if (!editor) { finish(false); return; }
                    QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), release(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
                    QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
                    if (mapper->m_KeyMappingDataTable->hasActiveEditor()) { finish(false); return; }
                    *stage = 4; marker = QStringLiteral(".delete-table-cancelled");
                } else if (*stage == 4 && QFileInfo::exists(output + QStringLiteral(".delete-popup"))) {
                    popup->popup(mapper->mapToGlobal(QPoint(100, 100)));
                    if (QApplication::activePopupWidget() != popup) { finish(false); return; }
                    *stage = 5; marker = QStringLiteral(".delete-popup-opened");
                } else if (*stage == 5 && QFileInfo::exists(output + QStringLiteral(".delete-popup-close"))) {
                    popup->close();
                    if (QApplication::activePopupWidget()) { finish(false); return; }
                    *stage = 6; marker = QStringLiteral(".delete-popup-closed");
                } else if (*stage == 6 && QFileInfo::exists(output + QStringLiteral(".delete-hide-row"))) {
                    // Filter-state component injection; not a GUI filter acceptance baseline.
                    mapper->m_KeyMappingDataTable->setRowHidden(0, true);
                    if (!mapper->m_KeyMappingDataTable->isRowHidden(0)) { finish(false); return; }
                    *stage = 7; marker = QStringLiteral(".delete-row-hidden");
                } else if (*stage == 7 && QFileInfo::exists(output + QStringLiteral(".delete-show-row"))) {
                    mapper->m_KeyMappingDataTable->setRowHidden(0, false);
                    if (mapper->m_KeyMappingDataTable->isRowHidden(0)) { finish(false); return; }
                    *stage = 8; marker = QStringLiteral(".delete-row-shown");
                } else if (*stage == 6 && QFileInfo::exists(output + QStringLiteral(".delete-gui-remove"))) {
                    auto *table = mapper->m_KeyMappingDataTable;
                    QKeyEvent press(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier), release(QEvent::KeyRelease, Qt::Key_Delete, Qt::NoModifier);
                    QCoreApplication::sendEvent(table, &press); QCoreApplication::sendEvent(table, &release);
                    *stage = 9; marker = QStringLiteral(".delete-gui-removed");
                }
                if (marker.isEmpty()) return;
                QSaveFile file(output + marker);
                const QByteArray bytes("{\"ok\":true}");
                if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
            });
            poll->start(10);
        }
        auto calls = QSharedPointer<int>::create(0);
        auto expected = QSharedPointer<QKeyMapper::AutomationSettingSavePreparation>::create();
        auto demoFrames = QSharedPointer<QJsonArray>::create();
        auto demoSource = QSharedPointer<QJsonObject>::create();
        auto demoClosed = QSharedPointer<bool>::create(false);
        auto demoThreadCheck = QSharedPointer<QAtomicInt>::create(0);
        auto settingsChecks = QSharedPointer<QJsonArray>::create();
        const auto *settingsTabs = mapper->findChild<QTabWidget *>(QStringLiteral("settingTabWidget"));
        const int settingsPageBefore = settingsTabs ? settingsTabs->currentIndex() : -1;
        const QByteArray settingsFingerprint = settingsWindow ? mapper->m_MappingAdvancedDialog->automationEditorFingerprint() : QByteArray();
        const auto typeMouseSpeed = [mapper](const QString &text) {
            auto *spin = mapper->m_MappingAdvancedDialog->findChild<QSpinBox *>(QStringLiteral("mouseXSpeedSpinBox"));
            auto *edit = spin ? spin->findChild<QLineEdit *>() : nullptr;
            if (!edit) return false;
            if (spin->isVisible()) clickMappingButton(spin);
            QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
            QCoreApplication::sendEvent(edit, &select); QCoreApplication::sendEvent(edit, &selected);
            for (const QChar character : text) {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), released(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                QCoreApplication::sendEvent(edit, &press); QCoreApplication::sendEvent(edit, &released);
            }
            return edit->text() == text;
        };
        if (settingsWindow) {
            auto *dialog = mapper->m_MappingAdvancedDialog;
            auto *spin = dialog->findChild<QSpinBox *>(QStringLiteral("mouseXSpeedSpinBox"));
            if (!spin || spin->value() != 3 || settingsPageBefore < 0) { finish(false); return; }
            const auto check = [&](bool passed, const char *label) {
                settingsChecks->append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(label)}, {QStringLiteral("passed"), passed}});
            };
            check(settingsFingerprint.size() == 32, "settled advanced controls produce a complete input fingerprint");
            const bool tracking = spin->keyboardTracking();
            // Component-only deferred numeric draft; the independent GUI baseline does not alter this property.
            spin->setKeyboardTracking(false);
            const bool pending = typeMouseSpeed(QStringLiteral("4")) && spin->value() == 3 && dialog->automationEditorFingerprint().isEmpty();
            check(pending, "deferred numeric text is rejected even when the stored value is unchanged");
            const bool restored = typeMouseSpeed(QStringLiteral("3"));
            spin->setKeyboardTracking(tracking);
            check(restored && spin->value() == 3 && dialog->automationEditorFingerprint() == settingsFingerprint,
                "restored text and original keyboard tracking reproduce the initial fingerprint");
            QByteArray denied;
            std::thread worker([&] { denied = dialog->automationEditorFingerprint(); }); worker.join();
            check(denied.isEmpty(), "advanced input fingerprint refuses a non-GUI thread");
            QString error;
            check(mapper->collectAutomationSourceSnapshot(error) == sourceBefore && error.isEmpty()
                && mapper->m_SaveSettingDirty == dirty, "numeric component probes preserve the full source and dirty state");
            auto *poll = new QTimer(mapper);
            auto stage = QSharedPointer<int>::create(0);
            QObject::connect(poll, &QTimer::timeout, mapper, [=]() {
                if (*stage > 1) return;
                const QString marker = *stage == 0 ? QStringLiteral(".settings-edit") : QStringLiteral(".settings-restore");
                if (!QFileInfo::exists(output + marker)) return;
                if (!dialog->isVisible()) { finish(false); return; }
                const int value = *stage == 0 ? 4 : 3;
                QString error;
                const bool changed = typeMouseSpeed(QString::number(value)) && spin->value() == value
                    && (value == 4 ? dialog->automationEditorFingerprint() != settingsFingerprint
                                   : dialog->automationEditorFingerprint() == settingsFingerprint)
                    && mapper->collectAutomationSourceSnapshot(error) == *demoSource && error.isEmpty()
                    && mapper->findChild<QTabWidget *>(QStringLiteral("settingTabWidget"))->currentIndex() == settingsPageBefore;
                QSaveFile file(output + (value == 4 ? QStringLiteral(".settings-edited") : QStringLiteral(".settings-restored")));
                const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), changed}, {QStringLiteral("mouse_x"), spin->value()}}).toJson();
                if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
                ++*stage; if (*stage == 2) poll->stop();
            });
            poll->start(10);
        }
        if (demoCapture || advancedGui) {
            const auto frame = [=](QWidget *window, const QString &role) {
                QString error;
                const auto source = mapper->collectAutomationSourceSnapshot(error);
                if (!error.isEmpty() || !window) return false;
                if (demoSource->isEmpty()) *demoSource = source;
                const auto image = captureOwnWindow(window, advancedGui ? MaxTransportWindowImageBytes : MaxWindowImageBytes);
                if (!image.ok() || source != *demoSource || mapper->collectAutomationSourceSnapshot(error) != source || !error.isEmpty()) return false;
                wchar_t desktop[256]{};
                if (!GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desktop, sizeof(desktop), nullptr)) return false;
                QJsonObject meta{{QStringLiteral("instance"), control->server().instanceId()},
                    {QStringLiteral("scene"), advancedGui ? QStringLiteral("advanced-gui119") : QStringLiteral("demo104")},
                    {QStringLiteral("role"), role}, {QStringLiteral("pid"), QString::number(GetCurrentProcessId())},
                    {QStringLiteral("desktop"), QString::fromWCharArray(desktop)},
                    {QStringLiteral("hwnd"), QString::number(quintptr(window->winId()))},
                    {QStringLiteral("source_epoch"), QString::number(mapper->m_AutomationSourceEpoch)},
                    {QStringLiteral("load_generation"), QString::number(mapper->m_MappingLoadGeneration)},
                    {QStringLiteral("width"), image.pixelSize.width()}, {QStringLiteral("height"), image.pixelSize.height()},
                    {QStringLiteral("device_pixel_ratio"), image.devicePixelRatio}, {QStringLiteral("bytes"), image.png.size()},
                    {QStringLiteral("captured_at_utc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                    {QStringLiteral("format"), QStringLiteral("image/png")}};
                demoFrames->append(meta);
                meta.insert(QStringLiteral("png_base64"), QString::fromLatin1(image.png.toBase64()));
                QSaveFile file(output + QStringLiteral(".frame-") + role);
                const QByteArray bytes = QJsonDocument(meta).toJson();
                return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
            };
            auto *poll = new QTimer(mapper);
            auto stage = QSharedPointer<int>::create(0);
            auto draftStage = QSharedPointer<int>::create(0);
            auto minimizeStage = QSharedPointer<int>::create(0);
            auto waiting = QSharedPointer<bool>::create(false);
            auto originalSettingPage = QSharedPointer<int>::create(-1);
            const QByteArray advancedInputsBefore = advancedGui ? windowInputFingerprint(mapper->m_MappingAdvancedDialog) : QByteArray();
            QObject::connect(poll, &QTimer::timeout, mapper, [=]() {
                if (*waiting) return;
                if (advancedGui) {
                    auto *tabs = mapper->findChild<QTabWidget *>(QStringLiteral("settingTabWidget"));
                    auto *dialog = mapper->m_MappingAdvancedDialog;
                    const auto clickTab = [](QTabWidget *widget, int index) {
                        auto *bar = widget->tabBar();
                        const QPoint point = bar->tabRect(index).center();
                        const QPointF top = bar->mapTo(bar->window(), point), screen = bar->mapToGlobal(point);
                        QMouseEvent press(QEvent::MouseButtonPress, point, top, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QMouseEvent released(QEvent::MouseButtonRelease, point, top, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QCoreApplication::sendEvent(bar, &press); QCoreApplication::sendEvent(bar, &released);
                    };
                    if (*stage == 0 && QFileInfo::exists(output + QStringLiteral(".advanced-open"))) {
                        auto *page = mapper->findChild<QWidget *>(QStringLiteral("mapping"));
                        const int mappingPage = tabs && page ? tabs->indexOf(page) : -1;
                        auto *button = mapper->findChild<QPushButton *>(QStringLiteral("mappingAdvancedSettingButton"));
                        if (!tabs || mappingPage < 0 || !tabs->isTabEnabled(mappingPage) || !button || !dialog || dialog->isVisible()) { finish(false); return; }
                        *originalSettingPage = tabs->currentIndex();
                        clickTab(tabs, mappingPage);
                        if (tabs->currentIndex() != mappingPage || !button->isVisible() || !button->isEnabled()) { finish(false); return; }
                        clickMappingButton(button);
                        *waiting = true;
                        QTimer::singleShot(100, mapper, [=]() {
                            if (!dialog->isVisible() || !frame(mapper, QStringLiteral("mapping_main_gui"))
                                || !frame(dialog, QStringLiteral("mapping_advanced_gui"))) { finish(false); return; }
                            *stage = 1; *waiting = false;
                            QSaveFile file(output + QStringLiteral(".advanced-opened"));
                            const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), true},
                                {QStringLiteral("dialog_active"), dialog->isActiveWindow()}, {QStringLiteral("mapping_page"), mappingPage}}).toJson();
                            if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
                        });
                    } else if (*stage == 1 && QFileInfo::exists(output + QStringLiteral(".advanced-close"))) {
                        QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), released(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
                        QCoreApplication::sendEvent(dialog, &press); QCoreApplication::sendEvent(dialog, &released);
                        if (!tabs || *originalSettingPage < 0 || dialog->isVisible()) { finish(false); return; }
                        clickTab(tabs, *originalSettingPage);
                        QString error;
                        *demoClosed = tabs->currentIndex() == *originalSettingPage
                            && windowInputFingerprint(dialog) == advancedInputsBefore
                            && mapper->collectAutomationSourceSnapshot(error) == *demoSource && error.isEmpty();
                        *stage = 2; poll->stop();
                        QSaveFile file(output + QStringLiteral(".advanced-closed"));
                        const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), *demoClosed},
                            {QStringLiteral("original_page_restored"), tabs->currentIndex() == *originalSettingPage},
                            {QStringLiteral("input_fingerprint_unchanged"), windowInputFingerprint(dialog) == advancedInputsBefore}}).toJson();
                        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
                    }
                    return;
                }
                if (*stage == 0 && QFileInfo::exists(output + QStringLiteral(".capture-main"))) {
                    *waiting = true;
                    QTimer::singleShot(150, mapper, [=]() {
                        if (!frame(mapper, QStringLiteral("main"))) { finish(false); return; }
                        *stage = 1; *waiting = false;
                    });
                } else if (*stage == 1 && QFileInfo::exists(output + QStringLiteral(".capture-item"))) {
                    if (connectionVariant != QStringLiteral("demo_mcp_editor")) {
                        auto *table = mapper->m_KeyMappingDataTable;
                        if (!table || table->rowCount() != 1) { finish(false); return; }
                        auto *view = table->viewport();
                        const QPoint point = table->visualRect(table->model()->index(0, 0)).center();
                        const QPointF top = view->mapTo(view->window(), point), screen = view->mapToGlobal(point);
                        for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease}) {
                            QMouseEvent event(type, point, top, screen, Qt::LeftButton,
                                type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                            QCoreApplication::sendEvent(view, &event);
                        }
                    } else if (!mapper->m_ItemSetupDialog->isVisible()
                        || mapper->m_ItemSetupDialog->testAttribute(Qt::WA_ShowWithoutActivating)) {
                        finish(false); return;
                    }
                    *waiting = true;
                    QTimer::singleShot(150, mapper, [=]() {
                        auto *dialog = mapper->m_ItemSetupDialog;
                        auto *original = dialog->findChild<QLineEdit *>(QStringLiteral("originalKeyLineEdit"));
                        auto *mapping = dialog->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKeyLineEdit"));
                        if (!original || !mapping || original->text() != QStringLiteral("A") || mapping->text() != QStringLiteral("B")
                            || !frame(dialog, QStringLiteral("item_setup"))) { finish(false); return; }
                        *stage = 2; *waiting = false;
                    });
                } else if (*stage >= 2
                    && ((*draftStage == 0 && QFileInfo::exists(output + QStringLiteral(".pending-key-request")))
                        || (*draftStage == 1 && QFileInfo::exists(output + QStringLiteral(".restore-key-request"))))) {
                    auto *edit = mapper->m_ItemSetupDialog->findChild<QLineEdit *>(QStringLiteral("SetupDialog_MappingKeyLineEdit"));
                    if (!edit) { finish(false); return; }
                    const bool restore = *draftStage == 1;
                    QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier),
                        selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
                    QCoreApplication::sendEvent(edit, &select); QCoreApplication::sendEvent(edit, &selected);
                    const QString text = restore ? QStringLiteral("B") : QStringLiteral("C");
                    QKeyEvent press(QEvent::KeyPress, restore ? Qt::Key_B : Qt::Key_C, Qt::ShiftModifier, text),
                        released(QEvent::KeyRelease, restore ? Qt::Key_B : Qt::Key_C, Qt::ShiftModifier, text);
                    QCoreApplication::sendEvent(edit, &press); QCoreApplication::sendEvent(edit, &released);
                    const bool unchanged = QKeyMapper::KeyMappingDataList && QKeyMapper::KeyMappingDataList->size() == 1
                        && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == QStringList{QStringLiteral("B")};
                    if (edit->text() != text || !unchanged) { finish(false); return; }
                    QSaveFile file(output + (restore ? QStringLiteral(".restored-key-applied") : QStringLiteral(".pending-key-applied")));
                    const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("text"), edit->text()},
                        {QStringLiteral("source_unchanged"), unchanged}}).toJson();
                    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) { finish(false); return; }
                    ++*draftStage;
                } else if (*stage == 2
                    && ((*minimizeStage == 0 && QFileInfo::exists(output + QStringLiteral(".minimize-main-request")))
                        || (*minimizeStage == 1 && QFileInfo::exists(output + QStringLiteral(".restore-main-request"))))) {
                    const bool minimize = *minimizeStage == 0;
                    if (minimize) mapper->showMinimized();
                    else mapper->showNormal();
                    *waiting = true;
                    QTimer::singleShot(100, mapper, [=]() {
                        const bool native = IsIconic(reinterpret_cast<HWND>(mapper->internalWinId())) != FALSE;
                        if (mapper->isMinimized() != minimize || native != minimize) { finish(false); return; }
                        QSaveFile file(output + (minimize ? QStringLiteral(".main-minimized") : QStringLiteral(".main-restored")));
                        const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("minimized"), minimize},
                            {QStringLiteral("native_minimized"), native}}).toJson();
                        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) { finish(false); return; }
                        ++*minimizeStage; *waiting = false;
                    });
                } else if (*stage == 2 && QFileInfo::exists(output + QStringLiteral(".capture-close"))) {
                    auto *dialog = mapper->m_ItemSetupDialog;
                    QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), released(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
                    QCoreApplication::sendEvent(dialog, &press); QCoreApplication::sendEvent(dialog, &released);
                    const auto hidden = captureOwnWindow(dialog);
                    *demoClosed = !dialog->isVisible() && hidden.errorCode == QStringLiteral("window_unavailable") && hidden.png.isEmpty();
                    QMetaObject::invokeMethod(QKeyMapper_Worker::getInstance(), [=]() {
                        const auto denied = captureOwnWindow(mapper);
                        demoThreadCheck->storeRelease(denied.errorCode == QStringLiteral("invalid_window_context") && denied.png.isEmpty() ? 1 : 2);
                    }, Qt::QueuedConnection);
                    *stage = 3;
                } else if (*stage == 3 && demoThreadCheck->loadAcquire() != 0) {
                    if (connectionVariant == QStringLiteral("demo_mcp_close")) *stage = 4;
                    else poll->stop();
                    QSaveFile file(output + QStringLiteral(".capture-closed"));
                    const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("hidden_rejected"), *demoClosed},
                        {QStringLiteral("wrong_thread_rejected"), demoThreadCheck->loadAcquire() == 1}}).toJson();
                    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
                }
            });
            poll->start(10);
        }
        auto cleanupEvidence = QSharedPointer<QJsonObject>::create();
        auto cleanupHold = QSharedPointer<QAtomicInt>::create(0);
        auto cleanupCount = QSharedPointer<int>::create(0);
        auto guiLoads = QSharedPointer<int>::create(0);
        const QPointer<QTableWidget> cleanupTable = QKeyMapper::s_KeyMappingTabInfoList.last().KeyMappingDataTable;
        auto restoredTable = QSharedPointer<QPointer<QTableWidget>>::create();
        auto filterBefore = QSharedPointer<FILTERKEYS>::create();
        if (cleanupCase) {
            if (mapper->getEnableSystemFilterKeyChecked() || mapper->getDisableFilterKeyClickSoundOnEnableChecked()
                || !mapper->readWindowsFilterKeys(*filterBefore)) { finish(false); return; }
            auto *worker = QKeyMapper_Worker::getInstance();
            QObject::connect(worker, &QKeyMapper_Worker::setKeyUnHook_Signal, QKeyMapper_Hook_Proc::getInstance(), [=]() {
                if (cleanupHold->loadAcquire() != 0) return;
                const InputProducerWorkItem owner;
                cleanupHold->storeRelease(1);
                QElapsedTimer hold;
                hold.start();
                // Keep one real owner queue callback pending after Worker STOPPED, without system input.
                while (!hold.hasExpired(5000) && !QFileInfo::exists(output + QStringLiteral(".release-cleanup"))) QThread::msleep(10);
                cleanupHold->storeRelease(2);
            }, Qt::QueuedConnection);
            QObject::connect(mapper, &QKeyMapper::mappingCleanupCompleted_Signal, mapper, [=](quint64 operation, bool timedOut) {
                ++*cleanupCount;
                cleanupEvidence->insert(QStringLiteral("operation"), QString::number(operation));
                cleanupEvidence->insert(QStringLiteral("fence"), QString::number(mapper->m_mappingStopFenceGeneration));
                cleanupEvidence->insert(QStringLiteral("timed_out"), timedOut);
                cleanupEvidence->insert(QStringLiteral("completed_basis"), mapper->automationSourceReadBasis());
                if (cleanupReturn) {
                    cleanupEvidence->insert(QStringLiteral("returned_group"), mapper->m_LoadedMappingSettingGroup);
                    cleanupEvidence->insert(QStringLiteral("returned_name"), mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text());
                    cleanupEvidence->insert(QStringLiteral("returned_load"), QString::number(mapper->m_MappingLoadGeneration));
                    *guiLoads = int(mapper->m_MappingLoadGeneration - load);
                    *restoredTable = QKeyMapper::s_KeyMappingTabInfoList.last().KeyMappingDataTable;
                }
            });
            auto *poll = new QTimer(mapper);
            auto stage = QSharedPointer<int>::create(0);
            QObject::connect(poll, &QTimer::timeout, mapper, [=]() {
                auto *button = mapper->findChild<QToolButton *>(QStringLiteral("keymapButton"));
                QString marker;
                if (*stage == 0 && QFileInfo::exists(output + QStringLiteral(".gui-run"))) {
                    if (!button || !button->isEnabled()) { finish(false); return; }
                    clickMappingButton(button);
                    *stage = 1;
                } else if (*stage == 1 && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STARTED) {
                    marker = QStringLiteral(".gui-started");
                    *stage = 2;
                } else if (*stage == 2 && QFileInfo::exists(output + QStringLiteral(".gui-stop"))) {
                    if (cleanupReturn) QkmMappingStopTestAccess::armReturn(mapper);
                    clickMappingButton(button);
                    if (connectionVariant == QStringLiteral("cleanup_timeout")) mapper->m_mappingStopDeadline->start(30);
                    *stage = 3;
                } else if (*stage == 3 && cleanupHold->loadAcquire() == 1
                    && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED
                    && (connectionVariant != QStringLiteral("cleanup_timeout") || mapper->m_mappingStopTimedOut)) {
                    const bool pending = mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_STOPPING
                        && mapper->automationSourceReadBasis().isEmpty() && *cleanupCount == 0
                        && InputProducerWorkItem::outstanding() > 0 && cleanupTable;
                    cleanupEvidence->insert(QStringLiteral("worker_stopped_but_pending"), pending);
                    marker = QStringLiteral(".cleanup-held");
                    *stage = 4;
                    poll->stop();
                }
                if (marker.isEmpty()) return;
                QSaveFile file(output + marker);
                const QByteArray bytes = QJsonDocument(mapper->collectAutomationState()).toJson();
                if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
            });
            poll->start(10);
        }
        auto connectionEvidence = QSharedPointer<QJsonObject>::create();
        if (connectionCase) {
            if (QKeyMapper::s_KeyMappingTabInfoList.size() < 2) { finish(false); return; }
            auto *oldTable = QKeyMapper::s_KeyMappingTabInfoList.last().KeyMappingDataTable;
            QObject::connect(oldTable, &QObject::destroyed, mapper, [=]() {
                QFile ini(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                const bool opened = ini.open(QIODevice::ReadOnly);
                const QByteArray saved = opened ? ini.readAll() : QByteArray();
                const bool diskSaved = saved.contains("[A86Saved]") && saved.contains("SettingSelect=A86Saved");
                QSaveFile marker(output + QStringLiteral(".accepted-reload"));
                const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("disk_saved_before_wait"), diskSaved},
                    {QStringLiteral("stage"), QStringLiteral("reload_after_disk_sync")}}).toJson();
                if (!marker.open(QIODevice::WriteOnly) || marker.write(bytes) != bytes.size() || !marker.commit()) return;
                QElapsedTimer hold;
                hold.start();
                // Bound this owned test window's reload without pumping GUI events or interrupting persistence.
                while (!hold.hasExpired(15000) && !QFileInfo::exists(output + QStringLiteral(".release-reload"))) QThread::msleep(10);
                *connectionEvidence = {{QStringLiteral("disk_saved_before_wait"), diskSaved},
                    {QStringLiteral("hold_ms"), double(hold.elapsed())},
                    {QStringLiteral("release_observed"), QFileInfo::exists(output + QStringLiteral(".release-reload"))}};
            });
        }
        auto guiChecks = QSharedPointer<QJsonArray>::create();
        auto guiSource = QSharedPointer<QJsonObject>::create();
        auto guiDisk = QSharedPointer<QByteArray>::create();
        auto guiName = QSharedPointer<QString>::create();
        auto guiDirty = QSharedPointer<bool>::create(false);
        auto checkedRejection = QSharedPointer<bool>::create(false);
        auto lateGuiDeletion = QSharedPointer<bool>::create(false);
        auto bindingChecks = QSharedPointer<QJsonArray>::create();
        const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
        const bool guiChangeCase = publicApply && (variant == QStringLiteral("stale_name") || variant == QStringLiteral("stale_global"));
        if (guiChangeCase) {
            auto *change = new QTimer(mapper);
            QObject::connect(change, &QTimer::timeout, mapper, [=]() {
                if (!QFileInfo::exists(output + QStringLiteral(".gui-change"))) return;
                change->stop();
                const auto type = [](QLineEdit *editor, const QString &value) {
                    editor->setFocus();
                    QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
                    QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
                    for (const QChar character : value) {
                        QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                        QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
                    }
                };
                bool changed = false;
                if (variant == QStringLiteral("stale_name")) {
                    auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
                    if (editor && editor->isEnabled() && !editor->isReadOnly()) {
                        type(editor, QStringLiteral("Draft99甲"));
                        changed = editor->text() == QStringLiteral("Draft99甲");
                    }
                } else {
                    auto *selector = mapper->findChild<QComboBox *>(QStringLiteral("settingselectComboBox"));
                    const int globalIndex = mapper->m_SettingSelectListWithoutDescription.indexOf(QString::fromLatin1(QKeyMapperConstants::GROUPNAME_GLOBALSETTING));
                    if (selector && selector->isEnabled() && !selector->isEditable() && globalIndex > 0) {
                        const QString display = selector->itemText(globalIndex);
                        clickMappingButton(selector);
                        auto *search = selector->findChild<QLineEdit *>();
                        if (search && search->isVisible() && search->window()->windowType() == Qt::Popup) {
                            type(search, display);
                            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier), entered(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
                            QCoreApplication::sendEvent(search, &enter); QCoreApplication::sendEvent(search, &entered);
                            changed = mapper->m_MappingSourceLoadAccepted
                                && mapper->m_LoadedMappingSettingGroup == QString::fromLatin1(QKeyMapperConstants::GROUPNAME_GLOBALSETTING)
                                && mapper->m_MappingLoadGeneration == load + 1;
                            if (changed) *guiLoads = 1;
                        }
                    }
                }
                QString error;
                *guiSource = mapper->collectAutomationSourceSnapshot(error);
                QFile file(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                changed = changed && error.isEmpty() && !guiSource->isEmpty() && file.open(QIODevice::ReadOnly);
                if (changed) *guiDisk = file.readAll();
                *guiName = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text();
                *guiDirty = mapper->m_SaveSettingDirty;
                guiChecks->append(QJsonObject{{QStringLiteral("check"), QStringLiteral("fixed GUI input changed the real name or selected configuration")}, {QStringLiteral("passed"), changed}});
                QSaveFile acknowledged(output + QStringLiteral(".gui-changed"));
                const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), changed},
                    {QStringLiteral("group"), mapper->m_LoadedMappingSettingGroup}, {QStringLiteral("gui_name"), *guiName},
                    {QStringLiteral("load"), QString::number(mapper->m_MappingLoadGeneration)}}).toJson();
                if (!acknowledged.open(QIODevice::WriteOnly) || acknowledged.write(bytes) != bytes.size() || !acknowledged.commit()) finish(false);
            });
            change->start(20);
        }
        server.setRequestHandler([=](const AutomationRequest &request) {
            ++*calls;
            if (postBinding && bindingChecks->isEmpty()) {
                const MappingChangeOwner owner{mapper->m_McpControlDialog->server().instanceId(), request.pairId, request.permissionEpoch};
                const auto check = [&](bool passed, const char *label) {
                    bindingChecks->append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(label)}, {QStringLiteral("passed"), passed}});
                };
                check(mapper->automationPostChangeSourceBinding({}, owner, 0, -1).isEmpty()
                    && mapper->automationPostChangeSourceBinding(sourceBefore, owner, -1, -1).isEmpty()
                    && mapper->automationPostChangeSourceBinding(sourceBefore, owner, 0, -2).isEmpty(),
                    "invalid snapshots and source indices provide no usable post-change binding");
                check(mapper->automationPostChangeSourceBinding(sourceBefore, owner, 1, -1).isEmpty()
                    && mapper->automationPostChangeSourceBinding(sourceBefore, owner, 0, 0).isEmpty(),
                    "unattached Common backup and absent rows provide no owned-row reference");
                const auto binding = mapper->automationPostChangeSourceBinding(sourceBefore, owner, 0, -1);
                const auto queried = querySourceSnapshot(sourceBefore, owner.instance, owner.pairId, owner.permissionEpoch,
                    {{QStringLiteral("entity"), QStringLiteral("mapping_sources")}});
                check(queried.ok() && !binding.isEmpty() && binding.value(QStringLiteral("source_ref")).isNull()
                    && binding.value(QStringLiteral("source_snapshot")) == queried.page.value(QStringLiteral("source_snapshot")),
                    "empty-source binding uses the existing full owner-bound snapshot without inventing a row");
            }
            if (demoContext && projectionChecks->isEmpty() && request.method == QStringLiteral("qkm_query")
                && request.arguments.value(QStringLiteral("entity")) == QStringLiteral("demo_context")
                && QKeyMapper::KeyMappingDataList->size() == 1 && !mapper->hasOpenMappingEditor()) {
                const auto check = [&](bool passed, const char *label) {
                    projectionChecks->append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(label)}, {QStringLiteral("passed"), passed}});
                };
                const auto candidate = mapper->prepareAutomationSettingSave(request, group);
                const QString baseline = mapper->automationDemoContextFingerprint(candidate);
                check(candidate.ok() && baseline.size() == 64, "live authorized save candidate supplies a non-row context fingerprint");
                if (candidate.ok()) {
                    const auto fullHash = [&] { return mapper->settingSaveValuesFingerprint(candidate.save.target, candidate.save.values,
                        candidate.save.configurationPath, candidate.save.configurationExists, candidate.save.configurationData, QString(64, QLatin1Char('0'))); };
                    const QString before = fullHash();
                    QString error;
                    const auto source = mapper->collectAutomationSourceSnapshot(error);
                    const auto sources = source.value(QStringLiteral("sources")).toArray();
                    const auto rows = sources.isEmpty() ? QJsonArray() : sources.first().toObject().value(QStringLiteral("rows")).toArray();
                    const auto fields = rows.isEmpty() ? QJsonObject() : rows.first().toObject().value(QStringLiteral("fields")).toObject();
                    const QString prefix = group + QLatin1Char('/');
                    bool excluded = error.isEmpty() && fields.size() == 74;
                    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                        auto changed = candidate;
                        changed.save.values.values.insert(prefix + it.key(), QStringLiteral("component row mutation"));
                        excluded = excluded && mapper->automationDemoContextFingerprint(changed) == baseline;
                    }
                    check(excluded, "all 74 independent source-schema row fields are excluded from the non-row projection");
                    auto changed = candidate;
                    changed.save.values.values.insert(prefix + QString::fromLatin1(QKeyMapperConstants::MAPPINGTABLE_TABHOTKEYLIST), QStringLiteral("component tab mutation"));
                    check(mapper->automationDemoContextFingerprint(changed) != baseline, "Tab metadata is retained in the context");
                    changed = candidate; changed.context.insert(QStringLiteral("gui_save_name"), QStringLiteral("component name mutation"));
                    check(mapper->automationDemoContextFingerprint(changed) != baseline, "GUI name changes are detected independently of dirty");
                    changed = candidate; changed.save.configurationData.append("\n; component disk mutation\n");
                    check(mapper->automationDemoContextFingerprint(changed) != baseline, "raw disk bytes remain part of the context");
                    changed = candidate; changed.context.insert(QStringLiteral("pair_id"), QString(32, QLatin1Char('f')));
                    check(mapper->automationDemoContextFingerprint(changed) != baseline, "context is bound to the authenticated pair");
                    changed = candidate; changed.context.insert(QStringLiteral("permission_epoch"), QStringLiteral("999999"));
                    check(mapper->automationDemoContextFingerprint(changed) != baseline, "context is bound to the authorization epoch");
                    changed = candidate;
                    auto snapshot = changed.context.value(QStringLiteral("source_snapshot")).toObject();
                    auto load = snapshot.value(QStringLiteral("mapping_load_context")).toObject();
                    load.insert(QStringLiteral("generation"), QStringLiteral("999999")); snapshot.insert(QStringLiteral("mapping_load_context"), load);
                    changed.context.insert(QStringLiteral("source_snapshot"), snapshot);
                    check(mapper->automationDemoContextFingerprint(changed) != baseline, "load identity remains part of the context");
                    changed = candidate; changed.save.revision.clear();
                    check(mapper->automationDemoContextFingerprint(changed).isEmpty(), "invalid candidates have no usable context fingerprint");
                    check(fullHash() == before, "projection copies never mutate the original full save payload");
                }
            }
            if (publicApply && request.method == QStringLiteral("qkm_preview_changes")
                && request.arguments.value(QStringLiteral("action")) == QStringLiteral("configuration.save")) {
                const auto candidate = mapper->prepareAutomationSettingSave(request, request.arguments.value(QStringLiteral("setting_name")).toString());
                if (candidate.ok()) *expected = candidate;
            }
            mapper->handleAutomationRequest(request);
            if (postBinding && !*lateGuiDeletion && request.method == QStringLiteral("qkm_apply_changes")
                && QFileInfo::exists(output + QStringLiteral(".mutate-after-apply"))) {
                const auto operation = mapper->m_AutomationMappingChanges->operation(
                    {mapper->m_McpControlDialog->server().instanceId(), request.pairId, request.permissionEpoch}, request.arguments.value(QStringLiteral("preview_id")).toString());
                if (operation.value(QStringLiteral("status")) != QStringLiteral("applied")
                    || QKeyMapper::KeyMappingDataList->size() != 1) { finish(false); return; }
                *lateGuiDeletion = true;
                auto *table = mapper->m_KeyMappingDataTable;
                auto *view = table->viewport();
                const QPoint point = table->visualRect(table->model()->index(0, 0)).center();
                const QPointF top = view->mapTo(view->window(), point), screen = view->mapToGlobal(point);
                QMouseEvent click(QEvent::MouseButtonPress, point, top, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QMouseEvent clicked(QEvent::MouseButtonRelease, point, top, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(view, &click); QCoreApplication::sendEvent(view, &clicked);
                QKeyEvent press(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier), released(QEvent::KeyRelease, Qt::Key_Delete, Qt::NoModifier);
                QCoreApplication::sendEvent(table, &press); QCoreApplication::sendEvent(table, &released);
                const bool removed = QKeyMapper::KeyMappingDataList->isEmpty() && table->rowCount() == 0;
                bindingChecks->append(QJsonObject{{QStringLiteral("check"), QStringLiteral("real Qt click and Delete mutate the source after the production apply reply")}, {QStringLiteral("passed"), removed}});
                QSaveFile file(output + QStringLiteral(".mutated-after-apply"));
                const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), removed}}).toJson();
                if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) finish(false);
            }
            if (guiChangeCase && !*checkedRejection && !guiSource->isEmpty()
                && request.method == QStringLiteral("qkm_apply_changes") && mapper->m_AutomationMappingChanges) {
                const auto operation = mapper->m_AutomationMappingChanges->operation(
                    {mapper->m_McpControlDialog->server().instanceId(), request.pairId, request.permissionEpoch},
                    request.arguments.value(QStringLiteral("preview_id")).toString());
                if (operation.value(QStringLiteral("status")) == QStringLiteral("rejected")) {
                    *checkedRejection = true;
                    QFile file(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                    QString error;
                    const bool unchanged = file.open(QIODevice::ReadOnly) && file.readAll() == *guiDisk
                        && mapper->collectAutomationSourceSnapshot(error) == *guiSource && error.isEmpty()
                        && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == *guiName
                        && mapper->m_SaveSettingDirty == *guiDirty;
                    guiChecks->append(QJsonObject{{QStringLiteral("check"), QStringLiteral("stale submission preserves the complete post-GUI source, disk, name and dirty state")}, {QStringLiteral("passed"), unchanged}});
                    guiChecks->append(QJsonObject{{QStringLiteral("check"), QStringLiteral("changed GUI context reports stale_preview")},
                        {QStringLiteral("passed"), operation.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")) == QStringLiteral("stale_preview")}});
                }
            }
        });
        auto *completed = new QTimer(mapper);
        QObject::connect(completed, &QTimer::timeout, mapper, [=]() {
            QFile done(output + QStringLiteral(".done"));
            if (!done.open(QIODevice::ReadOnly)) return;
            completed->stop();
            bool passed = true;
            QJsonArray checks;
            const auto check = [&](bool value, const QString &label) {
                checks.append(QJsonObject{{QStringLiteral("check"), label}, {QStringLiteral("passed"), value}});
                passed = passed && value;
            };
            const auto completion = QJsonDocument::fromJson(done.readAll()).object();
            check(completion.value(QStringLiteral("sdk_passed")).toBool(), QStringLiteral("official SDK exercise completed"));
            check(*calls > 0, QStringLiteral("requests passed through the production business handler"));
            if (cleanupCase) {
                check(cleanupEvidence->value(QStringLiteral("worker_stopped_but_pending")).toBool()
                    && cleanupHold->loadAcquire() == 2 && *cleanupCount == 1
                    && cleanupEvidence->value(QStringLiteral("completed_basis")) == QStringLiteral("completed_cleanup")
                    && cleanupEvidence->value(QStringLiteral("timed_out")).toBool() == (connectionVariant == QStringLiteral("cleanup_timeout")),
                    QStringLiteral("actual GUI stop completes once after its held owner and optional timeout"));
                check(cleanupTable.isNull() && (!cleanupReturn || *restoredTable == mapper->m_KeyMappingDataTable)
                    && mapper->automationSourceReadBasis() == QStringLiteral("completed_cleanup")
                    && SendInputWorkItem::outstanding() == 0 && InputProducerWorkItem::outstanding() == 0 && SendInputTask::poolsFinished(),
                    QStringLiteral("source reload follows complete cleanup and preserves the reusable primary table"));
                if (cleanupReturn) {
                    check(!cleanupTable && *guiLoads == 1
                        && cleanupEvidence->value(QStringLiteral("returned_group")) == QStringLiteral("McpReturn")
                        && cleanupEvidence->value(QStringLiteral("returned_name")) == QStringLiteral("McpReturn")
                        && cleanupEvidence->value(QStringLiteral("returned_load")).toString().toULongLong() == load + 1,
                        QStringLiteral("actual stop restores the expected GUI source before granting completed cleanup"));
                }
                QString error;
                const auto beforeTail = mapper->collectAutomationSourceSnapshot(error);
                mapper->finishMappingStop(cleanupEvidence->value(QStringLiteral("operation")).toString().toULongLong(),
                    cleanupEvidence->value(QStringLiteral("fence")).toString().toULongLong());
                mapper->onMappingStopSendDrain(
                    cleanupEvidence->value(QStringLiteral("fence")).toString().toULongLong(), QStringLiteral("drained"));
                check(error.isEmpty() && mapper->collectAutomationSourceSnapshot(error) == beforeTail && error.isEmpty() && *cleanupCount == 1,
                    QStringLiteral("old stop tail and drain callbacks preserve the rebuilt source"));
                FILTERKEYS filterAfter{};
                check(mapper->readWindowsFilterKeys(filterAfter) && filterAfter.dwFlags == filterBefore->dwFlags
                    && filterAfter.iWaitMSec == filterBefore->iWaitMSec && filterAfter.iDelayMSec == filterBefore->iDelayMSec
                    && filterAfter.iRepeatMSec == filterBefore->iRepeatMSec && filterAfter.iBounceMSec == filterBefore->iBounceMSec,
                    QStringLiteral("GUI run and stop preserve the complete system FilterKeys state"));
            }
            if (connectionCase) {
                check(connectionEvidence->value(QStringLiteral("disk_saved_before_wait")).toBool()
                    && connectionEvidence->value(QStringLiteral("release_observed")).toBool()
                    && connectionEvidence->value(QStringLiteral("hold_ms")).toDouble() > 0
                    && connectionEvidence->value(QStringLiteral("hold_ms")).toDouble() < 16000,
                    QStringLiteral("accepted disk save completes after the bounded controlled reload wait"));
                check(*pairingCount == 1, QStringLiteral("reconnection reuses the approved pairing without another approval"));
            }
            if (completion.value(QStringLiteral("added_mapping")).toBool()) {
                const auto *source = QKeyMapper::KeyMappingDataList;
                check(source && std::any_of(source->cbegin(), source->cend(), [](const MAP_KEYDATA &row) {
                    return row.Original_Key == QStringLiteral("X") && row.Mapping_Keys == QStringList{QStringLiteral("Y")};
                }) && mapper->m_KeyMappingDataTable->rowCount() == source->size(),
                    QStringLiteral("formal added mapping survives reload or cold read in the actual source and GUI table"));
            }
            if (guiChangeCase) {
                check(*checkedRejection && guiChecks->size() == 3, QStringLiteral("real GUI change and stale rejection were both observed"));
                for (const auto &entry : *guiChecks) {
                    checks.append(entry);
                    passed = passed && entry.toObject().value(QStringLiteral("passed")).toBool();
                }
            }
            const int saves = publicApply ? completion.value(QStringLiteral("successful_saves")).toInt(-1) : 0;
            check(saves == 0 || saves == 1, QStringLiteral("fixed SDK scenario reports a bounded save count"));
            const bool reloadFailure = publicApply && qEnvironmentVariable("QKM_CONTEXT_VARIANT") == QStringLiteral("reload_failure");
            if (reloadFailure) {
                check(saves == 0 && completion.value(QStringLiteral("disk_saved")).toBool()
                    && completion.value(QStringLiteral("reload_failed")).toBool(), QStringLiteral("SDK distinguishes a written file from failed reload"));
                check(mapper->m_MappingLoadGeneration == load + 1 && !mapper->m_MappingSourceLoadAccepted
                    && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text().isEmpty(),
                    QStringLiteral("failed reload reports a new rejected load and shared GUI name clearing"));
                QSettings ini(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME), QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(ini);
                bool valuesMatch = expected->ok() && ini.status() == QSettings::NoError;
                for (auto it = expected->save.values.values.begin(); it != expected->save.values.values.end(); ++it)
                    valuesMatch = valuesMatch && ini.contains(it.key()) && ini.value(it.key()) == it.value();
                check(valuesMatch && ini.value(QString::fromLatin1(QKeyMapperConstants::SETTINGSELECT)).toString() == QStringLiteral("A86Saved"),
                    QStringLiteral("complete accepted save remains on disk despite rejected reload"));
                QString error;
                check(mapper->collectAutomationSourceSnapshot(error).isEmpty() && error == QStringLiteral("context_busy")
                    && !QFileInfo::exists(QString::fromLatin1(QKeyMapperConstants::CONFIG_LATEST_FILENAME)),
                    QStringLiteral("failed load provides no usable source references and does not create a latest backup"));
            } else if (saves == 0 && demoCapture) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                QString error;
                check(actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore && mapper->m_SaveSettingDirty
                    && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch > epoch,
                    QStringLiteral("demo mapping is memory-only without INI writes or configuration reload"));
                check(demoFrames->size() == 2 && *demoClosed && demoThreadCheck->loadAcquire() == 1
                    && mapper->collectAutomationSourceSnapshot(error) == *demoSource && error.isEmpty(),
                    QStringLiteral("real own-window captures and GUI close preserve the actual scene and reject stale or cross-thread captures"));
                check(mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
                    && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED
                    && !QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved(),
                    QStringLiteral("demo capture never starts mapping or observes a runtime input admission"));
            } else if (saves == 0 && deletionCase && connectionVariant != QStringLiteral("delete_read")) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                QString error;
                const auto source = mapper->collectAutomationSourceSnapshot(error);
                auto sources = sourceBefore.value(QStringLiteral("sources")).toArray();
                const int target = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
                auto expected = sources.at(target).toObject();
                auto rows = expected.value(QStringLiteral("rows")).toArray();
                if (connectionVariant == QStringLiteral("delete_common_first") || connectionVariant == QStringLiteral("delete_stale")) rows.removeAt(0);
                else rows = QJsonArray();
                expected.insert(QStringLiteral("rows"), rows); sources.replace(target, expected);
                check(error.isEmpty() && source.value(QStringLiteral("sources")).toArray() == sources,
                    QStringLiteral("deletion leaves the exact independent full source rows and all other source metadata intact"));
                check(actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore && mapper->m_SaveSettingDirty
                    && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch + 1
                    && mapper->m_LoadedMappingSettingGroup == group,
                    QStringLiteral("exactly one deletion changes only memory and source epoch without saving or loading"));
                check(!mapper->m_ItemSetupDialog->isVisible() && mapper->m_KeyMappingDataTable->rowCount() == rows.size()
                    && (rows.isEmpty() ? mapper->m_KeyMappingDataTable->currentRow() == -1 : mapper->m_KeyMappingDataTable->currentRow() == 0),
                    QStringLiteral("original GUI refresh has the expected nearest remaining row and no open editor"));
                check(mapper->automationSourceReadBasis() == QStringLiteral("pristine_idle")
                    && !QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved(),
                    QStringLiteral("deletion never starts mapping or accepts runtime input"));
                check(mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
                    QStringLiteral("deletion leaves the actual GUI save name unchanged"));
            } else if (saves == 0 && postBinding) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                QString error;
                const auto source = mapper->collectAutomationSourceSnapshot(error);
                check(actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore && error.isEmpty()
                    && source.value(QStringLiteral("sources")) == sourceBefore.value(QStringLiteral("sources")),
                    QStringLiteral("post-change binding scenarios restore every source field and preserve the INI"));
                check(*lateGuiDeletion && mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load
                    && mapper->m_AutomationSourceEpoch == epoch + 4
                    && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
                    QStringLiteral("two MCP additions, one MCP deletion and one GUI deletion retain the original load and name"));
                check(!mapper->m_ItemSetupDialog->isVisible() && mapper->m_KeyMappingDataTable->rowCount() == 0
                    && mapper->automationSourceReadBasis() == QStringLiteral("pristine_idle")
                    && !QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved(),
                    QStringLiteral("binding and stale-reference checks leave the editor closed without mapping input"));
                check(bindingChecks->size() == 4, QStringLiteral("binding bounds and the post-reply GUI mutation were exercised"));
                for (const auto &entry : *bindingChecks) {
                    checks.append(entry); passed = passed && entry.toObject().value(QStringLiteral("passed")).toBool();
                }
            } else if (saves == 0 && (advancedGui || settingsNoShow)) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                QString error;
                const auto source = mapper->collectAutomationSourceSnapshot(error);
                check(actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore && error.isEmpty()
                    && source.value(QStringLiteral("sources")) == sourceBefore.value(QStringLiteral("sources")),
                    QStringLiteral("original advanced GUI display and the owned scene cleanup restore all sources without INI writes"));
                check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch + 2
                    && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
                    QStringLiteral("only the formal addition and deletion change source identity; load and GUI name remain"));
                check((settingsNoShow ? demoFrames->isEmpty() : demoFrames->size() == 2 && *demoClosed) && !mapper->m_MappingAdvancedDialog->isVisible()
                    && !mapper->m_ItemSetupDialog->isVisible() && mapper->m_KeyMappingDataTable->rowCount() == 0
                    && mapper->automationSourceReadBasis() == QStringLiteral("pristine_idle")
                    && !QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved(),
                    settingsNoShow ? QStringLiteral("denied window requests leave no editor and never start mapping")
                                   : QStringLiteral("original GUI click, capture, Escape and page restore preserve input values and never start mapping"));
                if (settingsWindow) {
                    check(settingsChecks->size() == 5 && mapper->m_MappingAdvancedDialog->automationEditorFingerprint() == settingsFingerprint
                        && mapper->findChild<QTabWidget *>(QStringLiteral("settingTabWidget"))->currentIndex() == settingsPageBefore,
                        QStringLiteral("owned settings cycles preserve the complete input baseline and original main settings page"));
                    for (const auto &entry : *settingsChecks) {
                        checks.append(entry); passed = passed && entry.toObject().value(QStringLiteral("passed")).toBool();
                    }
                }
            } else if (saves == 0 && demoSequence) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                QString error;
                const auto source = mapper->collectAutomationSourceSnapshot(error);
                check(completion.value(QStringLiteral("scenes")).toInt() == 2
                    && actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore && error.isEmpty()
                    && source.value(QStringLiteral("sources")) == sourceBefore.value(QStringLiteral("sources")),
                    QStringLiteral("two formal serial scenes restore every source field and preserve the original INI"));
                check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch + 4
                    && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
                    QStringLiteral("two owned additions and deletions retain dirty, GUI name and the original load"));
                check(!mapper->m_ItemSetupDialog->isVisible() && mapper->m_KeyMappingDataTable->rowCount() == 0
                    && mapper->automationSourceReadBasis() == QStringLiteral("pristine_idle")
                    && !QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved(),
                    QStringLiteral("serial native captures finish with no editor, mapping start or runtime input admission"));
            } else if (saves == 0 && demoContext) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                QString error;
                const auto source = mapper->collectAutomationSourceSnapshot(error);
                check(actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore && error.isEmpty()
                    && source.value(QStringLiteral("sources")) == sourceBefore.value(QStringLiteral("sources")),
                    QStringLiteral("formal add and delete restore every source field without changing the INI"));
                check(mapper->m_SaveSettingDirty && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch + 2
                    && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
                    QStringLiteral("only two source mutations occur while GUI name is restored and dirty is retained"));
                check(!mapper->m_ItemSetupDialog->isVisible() && mapper->m_KeyMappingDataTable->rowCount() == 0
                    && mapper->automationSourceReadBasis() == QStringLiteral("pristine_idle")
                    && !QKeyMapper_Worker::s_SourceReadAccess.runtimeObserved(),
                    QStringLiteral("context checks never start mapping and leave the real editor closed"));
                check(projectionChecks->size() == 10, QStringLiteral("all independent projection component checks were exercised"));
                for (const auto &entry : *projectionChecks) {
                    checks.append(entry); passed = passed && entry.toObject().value(QStringLiteral("passed")).toBool();
                }
            } else if (saves == 0) {
                QFile actual(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME));
                check(actual.open(QIODevice::ReadOnly) && actual.readAll() == diskBefore, QStringLiteral("read-only SDK scenario preserves complete INI bytes"));
                check(mapper->m_SaveSettingDirty == dirty, QStringLiteral("read-only SDK scenario preserves dirty state"));
                check(mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch
                    && mapper->m_LoadedMappingSettingGroup == group, QStringLiteral("read-only SDK scenario preserves load and source identity"));
                check(mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
                    QStringLiteral("read-only SDK scenario preserves GUI name text"));
                QString error;
                check(mapper->collectAutomationSourceSnapshot(error) == sourceBefore && error.isEmpty(),
                    QStringLiteral("read-only SDK scenario preserves complete source and derived state"));
            } else {
                const QString target = completion.value(QStringLiteral("target")).toString();
                check(expected->ok() && expected->save.target.settingName == target
                    && mapper->m_LoadedMappingSettingGroup == target && mapper->m_MappingSourceLoadAccepted,
                    QStringLiteral("formal save reloads the exact independently prepared explicit target"));
                check(mapper->m_MappingLoadGeneration == load + 1 + *guiLoads && mapper->m_AutomationSourceEpoch > epoch,
                    QStringLiteral("formal save and replay produce exactly one source reload"));
                check(!mapper->m_SaveSettingDirty && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text()
                    == expected->scope.value(QStringLiteral("gui_save_name")).toObject().value(QStringLiteral("on_success")).toString(),
                    QStringLiteral("formal save uses shared dirty clearing and declared GUI name effects"));
                QSettings ini(QString::fromLatin1(QKeyMapperConstants::CONFIG_FILENAME), QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(ini);
                bool valuesMatch = expected->ok() && ini.status() == QSettings::NoError;
                for (auto it = expected->save.values.values.begin(); it != expected->save.values.values.end(); ++it)
                    valuesMatch = valuesMatch && ini.contains(it.key()) && ini.value(it.key()) == it.value();
                check(valuesMatch, QStringLiteral("formal save persists every independently prepared target and shared value"));
            }
            for (const auto &entry : *demoModeChecks) {
                checks.append(entry);
                passed = passed && entry.toObject().value(QStringLiteral("passed")).toBool();
            }
            result->settingsGeneralEvidence = {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
                {QStringLiteral("formal_mcp_save_preview"), !demoCapture && !deletionCase && !demoReadiness && !demoContext && !demoContextRead
                    && !postBinding && !postBindingRead && !demoSequence && !demoSequenceRead && !advancedGui && !settingsNoShow},
                {QStringLiteral("formal_mcp_settings_window"), settingsWindow || settingsNoShow},
                {QStringLiteral("advanced_gui_baseline"), advancedGui},
                {QStringLiteral("formal_mcp_serial_demo"), demoSequence || demoSequenceRead},
                {QStringLiteral("formal_mcp_post_binding"), postBinding || postBindingRead},
                {QStringLiteral("formal_mcp_demo_preflight"), demoReadiness},
                {QStringLiteral("formal_mcp_demo_context"), demoContext || demoContextRead},
                {QStringLiteral("formal_mcp_save"), publicApply && (saves == 1 || reloadFailure)},
                {QStringLiteral("formal_mcp_delete"), deletionCase && connectionVariant != QStringLiteral("delete_read")
                    && connectionVariant != QStringLiteral("delete_stale")},
                {QStringLiteral("formal_mcp_scene_creation"), demoCapture && completion.value(QStringLiteral("sdk_passed")).toBool()},
                {QStringLiteral("handler_calls"), *calls}, {QStringLiteral("saved"), saves == 1 || reloadFailure},
                {QStringLiteral("connection_recovery"), *connectionEvidence}, {QStringLiteral("pairing_requests"), *pairingCount},
                {QStringLiteral("cleanup_save"), *cleanupEvidence},
                {QStringLiteral("demo_frames"), *demoFrames},
                {QStringLiteral("system_input"), false}};
            finish(passed);
        });
        completed->start(20);
    }
    if (!server.enable()) { finish(false); return; }
    QSaveFile ready(output + QStringLiteral(".ready"));
    const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("discovery"), server.discoveryPath()},
        {QStringLiteral("instance"), server.instanceId()}}).toJson();
    if (!ready.open(QIODevice::WriteOnly) || ready.write(bytes) != bytes.size() || !ready.commit()) { finish(false); return; }
    QTimer::singleShot(publicPreview ? 90000 : 45000, QCoreApplication::instance(), [] { finish(false); });
}

QJsonObject QkmMappingAdditionTestAccess::saveExecution(QKeyMapper *mapper, const QkmAutomation::AutomationRequest &request)
{
    using namespace QkmAutomation;
    using namespace QKeyMapperConstants;
    using Failure = QKeyMapper::SettingSaveResult::Failure;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *label) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(label)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_CONTEXT_VARIANT");
    const bool global = variant == QStringLiteral("global");
    const QString target = global ? QString::fromLatin1(GROUPNAME_GLOBALSETTING)
        : variant == QStringLiteral("new") ? QStringLiteral("A86Saved")
        : variant == QStringLiteral("overwrite") ? QStringLiteral("Existing82") : QStringLiteral("Payload82Seed");
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    const auto load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
    const bool dirty = mapper->m_SaveSettingDirty;
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    if (!name || before.isEmpty()) return {{QStringLiteral("passed"), false}};
    const QString oldName = name->text();
    QString sourceError;
    const auto sourceBefore = mapper->collectAutomationSourceSnapshot(sourceError);
    const auto candidate = mapper->prepareAutomationSettingSave(request, target);
    const ConfigurationSaveBinding binding{candidate.save.target.settingName, candidate.save.revision,
        candidate.context, candidate.scope, candidate.expiresAt};
    QString error;
    const auto execute = [&](const ConfigurationSaveBinding &value, bool scope, bool overwrite) {
        return mapper->executeAutomationSettingSave(request, value, scope, overwrite, error);
    };
    if (variant == QStringLiteral("read")) {
        const auto denied = execute(binding, true, true);
        check(!candidate.ok() && denied.failure == Failure::StateRejected && error == QStringLiteral("not_authorized")
            && !denied.diskSaved && !denied.reloaded, "read-only request cannot execute even an invalid save binding");
    } else {
        check(candidate.ok() && sourceError.isEmpty() && !sourceBefore.isEmpty(), "live configured request supplies a complete metadata-only save binding");
        if (!candidate.ok()) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
        const auto refused = [&](const ConfigurationSaveBinding &value, bool scope, bool overwrite, const QString &code) {
            const auto result = execute(value, scope, overwrite);
            return result.failure == Failure::StateRejected && !result.diskSaved && !result.reloaded && error == code;
        };
        check(refused(binding, false, true, QStringLiteral("confirmation_required")), "coordinator requires confirmation of the complete save scope");
        if (candidate.save.target.requiresOverwriteConfirmation)
            check(refused(binding, true, false, QStringLiteral("confirmation_required")), "overwrite consent remains separate from full-scope consent");
        auto changed = binding;
        changed.expiresAt = QDeadlineTimer();
        check(refused(changed, true, true, QStringLiteral("preview_expired")), "expired metadata is rejected before persistence");
        changed.expiresAt = QDeadlineTimer(QDeadlineTimer::Forever);
        check(refused(changed, true, true, QStringLiteral("stale_preview")), "unbounded metadata cannot authorize a commit");
        changed = binding; changed.revision = QString(64, QLatin1Char('f'));
        check(refused(changed, true, true, QStringLiteral("stale_preview")), "different complete revision cannot reach persistence");
        auto stale = request; ++stale.permissionEpoch;
        const auto denied = mapper->executeAutomationSettingSave(stale, binding, true, true, error);
        check(denied.failure == Failure::StateRejected && !denied.diskSaved && error == QStringLiteral("not_authorized"),
            "stale authority cannot enter the coordinator");
        {
            const InputProducerWorkItem producer;
            const auto busy = execute(binding, true, true);
            check(busy.failure == Failure::StateRejected && !busy.diskSaved && !busy.reloaded,
                "a live producer scope prevents the destructive save even with stopped worker state");
        }
        int admissionCalls = 0;
        const auto late = mapper->savePreparedSettingWithResult(candidate.save, false, [&] { ++admissionCalls; return false; });
        check(admissionCalls == 1 && late.failure == Failure::StateRejected && !late.diskSaved,
            "final admission runs once after file and shared-cache checks and can reject without mutation");
    }
    QString afterError;
    check(disk() == before && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch
        && mapper->m_SaveSettingDirty == dirty && name->text() == oldName
        && mapper->collectAutomationSourceSnapshot(afterError) == sourceBefore && afterError.isEmpty(),
        "all rejected executions preserve full INI, source identity, complete source, name and dirty state");
    if (variant != QStringLiteral("read")) {
        if (QKeyMapper::s_KeyMappingTabInfoList.size() < 2) return {{QStringLiteral("passed"), false}};
        bool destructionObserved = false, fenceHeld = false;
        auto *oldTable = QKeyMapper::s_KeyMappingTabInfoList.last().KeyMappingDataTable;
        const auto connection = QObject::connect(oldTable, &QObject::destroyed, mapper, [&] {
            destructionObserved = true;
            auto *probe = QThread::create([&] {
                auto &mutex = QKeyMapper_Worker::s_SourceReadAccess.mutex();
                fenceHeld = !mutex.tryLock();
                if (!fenceHeld) mutex.unlock();
            });
            probe->start(); probe->wait(); delete probe;
        });
        const auto outcome = execute(binding, true, true);
        QObject::disconnect(connection);
        check(error.isEmpty() && outcome.failure == Failure::None && outcome.settingName == target
            && outcome.diskSaved && outcome.reloaded && outcome.backupAttempted && outcome.backupSucceeded,
            "coordinated explicit save reports successful disk, reload and backup phases");
        check(destructionObserved && fenceHeld, "actual old source-table destruction occurs while the runtime-admission mutex is held");
        check(mapper->m_MappingLoadGeneration == load + 1 && mapper->m_AutomationSourceEpoch > epoch
            && mapper->m_MappingSourceLoadAccepted && mapper->m_LoadedMappingSettingGroup == target
            && !mapper->m_SaveSettingDirty, "successful reload replaces source identity and clears dirty through the shared GUI finalizer");
        QSettings saved(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(saved);
        bool valuesMatch = saved.status() == QSettings::NoError;
        for (auto it = candidate.save.values.values.begin(); it != candidate.save.values.values.end(); ++it)
            valuesMatch = valuesMatch && saved.contains(it.key()) && saved.value(it.key()) == it.value();
        check(valuesMatch && saved.value(SETTINGSELECT).toString() == target, "all prepared full-scope values and the explicit startup target are persisted");
        QFile latest(QString::fromLatin1(CONFIG_LATEST_FILENAME));
        check(latest.open(QIODevice::ReadOnly) && latest.readAll() == disk(), "coordinator retains the exact latest backup");
        const auto runtime = QKeyMapper_Worker::s_SourceReadAccess.runtimeRevision();
        QKeyMapper_Worker::s_SourceReadAccess.observeRuntimeLifecycle();
        check(QKeyMapper_Worker::s_SourceReadAccess.runtimeRevision() == runtime + 1 && mapper->automationSourceReadBasis().isEmpty(),
            "source mutex is released after execution and new runtime admission invalidates the former read permit");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("private_save_coordinator"), true}, {QStringLiteral("formal_mcp_save"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::saveContext(QKeyMapper *mapper, const QkmAutomation::AutomationRequest &request)
{
    using namespace QKeyMapperConstants;
    using namespace QkmAutomation;
    bool passed = true;
    QJsonArray checks;
    QJsonArray cacheObservations;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (qEnvironmentVariable("QKM_CONTEXT_VARIANT") == QStringLiteral("configure_saved")) {
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!save || !save->isEnabled()) return {{QStringLiteral("passed"), false}};
        const auto generation = mapper->m_MappingLoadGeneration;
        clickMappingButton(save);
        check(mapper->m_MappingLoadGeneration == generation + 1 && mapper->m_MappingSourceLoadAccepted
            && !mapper->m_SaveSettingDirty && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Payload82Seed"),
            "an actual GUI Save establishes the post-save cache case before candidate observation");
    }
    QFile ini(QString::fromLatin1(CONFIG_FILENAME));
    if (!ini.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    const QByteArray bytes = ini.readAll(); ini.close();
    const bool dirty = mapper->m_SaveSettingDirty;
    const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
    const QString name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text();
    const auto prepare = [&](const QString &target) { return mapper->prepareAutomationSettingSave(request, target); };
    const auto binding = [](const QKeyMapper::AutomationSettingSavePreparation &value) {
        return ConfigurationSaveBinding{value.save.target.settingName, value.save.revision, value.context, value.scope, value.expiresAt};
    };
    const bool globalSource = qEnvironmentVariable("QKM_CONTEXT_VARIANT") == QStringLiteral("global");
    const QString selectedGroup = globalSource ? QString::fromLatin1(GROUPNAME_GLOBALSETTING) : QStringLiteral("Payload82Seed");
    const auto candidate = prepare(selectedGroup);
    if (qEnvironmentVariable("QKM_CONTEXT_VARIANT") == QStringLiteral("read")) {
        check(mapper->m_McpControlDialog->server().isRequestCurrent(request) && request.scopes == Read,
            "read-only fixture is a live authenticated request");
        check(!candidate.ok() && candidate.errorCode == QStringLiteral("not_authorized") && candidate.context.isEmpty() && candidate.scope.isEmpty()
            && candidate.save.values.values.isEmpty() && candidate.save.revision.isEmpty(),
            "real read-only permission cannot prepare a save or receive its payload");
        const auto denied = mapper->revalidateAutomationSettingSave(request, binding(candidate), true, true);
        check(!denied.ok() && denied.errorCode == QStringLiteral("not_authorized") && denied.context.isEmpty()
            && denied.scope.isEmpty() && denied.save.values.values.isEmpty(), "read-only permission cannot approve save revalidation");
    } else {
        check(candidate.ok() && candidate.save.target.settingName == selectedGroup,
            "live authenticated configure request prepares the explicitly selected target");
        QString sourceError;
        const auto source = querySourceSnapshot(mapper->collectAutomationSourceSnapshot(sourceError),
            mapper->m_McpControlDialog->server().instanceId(), request.pairId, request.permissionEpoch,
            {{QStringLiteral("entity"), QStringLiteral("mapping_sources")}, {QStringLiteral("limit"), 1}});
        check(sourceError.isEmpty() && source.ok() && candidate.context.value(QStringLiteral("source_snapshot"))
            == source.page.value(QStringLiteral("source_snapshot")), "candidate uses the real complete authenticated source revision");
        check(candidate.context.value(QStringLiteral("pair_id")).toString() == request.pairId
            && candidate.context.value(QStringLiteral("permission_epoch")).toString() == QString::number(request.permissionEpoch)
            && candidate.context.value(QStringLiteral("runtime_revision")).toString() == QString::number(QKeyMapper_Worker::s_SourceReadAccess.runtimeRevision()),
            "pair, permission epoch and runtime lifecycle come from the current request and product");
        const auto repeated = prepare(selectedGroup);
        check(repeated.ok() && repeated.context == candidate.context && repeated.save.revision == candidate.save.revision,
            "unchanged live context and disk produce a repeatable typed candidate");
        const auto fresh = prepare(QStringLiteral("Context87New"));
        check(globalSource ? !fresh.ok() && fresh.errorCode == QStringLiteral("invalid_target")
            : fresh.ok() && fresh.save.target.createNewSetting && fresh.save.values.appendSettingOrder
                && fresh.save.revision != candidate.save.revision,
            "explicit new destination is described for profiles and cannot silently redirect a global source");
        const auto existing = prepare(QStringLiteral("Existing82"));
        check(globalSource ? !existing.ok() && existing.errorCode == QStringLiteral("invalid_target")
            : existing.ok() && existing.save.target.requiresOverwriteConfirmation && !existing.save.target.createNewSetting,
            "explicit existing destination retains overwrite intent or rejects global redirection");
        const auto revalidate = [&](const QKeyMapper::AutomationSettingSavePreparation &value, bool scope, bool overwrite) {
            return mapper->revalidateAutomationSettingSave(request, binding(value), scope, overwrite);
        };
        const auto noScope = revalidate(candidate, false, true);
        check(!noScope.ok() && noScope.errorCode == QStringLiteral("confirmation_required") && noScope.context.isEmpty()
            && noScope.scope.isEmpty() && noScope.save.values.values.isEmpty(),
            "full-save scope consent is mandatory even when overwrite was confirmed");
        const auto accepted = revalidate(candidate, true, false);
        check(accepted.ok() && accepted.context == candidate.context && accepted.scope == candidate.scope
            && accepted.save.revision == candidate.save.revision && accepted.expiresAt == candidate.expiresAt
            && candidate.expiresAt.remainingTime() > 0 && candidate.expiresAt.remainingTime() <= MappingChangeStore::PreviewTtlMs,
            "unchanged authorized candidate revalidates without renewing its original monotonic expiry");
        auto altered = candidate;
        altered.expiresAt = QDeadlineTimer();
        const auto expired = revalidate(altered, true, true);
        check(!expired.ok() && expired.errorCode == QStringLiteral("preview_expired") && expired.scope.isEmpty()
            && expired.save.values.values.isEmpty(), "an expired candidate returns no executable payload");
        altered.expiresAt = QDeadlineTimer(QDeadlineTimer::Forever);
        const auto unbounded = revalidate(altered, true, true);
        check(!unbounded.ok() && unbounded.errorCode == QStringLiteral("stale_preview"), "an unbounded candidate deadline is invalid");
        altered = candidate;
        altered.save.revision = QString(64, QLatin1Char('f'));
        const auto wrongRevision = revalidate(altered, true, true);
        check(!wrongRevision.ok() && wrongRevision.errorCode == QStringLiteral("stale_preview") && wrongRevision.scope.isEmpty(),
            "revalidation refuses a candidate with a different complete revision");
        altered = candidate;
        altered.scope.insert(QStringLiteral("draft_policy"), QStringLiteral("only_one_row"));
        const auto wrongScope = revalidate(altered, true, true);
        check(!wrongScope.ok() && wrongScope.errorCode == QStringLiteral("stale_preview") && wrongScope.save.values.values.isEmpty(),
            "narrowing the stored full-save scope cannot approve a larger actual save");
        altered = candidate;
        altered.save.values.values.insert(QStringLiteral("Injected93/value"), QStringLiteral("untrusted old payload"));
        const auto recollected = revalidate(altered, true, false);
        check(recollected.ok() && !recollected.save.values.values.contains(QStringLiteral("Injected93/value"))
            && recollected.save.revision == candidate.save.revision,
            "only newly collected typed values are returned, never caller-held old payload values");
        if (!globalSource) {
            const auto noOverwrite = revalidate(existing, true, false);
            const auto overwrite = revalidate(existing, true, true);
            check(!noOverwrite.ok() && noOverwrite.errorCode == QStringLiteral("confirmation_required") && noOverwrite.scope.isEmpty()
                && overwrite.ok() && overwrite.expiresAt == existing.expiresAt,
                "existing destination requires separate overwrite consent after fresh target analysis");
            altered = existing;
            altered.save.target.requiresOverwriteConfirmation = false;
            const auto suppressed = revalidate(altered, true, false);
            check(!suppressed.ok() && suppressed.errorCode == QStringLiteral("confirmation_required"),
                "clearing an old overwrite flag cannot suppress the freshly analyzed overwrite requirement");
            const auto newTarget = revalidate(fresh, true, false);
            check(newTarget.ok() && newTarget.save.target.settingName == QStringLiteral("Context87New")
                && newTarget.expiresAt == fresh.expiresAt, "new explicit destination retains its own identity and original expiry");
        }
        {
            using Error = QKeyMapper::SettingSavePreparation::Error;
            const QString path = QFileInfo(QString::fromLatin1(CONFIG_FILENAME)).absoluteFilePath();
            const QString other = path + QStringLiteral(".unused-cache90");
            QSettings unrelated(other, QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(unrelated);
            check(mapper->compareSettingSaveCache(unrelated, candidate.save) == Error::InvalidPreparation
                && !QFileInfo::exists(other), "cache comparison refuses another file without creating it");
            const auto unchangedDisk = [&]() { QFile current(path); return current.open(QIODevice::ReadOnly) && current.readAll() == bytes; };
            {
                QSettings pending(path, QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(pending);
                const QString extra = QStringLiteral("Unrelated90/pending"), huge = QStringLiteral("Unrelated90/large");
                const QString rowKey = selectedGroup + QLatin1Char('/') + KEYMAPDATA_ORIGINALKEYS;
                if (pending.contains(extra) || pending.contains(huge) || !pending.contains(rowKey)
                    || !pending.contains(STARTUP_MINIMIZED)) return {{QStringLiteral("passed"), false}};
                const auto originalRow = pending.value(rowKey), originalScalar = pending.value(STARTUP_MINIMIZED);
                const auto observe = [&](const QString &label, const QKeyMapper::AutomationSettingSavePreparation &value) {
                    cacheObservations.append(QJsonObject{{QStringLiteral("label"), label},
                        {QStringLiteral("ok"), value.ok()}, {QStringLiteral("error_code"), value.errorCode},
                        {QStringLiteral("preparation_error"), int(value.save.error)},
                        {QStringLiteral("disk_unchanged"), unchangedDisk()}});
                };
                pending.setValue(extra, QStringLiteral("uncommitted"));
                auto retainedReader = std::move(mapper->m_AutomationSettingsReader);
                const auto unavailable = prepare(selectedGroup);
                mapper->m_AutomationSettingsReader = std::move(retainedReader);
                check(!unavailable.ok() && unavailable.errorCode == QStringLiteral("context_busy")
                    && unavailable.save.values.values.isEmpty() && unavailable.scope.isEmpty() && unchangedDisk(),
                    "candidate cannot create a real-INI observer when the existing observer is unavailable");
                const auto extraCandidate = prepare(selectedGroup);
                observe(QStringLiteral("extra"), extraCandidate);
                check(!extraCandidate.ok() && extraCandidate.save.error == Error::CacheContentChanged
                    && extraCandidate.save.values.values.isEmpty() && extraCandidate.scope.isEmpty() && unchangedDisk()
                    && pending.value(extra).toString() == QStringLiteral("uncommitted"),
                    "an unrelated pending group is rejected without flushing or consuming the original shared cache");
                const auto pendingRecheck = revalidate(candidate, true, true);
                check(!pendingRecheck.ok() && pendingRecheck.save.error == Error::CacheContentChanged
                    && pendingRecheck.scope.isEmpty() && pendingRecheck.save.values.values.isEmpty() && unchangedDisk(),
                    "commit revalidation also refuses shared pending content without flushing the real INI");
                pending.remove(extra);
                pending.setValue(rowKey, QStringLiteral("PENDING_CACHE90"));
                const auto rowCandidate = prepare(selectedGroup);
                observe(QStringLiteral("row"), rowCandidate);
                check(!rowCandidate.ok() && rowCandidate.save.error == Error::CacheContentChanged
                    && rowCandidate.save.revision.isEmpty() && rowCandidate.scope.isEmpty() && unchangedDisk(),
                    "pending target values cannot be silently merged into the disk-bound candidate");
                pending.setValue(rowKey, originalRow);
                pending.remove(STARTUP_MINIMIZED);
                const auto removedCandidate = prepare(selectedGroup);
                observe(QStringLiteral("removed"), removedCandidate);
                check(!removedCandidate.ok() && removedCandidate.save.error == Error::CacheContentChanged && unchangedDisk(),
                    "a pending removal also invalidates the full cache comparison without disk writes");
                pending.setValue(STARTUP_MINIMIZED, originalScalar.toBool());
                const auto equivalent = prepare(selectedGroup);
                observe(QStringLiteral("equivalent_bool"), equivalent);
                check(pending.value(STARTUP_MINIMIZED).userType() == QVariant(false).userType()
                    && equivalent.ok() && equivalent.save.revision == candidate.save.revision && unchangedDisk(),
                    "native cached bool and identical Qt INI representation do not cause a false pending-content refusal");
                pending.setValue(huge, QString(QkmAutomation::MaxSourceSnapshotBytes + 1, QLatin1Char('x')));
                const auto oversized = prepare(selectedGroup);
                observe(QStringLiteral("oversized"), oversized);
                check(!oversized.ok() && oversized.save.error == Error::FileTooLarge && oversized.scope.isEmpty()
                    && oversized.save.values.values.isEmpty() && unchangedDisk(),
                    "oversized canonical cache projection is bounded and cannot write the actual INI");
                pending.remove(huge);
                pending.setValue(STARTUP_MINIMIZED, originalScalar);
                pending.sync();
                check(pending.status() == QSettings::NoError, "fixture restores and synchronizes only its synthetic pending changes");
            }
            QSaveFile restore(path);
            if (!restore.open(QIODevice::WriteOnly) || restore.write(bytes) != bytes.size() || !restore.commit())
                return {{QStringLiteral("passed"), false}};
            const auto recovered = prepare(selectedGroup);
            check(recovered.ok() && recovered.save.revision == candidate.save.revision && recovered.scope == candidate.scope
                && unchangedDisk(), "restored original cache and raw bytes recover exactly the prior candidate and scope");
            const QByteArray changedBytes = bytes + QByteArray("\n; save93 different raw disk revision\n");
            QSaveFile changedDisk(path);
            if (!changedDisk.open(QIODevice::WriteOnly) || changedDisk.write(changedBytes) != changedBytes.size() || !changedDisk.commit())
                return {{QStringLiteral("passed"), false}};
            const auto diskRecheck = revalidate(candidate, true, true);
            QFile observedDisk(path);
            const bool keptChangedBytes = observedDisk.open(QIODevice::ReadOnly) && observedDisk.readAll() == changedBytes;
            observedDisk.close();
            QSaveFile restoreDisk(path);
            if (!restoreDisk.open(QIODevice::WriteOnly) || restoreDisk.write(bytes) != bytes.size() || !restoreDisk.commit())
                return {{QStringLiteral("passed"), false}};
            check(!diskRecheck.ok() && diskRecheck.errorCode == QStringLiteral("stale_preview") && diskRecheck.scope.isEmpty()
                && diskRecheck.save.values.values.isEmpty() && keptChangedBytes && unchangedDisk(),
                "a raw disk revision change invalidates confirmation without committing or replacing that file");
            QTemporaryFile malformed(QDir::tempPath() + QStringLiteral("/QKeyMapper-reader90-XXXXXX.ini"));
            if (!malformed.open() || malformed.write("[Broken\nvalue=1\n") != 16 || !malformed.flush())
                return {{QStringLiteral("passed"), false}};
            malformed.close();
            auto invalidReader = std::make_unique<QSettings>(malformed.fileName(), QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(*invalidReader);
            (void)invalidReader->allKeys();
            check(invalidReader->status() == QSettings::FormatError, "the observer-recovery fixture has an actual Qt format error");
            mapper->m_AutomationSettingsReader = std::move(invalidReader);
            {
                // Component reproduction of the existing GUI-read boundary, not a GUI load baseline.
                QSettings guiReader(path, QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(guiReader);
                mapper->initializeAutomationSettingsReader();
            }
            const auto readerRecovered = prepare(selectedGroup);
            check(readerRecovered.ok() && readerRecovered.save.revision == candidate.save.revision && unchangedDisk()
                && mapper->m_AutomationSettingsReader && mapper->m_AutomationSettingsReader->status() == QSettings::NoError,
                "an errored observer is recreated only at the GUI-read boundary and then recovers normal candidates");
        }
        if (!globalSource) {
            auto *editor = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
            const auto enter = [&](const QString &text) {
                editor->setFocus();
                QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
                QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
                for (const auto character : text) {
                    QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                    QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
                }
            };
            {
                QScopedValueRollback<bool> sameDirty(mapper->m_SaveSettingDirty, true);
                enter(QStringLiteral("Draft91甲"));
                const auto first = prepare(selectedGroup);
                enter(QStringLiteral("Draft91乙"));
                const auto second = prepare(selectedGroup);
                check(first.ok() && second.ok() && editor->text() == QStringLiteral("Draft91乙") && mapper->m_SaveSettingDirty
                    && first.save.target.settingName == selectedGroup && second.save.target.settingName == selectedGroup
                    && first.context.value(QStringLiteral("source_snapshot")) == second.context.value(QStringLiteral("source_snapshot")),
                    "actual Qt name edits retain the same loaded source snapshot and dirty=true");
                check(first.save.revision != second.save.revision,
                    "changing an existing GUI name draft while dirty stays true invalidates the save candidate");
                const auto staleName = revalidate(first, true, true);
                check(!staleName.ok() && staleName.errorCode == QStringLiteral("stale_preview"),
                    "a changed real GUI name draft invalidates the previous save confirmation");
                const auto description = first.scope.value(QStringLiteral("gui_save_name")).toObject();
                check(first.context.value(QStringLiteral("gui_save_name")) == QStringLiteral("Draft91甲")
                    && second.context.value(QStringLiteral("gui_save_name")) == QStringLiteral("Draft91乙")
                    && description.value(QStringLiteral("before")) == QStringLiteral("Draft91甲")
                    && description.value(QStringLiteral("on_success")) == selectedGroup
                    && description.value(QStringLiteral("changes_on_success")).toBool(),
                    "scope describes the GUI name draft that a successful explicit save will replace");
                enter(name);
            }
            const auto nameRestored = prepare(selectedGroup);
            check(nameRestored.ok() && nameRestored.save.revision == candidate.save.revision && editor->text() == name,
                "restoring only the GUI name and prior dirty state restores the original candidate");
        }
        const auto invalid = prepare(QStringLiteral("Bad/Name"));
        check(!invalid.ok() && (globalSource ? invalid.errorCode == QStringLiteral("invalid_target")
                : invalid.save.error == QKeyMapper::SettingSavePreparation::Error::InvalidTarget)
            && invalid.save.values.values.isEmpty() && invalid.context.isEmpty() && invalid.scope.isEmpty(),
            "invalid explicit destination cannot return a usable candidate or scope");
        const auto otherKind = prepare(globalSource ? QStringLiteral("Payload82Seed") : QString::fromLatin1(GROUPNAME_GLOBALSETTING));
        check(!otherKind.ok() && otherKind.scope.isEmpty(), "profile and global sources cannot silently change save kind");
        const auto scope = candidate.scope;
        const auto target = scope.value(QStringLiteral("target")).toObject();
        const auto guiName = scope.value(QStringLiteral("gui_save_name")).toObject();
        check(candidate.context.value(QStringLiteral("gui_save_name")) == name
            && guiName.value(QStringLiteral("before")) == name && guiName.value(QStringLiteral("on_success")) == name
            && !guiName.value(QStringLiteral("changes_on_success")).toBool(),
            "settled profile or translated global GUI name is described separately from the explicit target");
        check(scope.value(QStringLiteral("schema_version")).toInt() == 1 && scope.value(QStringLiteral("mode")) == QStringLiteral("full_gui_save")
            && scope.value(QStringLiteral("key_semantics")) == QStringLiteral("write_footprint_not_diff"),
            "scope explicitly reports the original full-save write footprint rather than a fabricated content diff");
        check(scope.value(QStringLiteral("draft_policy")) == QStringLiteral("all_loaded_configuration_and_shared_drafts")
            && scope.value(QStringLiteral("change_attribution")) == QStringLiteral("unavailable")
            && scope.value(QStringLiteral("confirmation_required")).toBool(),
            "all loaded and shared drafts require scope confirmation without guessing which request changed them");
        check(scope.value(QStringLiteral("source_configuration")) == candidate.context.value(QStringLiteral("source_snapshot")).toObject().value(QStringLiteral("configuration_selection"))
            && target.value(QStringLiteral("group")) == selectedGroup
            && target.value(QStringLiteral("kind")) == (globalSource ? QStringLiteral("global") : QStringLiteral("saved_profile"))
            && !target.value(QStringLiteral("create_new")).toBool() && !target.value(QStringLiteral("overwrite_confirmation_required")).toBool(),
            "scope distinguishes the actual loaded source and explicit global or profile destination");
        const auto targetKeys = scope.value(QStringLiteral("target_write_keys")).toArray();
        const auto sharedKeys = scope.value(QStringLiteral("shared_write_keys")).toArray();
        QStringList described, actual;
        const QString prefix = selectedGroup + QLatin1Char('/');
        for (const auto &key : targetKeys) described.append(prefix + key.toString());
        for (const auto &key : sharedKeys) described.append(key.toString());
        for (auto it = candidate.save.values.values.begin(); it != candidate.save.values.values.end(); ++it) actual.append(it.key());
        described.sort(); actual.sort();
        check(described == actual && targetKeys.size() + sharedKeys.size() == candidate.save.values.values.size(),
            "target and shared key lists exactly partition every prepared write without omissions or duplicates");
        check(targetKeys.contains(QString::fromLatin1(COMMONMAPPINGDATA)) && targetKeys.contains(QString::fromLatin1(MACROLIST))
            && targetKeys.contains(QString::fromLatin1(SYNCGROUPNOTES)) && targetKeys.contains(QStringLiteral("MappingTable_TabNameList"))
            && targetKeys.contains(QStringLiteral("KeyMapData_OriginalKeys")),
            "target footprint includes all Tab payloads, common backup, profile macros and sync notes");
        check(sharedKeys.contains(QString::fromLatin1(IGNOREWINDOWINFO_RULES)) && sharedKeys.contains(QString::fromLatin1(MACROLIST_UNIVERSAL))
            && sharedKeys.contains(QString::fromLatin1(SETTINGSELECT)) && sharedKeys.contains(QString::fromLatin1(LAST_WINDOWPOSITION))
            && !sharedKeys.contains(QString::fromLatin1(SETTINGSELECT_ORDER_LIST)),
            "shared footprint includes global values, ignore rules, universal macros and startup selection; deferred order is separate");
        check(scope.value(QStringLiteral("startup_selection_after")) == selectedGroup
            && scope.value(QStringLiteral("configuration_order_action")).isNull(),
            "current profile or global save explicitly describes startup selection and has no new-profile order action");
        if (!globalSource) {
            const auto order = fresh.scope.value(QStringLiteral("configuration_order_action")).toObject();
            check(fresh.scope.value(QStringLiteral("target")).toObject().value(QStringLiteral("create_new")).toBool()
                && order.value(QStringLiteral("kind")) == QStringLiteral("append_if_missing")
                && order.value(QStringLiteral("key")) == QString::fromLatin1(SETTINGSELECT_ORDER_LIST)
                && order.value(QStringLiteral("group")) == QStringLiteral("Context87New"),
                "new target declares the original order normalization operation without simulating QSettings writes");
            check(existing.scope.value(QStringLiteral("target")).toObject().value(QStringLiteral("overwrite_confirmation_required")).toBool()
                && existing.scope.value(QStringLiteral("configuration_order_action")).isNull(),
                "overwrite consent is separate from full-scope consent and never appends new-profile order");
        }
        {
            QScopedValueRollback<bool> cleanFlag(mapper->m_SaveSettingDirty, false);
            const auto clean = prepare(selectedGroup);
            check(clean.ok() && clean.scope.value(QStringLiteral("confirmation_required")).toBool()
                && clean.scope.value(QStringLiteral("draft_policy")) == scope.value(QStringLiteral("draft_policy")),
                "a clear dirty flag cannot omit shared draft scope or suppress required confirmation");
        }
        for (int variant = 0; variant != 5; ++variant) {
            auto stale = request;
            if (variant == 0) stale.connectionId.clear();
            if (variant == 1) stale.requestId.clear();
            if (variant == 2) stale.pairId.clear();
            if (variant == 3) ++stale.permissionEpoch;
            if (variant == 4) stale.scopes = Read;
            const auto rejected = mapper->prepareAutomationSettingSave(stale, QStringLiteral("Payload82Seed"));
            check(!rejected.ok() && rejected.errorCode == QStringLiteral("not_authorized") && rejected.context.isEmpty() && rejected.scope.isEmpty()
                && rejected.save.revision.isEmpty() && rejected.save.values.values.isEmpty(), "stale or reduced request identity is rejected without a partial candidate");
            const auto rechecked = mapper->revalidateAutomationSettingSave(stale, binding(candidate), true, true);
            check(!rechecked.ok() && rechecked.errorCode == QStringLiteral("not_authorized") && rechecked.scope.isEmpty()
                && rechecked.save.values.values.isEmpty(), "stale request identity cannot authorize save revalidation");
        }
        auto *rows = QKeyMapper::s_KeyMappingTabInfoList.first().KeyMappingData;
        if (!rows || rows->isEmpty()) return {{QStringLiteral("passed"), false}};
        const auto pure = rows->first().Pure_OriginalKeys;
        rows->first().Pure_OriginalKeys.append(QStringLiteral("Context87Derived"));
        const auto changed = prepare(selectedGroup);
        const auto changedRecheck = revalidate(candidate, true, true);
        rows->first().Pure_OriginalKeys = pure;
        check(changed.ok() && changed.save.revision != candidate.save.revision
            && changed.context.value(QStringLiteral("source_snapshot")) != candidate.context.value(QStringLiteral("source_snapshot")),
            "derived source content omitted from INI still invalidates the complete source binding");
        check(!changedRecheck.ok() && changedRecheck.errorCode == QStringLiteral("stale_preview") && changedRecheck.scope.isEmpty(),
            "derived source changes also invalidate execution revalidation before any persistence");
        const auto restored = prepare(selectedGroup);
        check(restored.ok() && restored.save.revision == candidate.save.revision, "restoring the synthetic source field recovers the original candidate");
        auto *entry = mapper->findChild<QPushButton *>(QStringLiteral("mappingAdvancedSettingButton"));
        if (!entry) return {{QStringLiteral("passed"), false}};
        clickMappingButton(entry);
        const auto busy = prepare(selectedGroup);
        const auto busyRecheck = revalidate(candidate, true, true);
        check(mapper->m_MappingAdvancedDialog->isVisible() && !busy.ok()
            && busy.save.values.error == QKeyMapper::SettingSaveValues::Error::EditorBusy && busy.save.values.values.isEmpty(),
            "real open mapping editor prevents authenticated candidate preparation");
        check(!busyRecheck.ok() && busyRecheck.save.values.error == QKeyMapper::SettingSaveValues::Error::EditorBusy
            && busyRecheck.scope.isEmpty(), "a real open editor also blocks save revalidation without closing the editor");
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), escaped(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(mapper->m_MappingAdvancedDialog, &escape); QCoreApplication::sendEvent(mapper->m_MappingAdvancedDialog, &escaped);
        const auto closed = prepare(selectedGroup);
        check(closed.ok() && closed.save.revision == candidate.save.revision, "normal editor close restores the same authenticated candidate");
        QKeyMapper_Worker::s_SourceReadAccess.observeRuntimeLifecycle();
        const auto lifecycle = prepare(selectedGroup);
        const auto lifecycleRecheck = revalidate(candidate, true, true);
        check(!lifecycle.ok() && lifecycle.errorCode == QStringLiteral("context_busy") && lifecycle.save.values.values.isEmpty()
            && lifecycle.save.revision.isEmpty(), "new runtime lifecycle invalidates pristine access even while the worker sample remains stopped");
        check(!lifecycleRecheck.ok() && lifecycleRecheck.errorCode == QStringLiteral("context_busy") && lifecycleRecheck.scope.isEmpty(),
            "revalidation cannot treat a stopped Worker sample as a current cleanup permission");
    }
    if (!ini.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    check(ini.readAll() == bytes && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
        && mapper->m_AutomationSourceEpoch == epoch && mapper->m_LoadedMappingSettingGroup == selectedGroup
        && mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"))->text() == name,
        "preparation preserves actual INI, dirty, load/source epochs, loaded profile and GUI destination text");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("authenticated_fixture"), true}, {QStringLiteral("formal_mcp_save"), false},
        {QStringLiteral("candidate_error_code"), candidate.errorCode}, {QStringLiteral("cache_observations"), cacheObservations},
        {QStringLiteral("preparation_error"), candidate.ok() || candidate.errorCode == QStringLiteral("save_preparation_failed")
            ? QJsonValue(int(candidate.save.error)) : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("saved"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::saveSnapshot(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    using Error = QKeyMapper::SettingSavePreparation::Error;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/")) || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const QString path = QFileInfo(QString::fromLatin1(CONFIG_FILENAME)).absoluteFilePath();
    const auto disk = [&]() { QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const auto original = disk();
    if (original.isEmpty()) return {{QStringLiteral("passed"), false}};
    const auto write = [&](const QByteArray &data) {
        QSaveFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
    };
    const auto restoreDisk = [&]() {
        if (QFileInfo(path).isDir()) QDir().rmdir(path);
        return write(original);
    };
    const auto restore = qScopeGuard([&]() { restoreDisk(); });
    const bool dirty = mapper->m_SaveSettingDirty;
    const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
    const QString source(64, QLatin1Char('a'));
    const auto prepare = [&](const QString &name) {
        return mapper->prepareSettingSave(name, QStringLiteral("Payload82Seed"), false, LANGUAGE_CHINESE, source);
    };
    int originalKeys = 0;
    {
        QSettings values(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(values);
        originalKeys = values.allKeys().size();
    }
    const auto initial = prepare(QStringLiteral("Payload82Seed"));
    check(initial.ok() && initial.configurationPath == path && initial.configurationExists
        && initial.configurationData == original && !initial.values.values.isEmpty(), "preparation binds the actual complete disk bytes and loaded profile values");
    const auto fresh = prepare(QStringLiteral("A85Saved"));
    check(fresh.ok() && fresh.target.createNewSetting && fresh.values.appendSettingOrder, "fresh snapshot selects the original new-profile and order action");
    const QString oldPathKey = QStringLiteral("Existing82/") + PROCESSINFO_FILEPATH;
    const auto existing = prepare(QStringLiteral("Existing82"));
    check(existing.ok() && existing.target.requiresOverwriteConfirmation
        && mapper->m_MapProcessInfo.FilePath.isEmpty() && !existing.values.values.contains(oldPathKey)
        && existing.configurationData.contains("ProcessInfo_FilePath=C:/QkmPayload82/keep.exe"),
        "overwrite preserves the actual saved target path by omitting its unchanged key");
    {
        QSettings pending(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(pending);
        const auto oldPath = pending.value(oldPathKey);
        const QString pendingKey = QStringLiteral("Pending85/probe");
        if (pending.contains(pendingKey)) return {{QStringLiteral("passed"), false}};
        pending.setValue(oldPathKey, QStringLiteral("C:/QkmPending85/uncommitted.exe"));
        pending.setValue(pendingKey, true);
        const auto pendingTarget = prepare(QStringLiteral("Pending85"));
        const auto pendingOverwrite = prepare(QStringLiteral("Existing82"));
        check(pendingTarget.ok() && pendingTarget.target.createNewSetting && !pendingTarget.target.requiresOverwriteConfirmation,
            "same-path pending-only group cannot masquerade as a disk overwrite target");
        check(pendingOverwrite.ok() && pendingOverwrite.values.values.value(oldPathKey) == existing.values.values.value(oldPathKey)
            && pending.value(oldPathKey).toString() == QStringLiteral("C:/QkmPending85/uncommitted.exe")
            && disk() == original, "preparation neither consumes pending target values nor flushes or changes the shared cache");
        pending.setValue(oldPathKey, oldPath); pending.remove(pendingKey); pending.sync();
        check(pending.status() == QSettings::NoError, "synthetic pending mutations are restored before negative disk fixtures");
    }
    if (!restoreDisk()) return {{QStringLiteral("passed"), false}};
    const auto repeat = prepare(QStringLiteral("Payload82Seed"));
    check(repeat.ok() && repeat.revision == initial.revision, "restored original bytes and unchanged live dependencies retain the candidate");
    const auto invalid = prepare(QStringLiteral("Bad/Name"));
    check(invalid.error == Error::InvalidTarget && invalid.values.values.isEmpty() && invalid.revision.isEmpty(), "invalid target produces no partial preparation");
    const auto noSource = mapper->prepareSettingSave(QStringLiteral("Payload82Seed"), QStringLiteral("Payload82Seed"), false, LANGUAGE_CHINESE, QString());
    check(noSource.error == Error::FingerprintUnavailable && noSource.values.values.isEmpty() && noSource.revision.isEmpty(), "unavailable source binding produces no usable preparation");
    if (!write(original + '\n')) return {{QStringLiteral("passed"), false}};
    const auto changed = prepare(QStringLiteral("Payload82Seed"));
    check(changed.ok() && changed.revision != initial.revision && changed.configurationData == original + '\n', "external whole-file byte change invalidates the old candidate even without business edits");
    const QByteArray malformed("[Broken\nvalue=1\n");
    if (!write(malformed)) return {{QStringLiteral("passed"), false}};
    {
        QSettings consumed(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(consumed);
        (void)consumed.allKeys();
    }
    const auto format = prepare(QStringLiteral("Payload82Seed"));
    check(format.error == Error::FormatError && format.values.values.isEmpty() && format.revision.isEmpty()
        && disk() == malformed, "private Qt parser rejects malformed disk data even after a same-path reader");
    if (!write(QByteArray(QkmAutomation::MaxSourceSnapshotBytes + 1, 'x'))) return {{QStringLiteral("passed"), false}};
    const auto large = prepare(QStringLiteral("Payload82Seed"));
    check(large.error == Error::FileTooLarge && large.values.values.isEmpty() && large.revision.isEmpty(), "over-limit disk data is rejected without a partial candidate");
    if (!QFile::remove(path)) return {{QStringLiteral("passed"), false}};
    const auto missing = prepare(QStringLiteral("A85Saved"));
    check(missing.ok() && !missing.configurationExists && missing.configurationData.isEmpty() && !QFileInfo::exists(path), "missing disk configuration remains absent during preparation");
    if (!QDir().mkdir(path)) return {{QStringLiteral("passed"), false}};
    const auto directory = prepare(QStringLiteral("A85Saved"));
    check(directory.error == Error::ReadFailed && directory.values.values.isEmpty() && directory.revision.isEmpty()
        && QFileInfo(path).isDir(), "a directory at the configuration path is not treated as a new file");
    if (!restoreDisk()) return {{QStringLiteral("passed"), false}};
    auto *entry = mapper->findChild<QPushButton *>(QStringLiteral("mappingAdvancedSettingButton"));
    if (!entry || !mapper->m_MappingAdvancedDialog) return {{QStringLiteral("passed"), false}};
    clickMappingButton(entry);
    const auto busy = prepare(QStringLiteral("Payload82Seed"));
    check(mapper->m_MappingAdvancedDialog->isVisible() && busy.error == Error::ValuesUnavailable
        && busy.values.error == QKeyMapper::SettingSaveValues::Error::EditorBusy && busy.values.values.isEmpty(), "snapshot preparation propagates real editor-busy rejection");
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), escaped(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(mapper->m_MappingAdvancedDialog, &escape); QCoreApplication::sendEvent(mapper->m_MappingAdvancedDialog, &escaped);
    const auto recovered = prepare(QStringLiteral("Payload82Seed"));
    check(recovered.ok() && recovered.revision == initial.revision, "normal editor close and restored disk recover the same preparation");
    check(disk() == original && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
        && mapper->m_AutomationSourceEpoch == epoch && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Payload82Seed"),
        "all preparation calls preserve live dirty, load/source generations and loaded profile; synthetic disk fixtures are restored");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("saved_key_count"), originalKeys},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}, {QStringLiteral("saved"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::saveDependencies(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/")) || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    QFile file(QString::fromLatin1(CONFIG_FILENAME));
    if (!file.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    const auto bytes = file.readAll(); file.close();
    const bool dirty = mapper->m_SaveSettingDirty;
    const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini);
    const auto target = mapper->analyzeSettingSaveTarget(QStringLiteral("Payload82Seed"), QStringLiteral("Payload82Seed"), false, ini.childGroups());
    const auto ready = mapper->collectSettingSaveValues(target, ini, LANGUAGE_CHINESE);
    check(ready.error == QKeyMapper::SettingSaveValues::Error::None && !ready.values.isEmpty()
        && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Payload82Seed"), "closed-editor aggregate is available in the independent loaded fixture");
    auto *entry = mapper->findChild<QPushButton *>(QStringLiteral("mappingAdvancedSettingButton"));
    if (!entry || !mapper->m_MappingAdvancedDialog) return {{QStringLiteral("passed"), false}};
    clickMappingButton(entry);
    check(mapper->m_MappingAdvancedDialog->isVisible(), "real GUI entry opens the owned mapping editor");
    const auto blocked = mapper->collectSettingSaveValues(target, ini, LANGUAGE_CHINESE);
    check(blocked.error != QKeyMapper::SettingSaveValues::Error::None && blocked.values.isEmpty() && !blocked.appendSettingOrder,
        "open-editor save preparation is rejected without a partial payload");
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), escaped(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(mapper->m_MappingAdvancedDialog, &escape); QCoreApplication::sendEvent(mapper->m_MappingAdvancedDialog, &escaped);
    const auto restored = mapper->collectSettingSaveValues(target, ini, LANGUAGE_CHINESE);
    check(!mapper->m_MappingAdvancedDialog->isVisible() && restored.error == QKeyMapper::SettingSaveValues::Error::None
        && restored.values.keys() == ready.values.keys(), "normal GUI close restores preparation without saving or discarding configuration data");
    check(blocked.error == QKeyMapper::SettingSaveValues::Error::EditorBusy,
        "owned editor rejection has the explicit busy reason");
    const auto hash = &QKeyMapper::settingSaveValuesFingerprint;
    const auto path = QFileInfo(QString::fromLatin1(CONFIG_FILENAME)).absoluteFilePath();
    const QString source(64, QLatin1Char('a'));
    const auto revision = hash(target, ready, path, true, bytes, source);
    check(revision.size() == 64 && revision == hash(target, restored, path, true, bytes, source),
        "unchanged explicit candidate dependencies retain the same typed fingerprint after editor close");
    auto changed = ready;
    changed.values.insert(QStringLiteral("__save83_type_probe"), 1);
    const auto integer = hash(target, changed, path, true, bytes, source);
    changed.values.insert(QStringLiteral("__save83_type_probe"), QVariant::fromValue(qint64(1)));
    check(integer != hash(target, changed, path, true, bytes, source), "Qt variant type participates even when scalar values are numerically equal");
    changed = ready;
    changed.values.insert(LANGUAGE_INDEX, LANGUAGE_ENGLISH);
    check(revision != hash(target, changed, path, true, bytes, source), "changed prepared save value invalidates the candidate fingerprint");
    changed = ready; changed.appendSettingOrder = !ready.appendSettingOrder;
    check(revision != hash(target, changed, path, true, bytes, source), "setting-order action participates without simulating a QSettings write");
    auto other = target; other.settingName += QStringLiteral("Other");
    check(revision != hash(other, ready, path, true, bytes, source), "target group is bound to the candidate");
    other = target; other.saveGlobalSetting = !target.saveGlobalSetting;
    check(revision != hash(other, ready, path, true, bytes, source), "global save scope is bound to the candidate");
    other = target; other.createNewSetting = !target.createNewSetting;
    check(revision != hash(other, ready, path, true, bytes, source), "new-group operation is bound to the candidate");
    other = target; other.requiresOverwriteConfirmation = !target.requiresOverwriteConfirmation;
    check(revision != hash(other, ready, path, true, bytes, source), "overwrite decision is bound to the candidate");
    check(revision != hash(target, ready, path + QStringLiteral(".other"), true, bytes, source), "configuration path participates in the candidate fingerprint");
    check(revision != hash(target, ready, path, true, bytes + '\n', source), "complete disk bytes participate including an otherwise irrelevant newline");
    check(hash(target, ready, path, true, {}, source) != hash(target, ready, path, false, {}, source), "missing file and existing empty file are distinct dependencies");
    check(revision != hash(target, ready, path, true, bytes, QString(64, QLatin1Char('b'))), "source revision participates in the candidate fingerprint");
    check(hash(target, ready, path, false, bytes, source).isEmpty()
        && hash(target, ready, {}, true, bytes, source).isEmpty()
        && hash(target, ready, path, true, bytes, {}).isEmpty(), "inconsistent disk description or missing path/source cannot produce a candidate fingerprint");
    other = target; other.settingName.clear();
    changed = ready; changed.values.clear();
    check(hash(other, ready, path, true, bytes, source).isEmpty()
        && hash(target, blocked, path, true, bytes, source).isEmpty()
        && hash(target, changed, path, true, bytes, source).isEmpty(), "invalid target, busy preparation and empty values remain unusable");
    changed = ready;
    changed.values.insert(QStringLiteral("__save83_limit_probe"), QString(QkmAutomation::MaxSourceSnapshotBytes + 1, QLatin1Char('x')));
    check(hash(target, changed, path, true, bytes, source).isEmpty(), "oversized typed candidate fails closed at the existing source size limit");
    check(file.open(QIODevice::ReadOnly) && file.readAll() == bytes && mapper->m_SaveSettingDirty == dirty
        && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch,
        "editor observation and rejected preparation change no disk, dirty or load/source generation");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("saved_key_count"), ini.allKeys().size()},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}, {QStringLiteral("saved"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::fullSavePayload(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_PAYLOAD_VARIANT");
    const QStringList variants{QStringLiteral("current"), QStringLiteral("new"), QStringLiteral("overwrite"), QStringLiteral("global"), QStringLiteral("pending")};
    if (!variants.contains(variant) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const bool global = variant == QStringLiteral("global"), pending = variant == QStringLiteral("pending"), overwrite = variant == QStringLiteral("overwrite");
    const bool appendOrder = variant == QStringLiteral("new") || pending;
    const QString source = global ? QString::fromLatin1(GROUPNAME_GLOBALSETTING) : QStringLiteral("Payload82Seed");
    const QString target = global ? source : (variant == QStringLiteral("current") ? source
        : (overwrite ? QStringLiteral("Existing82") : QStringLiteral("A82Saved")));
    const QString prefix = target + QLatin1Char('/');
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini);
    QVariantMap beforeValues;
    for (const QString &key : ini.allKeys()) beforeValues.insert(key, ini.value(key));
    check(!before.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold ? target : source)
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "normal startup loads the independent full-payload fixture while idle");
    check(QKeyMapper::s_IgnoreWindowInfoMap.size() == 1 && QKeyMapper::s_MappingMacroList.size() == 1
        && QKeyMapper::s_UniversalMappingMacroList.size() == 1 && mapper->m_FloatingButtonSyncGroupNotes.size() == 1
        && mapper->m_FloatingButtonSyncGroupNotes.value(17) == QString::fromUtf8("同步😀")
        && mapper->m_MappingAdvancedDialog->getCustomNotificationPosition() == 2,
        "independent typed rule, local and universal macros, nonempty notes and notification mode are loaded");
    OrderedMap<QString, QVariant> payload;
    if (!cold) {
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *window = mapper->findChild<QLineEdit *>(QStringLiteral("windowswitchkeyLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !window || !save) return {{QStringLiteral("passed"), false}};
        const auto enter = [](QLineEdit *editor, const QString &text) {
            editor->setFocus();
            QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
            QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
            for (const QChar character : text) {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
            }
        };
        if (!global) enter(name, target);
        QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
        if (pending) {
            mapper->activateWindow(); QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            enter(window, QStringLiteral(" F17 "));
            check(window->hasFocus() && QKeyMapper::s_WindowSwitchKeyString != QStringLiteral("F17"),
                "pending full-save case has a real focused edit that remains uncommitted before Save");
        }
        const auto sameValues = [](const auto &left, const auto &right) {
            if (left.keys() != right.keys()) return false;
            for (auto it = left.begin(); it != left.end(); ++it) if (it.value() != right.value(it.key())
                || it.value().userType() != right.value(it.key()).userType()) return false;
            return true;
        };
        const auto sourceBefore = mapper->collectMappingTableSaveValues();
        const auto backupBefore = mapper->serializeCommonMappingData(mapper->m_CommonMappingData);
        const auto rulesBefore = mapper->serializeIgnoreRules(QKeyMapper::s_IgnoreWindowInfoMap);
        const auto macrosBefore = mapper->serializeMappingMacros(QKeyMapper::s_MappingMacroList);
        const auto universalBefore = mapper->serializeMappingMacros(QKeyMapper::s_UniversalMappingMacroList);
        const auto notesBefore = mapper->serializeSyncGroupNotes(mapper->m_FloatingButtonSyncGroupNotes);
        const QStringList keysBefore{QKeyMapper::s_WindowSwitchKeyString, QKeyMapper::s_MappingStartKeyString, QKeyMapper::s_MappingStopKeyString, window->text(), name->text()};
        QWidget *focusBefore = QApplication::focusWidget();
        const bool dirty = mapper->m_SaveSettingDirty, initialized = mapper->m_CustomNotificationStyleInitialized;
        const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
        const auto pointerBefore = QKeyMapper::KeyMappingDataList;
        const auto analyzedTarget = mapper->analyzeSettingSaveTarget(target, source, global, ini.childGroups());
        const auto collected = mapper->collectSettingSaveValues(analyzedTarget, ini, LANGUAGE_CHINESE);
        const auto repeated = mapper->collectSettingSaveValues(analyzedTarget, ini, LANGUAGE_CHINESE);
        using Error = QKeyMapper::SettingSaveValues::Error;
        check(collected.error == (pending ? Error::HotKeyInputNotSettled : Error::None)
            && collected.error == repeated.error && sameValues(collected.values, repeated.values)
            && collected.appendSettingOrder == (!pending && appendOrder)
            && (pending ? collected.values.isEmpty() : collected.values.size() > 200),
            "aggregate retains typed repeated writes and explicit original order operation, refusing unsettled inputs without committing them");
        const auto invalid = mapper->analyzeSettingSaveTarget(QStringLiteral("bad[]"), source, false, ini.childGroups());
        const auto refused = mapper->collectSettingSaveValues(invalid, ini, LANGUAGE_CHINESE);
        check(refused.error == Error::InvalidTarget && refused.values.isEmpty() && !refused.appendSettingOrder,
            "invalid explicit target produces no partial save payload or order operation");
        payload = collected.values;
        check(disk() == before && mapper->m_SaveSettingDirty == dirty && mapper->m_CustomNotificationStyleInitialized == initialized
            && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch
            && QKeyMapper::KeyMappingDataList == pointerBefore && QApplication::focusWidget() == focusBefore
            && keysBefore == QStringList{QKeyMapper::s_WindowSwitchKeyString, QKeyMapper::s_MappingStartKeyString, QKeyMapper::s_MappingStopKeyString, window->text(), name->text()}
            && sameValues(sourceBefore, mapper->collectMappingTableSaveValues())
            && backupBefore == mapper->serializeCommonMappingData(mapper->m_CommonMappingData)
            && rulesBefore == mapper->serializeIgnoreRules(QKeyMapper::s_IgnoreWindowInfoMap)
            && macrosBefore == mapper->serializeMappingMacros(QKeyMapper::s_MappingMacroList)
            && universalBefore == mapper->serializeMappingMacros(QKeyMapper::s_UniversalMappingMacroList)
            && notesBefore == mapper->serializeSyncGroupNotes(mapper->m_FloatingButtonSyncGroupNotes),
            "aggregate changes no disk, dirty, source/load generation, mapping, stale backup, auxiliary collection, text or focus");
        int replies = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            if (box->objectName() == QLatin1String("settingRenameSaveConfirmBox")) {
                if (auto *saveAs = box->findChild<QPushButton *>(QStringLiteral("saveAsNewButton"))) {
                    answer.stop(); clickMappingButton(saveAs);
                }
                return;
            }
            if (box->button(QMessageBox::Yes)) { answer.stop(); ++replies; clickMappingButton(box->button(QMessageBox::Yes)); }
        });
        answer.start(10); clickMappingButton(save); answer.stop();
        check(replies == (overwrite ? 1 : 0), "only explicit existing-target overwrite uses the original confirmation");
    }
    ini.sync();
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == target
        && mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty,
        "GUI Save or independent cold load completes the exact full-payload target");
    check(ini.value(prefix + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("A|F13#F14")
        && ini.value(prefix + COMMONMAPPINGDATA).toList().size() == 2 && mapper->m_CommonMappingData.size() == 2
        && ini.value(prefix + MACROLIST).toList().size() == 1 && ini.value(MACROLIST_UNIVERSAL).toList().size() == 1
        && ini.value(prefix + SYNCGROUPNOTES).toList().size() == 1
        && ini.value(prefix + CUSTOM_NOTIFICATION_POSITION).toInt() == 2
        && ini.value(prefix + CUSTOM_NOTIFICATION_FONTSIZE).toInt() == 27,
        "actual GUI persists all tabs, actual common source, auxiliary collections and notification mode/style");
    const QStringList expectedOrder = appendOrder ? QStringList{QStringLiteral("Keep82"), QStringLiteral("Payload82Seed"), QStringLiteral("A82Saved"), QStringLiteral("Existing82")}
        : QStringList{QStringLiteral("Keep82"), QStringLiteral("Missing82"), source, QStringLiteral("Keep82")};
    check(ini.value(SETTINGSELECT_ORDER_LIST).toStringList() == expectedOrder
        && ini.value(QStringLiteral("Keep82/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("Q")
        && (pending ? ini.value(WINDOWSWITCH_KEYSEQ).toString() == QStringLiteral("F17") : true),
        "original conditional order normalization and unrelated profile preservation remain explicit");
    if (overwrite) check(ini.value(prefix + PROCESSINFO_FILEPATH).toString() == QStringLiteral("C:/QkmPayload82/keep.exe"),
        "full-save overwrite retains the old target path when the source has no path");
    if (!cold && !pending) {
        bool stored = !payload.isEmpty(), covered = true;
        QJsonArray mismatches;
        for (auto it = payload.begin(); it != payload.end(); ++it) {
            const QVariant actual = ini.value(it.key());
            if (!ini.contains(it.key()) || actual != it.value()) {
                stored = false;
                mismatches.append(QJsonObject{{QStringLiteral("key"), it.key()}, {QStringLiteral("expected_type"), it.value().userType()},
                    {QStringLiteral("actual_type"), actual.userType()}});
            }
        }
        for (const QString &key : ini.allKeys()) if (!beforeValues.contains(key) || beforeValues.value(key) != ini.value(key))
            covered = covered && (payload.contains(key) || (appendOrder && key == QLatin1String(SETTINGSELECT_ORDER_LIST)));
        for (auto it = beforeValues.cbegin(); it != beforeValues.cend(); ++it) if (!ini.contains(it.key()))
            covered = covered && (payload.contains(it.key()) || (appendOrder && it.key() == QLatin1String(SETTINGSELECT_ORDER_LIST)));
        check(stored, "original GUI writes every aggregate Qt key and value from independent readonly collection");
        check(covered, "all actual changed or removed INI keys belong to the payload or declared original order operation");
        if (!stored) checks.append(QJsonObject{{QStringLiteral("mismatches"), mismatches}});
    }
    if (cold) check(disk() == before, "independent full-payload cold read does not rewrite INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete aggregate INI matches independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::hotKeyPreparation(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_HOTKEY_VARIANT");
    const QStringList variants{QStringLiteral("default"), QStringLiteral("window"), QStringLiteral("start"), QStringLiteral("stop"),
        QStringLiteral("invalid"), QStringLiteral("committed"), QStringLiteral("empty")};
    if (!variants.contains(variant) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const QString target = QStringLiteral("Map81Hotkey"), prefix = target + QLatin1Char('/');
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *window = mapper->findChild<QLineEdit *>(QStringLiteral("windowswitchkeyLineEdit"));
    auto *start = mapper->findChild<QLineEdit *>(QStringLiteral("mappingStartKeyLineEdit"));
    auto *stop = mapper->findChild<QLineEdit *>(QStringLiteral("mappingStopKeyLineEdit"));
    auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
    if (!name || !window || !start || !stop || !save) return {{QStringLiteral("passed"), false}};
    const QString expectedWindow = variant == QStringLiteral("window") || variant == QStringLiteral("committed")
        ? QStringLiteral("$L-Ctrl+F17") : QString::fromLatin1(DISPLAYSWITCH_KEY_DEFAULT);
    const QString expectedStart = variant == QStringLiteral("start") ? QStringLiteral("F18") : QString::fromLatin1(MAPPINGSWITCH_KEY_DEFAULT);
    const QString expectedStop = variant == QStringLiteral("stop") ? QStringLiteral("F19") : QString::fromLatin1(MAPPINGSWITCH_KEY_DEFAULT);
    check(!before.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold ? target : QStringLiteral("Hotkey81Seed"))
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "normal startup loads the owned shortcut fixture while idle");
    if (!cold) {
        const auto enter = [](QLineEdit *editor, const QString &text) {
            editor->setFocus();
            QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
            QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
            for (const QChar character : text) {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
            }
        };
        enter(name, target);
        QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
        if (variant != QStringLiteral("default") && variant != QStringLiteral("empty")) {
            mapper->activateWindow();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
        QLineEdit *pending = Q_NULLPTR;
        if (variant == QStringLiteral("window") || variant == QStringLiteral("committed")) { pending = window; enter(window, QStringLiteral(" $ L-Ctrl + F17 ")); }
        else if (variant == QStringLiteral("start")) { pending = start; enter(start, QStringLiteral(" F18 ")); }
        else if (variant == QStringLiteral("stop")) { pending = stop; enter(stop, QStringLiteral(" F19 ")); }
        else if (variant == QStringLiteral("invalid")) { pending = stop; enter(stop, QStringLiteral("not-a-key81")); }
        if (variant == QStringLiteral("committed")) {
            name->setFocus(); pending = Q_NULLPTR;
            check(QKeyMapper::s_WindowSwitchKeyString == expectedWindow && window->text() == expectedWindow,
                "real focus departure commits and normalizes the prior valid shortcut edit");
        }
        if (variant == QStringLiteral("empty")) {
            // Artificial empty backing values cover the legacy fallback without inventing a GUI input path.
            QKeyMapper::s_WindowSwitchKeyString.clear(); QKeyMapper::s_MappingStartKeyString.clear(); QKeyMapper::s_MappingStopKeyString.clear();
        }
        check(save->isEnabled() && name->text() == target && (!pending || pending->hasFocus())
            && (variant == QStringLiteral("committed") || QKeyMapper::s_WindowSwitchKeyString != expectedWindow || !pending || pending != window)
            && (!pending || pending != start || QKeyMapper::s_MappingStartKeyString != expectedStart)
            && (!pending || pending != stop || variant == QStringLiteral("invalid") || QKeyMapper::s_MappingStopKeyString != expectedStop),
            "actual Qt focus retains the pending edit until the original Save clearFocus stage");
        const auto state = [&] {
            return QVariantList{QKeyMapper::s_WindowSwitchKeyString, QKeyMapper::s_MappingStartKeyString, QKeyMapper::s_MappingStopKeyString,
                window->text(), start->text(), stop->text(), window->hasFocus(), start->hasFocus(), stop->hasFocus(),
                window->isModified(), start->isModified(), stop->isModified(), window->cursorPosition(), start->cursorPosition(), stop->cursorPosition(),
                window->selectionStart(), start->selectionStart(), stop->selectionStart(), window->selectedText(), start->selectedText(), stop->selectedText()};
        };
        const auto beforeAnalysis = state();
        const bool dirty = mapper->m_SaveSettingDirty;
        const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
        QWidget *focus = QApplication::focusWidget();
        int finishes = 0, changes = 0;
        QObject watcher;
        for (QLineEdit *editor : {window, start, stop}) {
            QObject::connect(editor, &QLineEdit::editingFinished, &watcher, [&] { ++finishes; });
            QObject::connect(editor, &QLineEdit::textChanged, &watcher, [&] { ++changes; });
        }
        const QString inputText = pending ? pending->text() : window->text();
        const auto analyzed = mapper->analyzeHotKeyLineEditText(inputText), repeated = mapper->analyzeHotKeyLineEditText(inputText);
        const QString normalized = variant == QStringLiteral("start") ? expectedStart : (variant == QStringLiteral("stop") ? expectedStop
            : (variant == QStringLiteral("invalid") ? QStringLiteral("not-a-key81") : expectedWindow));
        check(analyzed.first == normalized && analyzed.second.isValid == (variant != QStringLiteral("invalid"))
            && analyzed.first == repeated.first && analyzed.second.isValid == repeated.second.isValid
            && analyzed.second.errorMessage == repeated.second.errorMessage,
            "shared shortcut input analysis preserves normalization, dollar prefix and validation without committing the editor");
        if (variant == QStringLiteral("default")) {
            const auto emptyInput = mapper->analyzeHotKeyLineEditText(QStringLiteral(" \t "));
            const auto prefixed = mapper->analyzeHotKeyLineEditText(QStringLiteral(" \t $ L-Ctrl + F17 \n "));
            check(!emptyInput.second.isValid && prefixed.second.isValid && prefixed.first == QStringLiteral("$L-Ctrl+F17"),
                "component-only whitespace and prefixed input boundaries reuse the original validator");
        }
        check(disk() == before && state() == beforeAnalysis && QApplication::focusWidget() == focus && finishes == 0 && changes == 0
            && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch,
            "analysis changes no disk, dirty, generations, backing strings, editor text, focus, selection or completion signals");
        clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    }
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini); ini.sync();
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == target
        && mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty,
        "actual GUI Save or independent cold load completes the intended profile");
    check(ini.value(WINDOWSWITCH_KEYSEQ).toString() == expectedWindow && ini.value(prefix + MAPPINGSTART_KEY).toString() == expectedStart
        && ini.value(prefix + MAPPINGSTOP_KEY).toString() == expectedStop && QKeyMapper::s_WindowSwitchKeyString == expectedWindow
        && QKeyMapper::s_MappingStartKeyString == expectedStart && QKeyMapper::s_MappingStopKeyString == expectedStop,
        "GUI clearFocus validation, normalization and empty defaulting produce all three independently expected persisted shortcuts");
    if (cold) check(disk() == before, "independent shortcut cold read does not rewrite INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete shortcut INI matches independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}, {QStringLiteral("artificial_empty_backing_values"), variant == QStringLiteral("empty")}};
}

QJsonObject QkmMappingAdditionTestAccess::mappingPreparation(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_PREPARE_VARIANT");
    if ((variant != QStringLiteral("direct") && variant != QStringLiteral("active") && variant != QStringLiteral("last"))
        || !QDir::currentPath().contains(QStringLiteral("/out/")) || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const bool projected = variant != QStringLiteral("direct");
    const QString target = QStringLiteral("Map80Prepared"), prefix = target + QLatin1Char('/');
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    const int normal = QKeyMapper::firstNormalMappingTabIndex(), common = QKeyMapper::findCommonMappingTabIndex();
    if (normal < 0 || common < 0) return {{QStringLiteral("passed"), false}};
    auto *normalData = QKeyMapper::s_KeyMappingTabInfoList.at(normal).KeyMappingData;
    auto *commonData = QKeyMapper::s_KeyMappingTabInfoList.at(common).KeyMappingData;
    if (!normalData || !commonData || normalData->size() != 1 || commonData->size() != 2) return {{QStringLiteral("passed"), false}};
    check(!before.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold ? target : QStringLiteral("Prepare80Seed"))
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "normal startup loads the owned preparation fixture while idle");
    OrderedMap<QString, QVariant> preparedValues;
    QVariantList preparedCommon;
    if (!cold) {
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !save || !save->isEnabled()) return {{QStringLiteral("passed"), false}};
        name->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
        QCoreApplication::sendEvent(name, &select); QCoreApplication::sendEvent(name, &selected);
        for (const QChar character : target) {
            QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
            QCoreApplication::sendEvent(name, &press); QCoreApplication::sendEvent(name, &release);
        }
        QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
        check(name->text() == target && mapper->m_CommonMappingData.size() == 1
            && mapper->m_CommonMappingData.first().Original_Key == QStringLiteral("F20"),
            "real name editing retains a deliberately stale standalone backup before Save");
        // Artificial runtime dependencies exercise projection without starting mapping or sending input.
        QList<MAP_KEYDATA> runtime;
        QList<ActiveKeyMappingRowSourceInfo> sources;
        const auto add = [&](const MAP_KEYDATA &row, int tab, int index, bool burst, bool lock, uint state) {
            auto copy = row; copy.Burst = burst; copy.Lock = lock; copy.LockState = state;
            runtime.append(copy); sources.append(ActiveKeyMappingRowSourceInfo{tab, index});
        };
        add(normalData->first(), normal, 0, true, true, LOCK_STATE_LOCKON);
        add(commonData->first(), common, 0, true, false, LOCK_STATE_LOCKON_PLUS);
        add(commonData->last(), common, 1, false, true, LOCK_STATE_LOCKON);
        add(normalData->first(), -1, 0, false, false, LOCK_STATE_LOCKOFF);
        add(normalData->first(), normal, 99, false, false, LOCK_STATE_LOCKOFF);
        add(normalData->first(), 99, 0, false, false, LOCK_STATE_LOCKOFF);
        auto empty = normalData->first(); empty.Original_Key.clear();
        add(empty, normal, 0, false, false, LOCK_STATE_LOCKOFF);
        auto mismatch = commonData->first(); mismatch.Original_Key = QStringLiteral("F24");
        add(mismatch, common, 0, false, true, LOCK_STATE_LOCKON_PLUS);
        runtime.append(normalData->first());
        QKeyMapper::s_ActiveKeyMappingDataList = runtime;
        QKeyMapper::s_ActiveKeyMappingRowSourceInfoList = sources;
        QKeyMapper::s_LastActiveKeyMappingDataList = runtime;
        QKeyMapper::s_LastActiveKeyMappingRowSourceInfoList = sources;
        if (variant == QStringLiteral("last")) {
            for (auto &row : QKeyMapper::s_ActiveKeyMappingDataList) { row.Burst = false; row.Lock = false; row.LockState = LOCK_STATE_LOCKOFF; }
            QKeyMapper::KeyMappingDataList = &QKeyMapper::s_LastActiveKeyMappingDataList;
        } else QKeyMapper::KeyMappingDataList = projected ? &QKeyMapper::s_ActiveKeyMappingDataList : normalData;
        check(!normalData->first().Burst && !normalData->first().Lock && !commonData->first().Burst && !commonData->first().Lock,
            "component runtime records differ from unmodified source rows before the actual GUI Save");
        const auto rowState = [&](const QList<MAP_KEYDATA> &rows) {
            auto values = mapper->serializeCommonMappingData(rows);
            for (int i = 0; i < rows.size(); ++i) {
                auto value = values.at(i).toMap();
                value.insert(QStringLiteral("runtimeLockState"), rows.at(i).LockState);
                value.insert(QStringLiteral("pureOriginal"), rows.at(i).Pure_OriginalKeys);
                value.insert(QStringLiteral("pureMapping"), rows.at(i).Pure_MappingKeys);
                value.insert(QStringLiteral("pureKeyUp"), rows.at(i).Pure_MappingKeys_KeyUp);
                values[i] = value;
            }
            return values;
        };
        const auto sourceBefore = rowState(*normalData), commonBefore = rowState(*commonData);
        const auto backupBefore = rowState(mapper->m_CommonMappingData);
        const auto activeBefore = rowState(QKeyMapper::s_ActiveKeyMappingDataList), lastBefore = rowState(QKeyMapper::s_LastActiveKeyMappingDataList);
        const auto pointerBefore = QKeyMapper::KeyMappingDataList;
        const bool dirty = mapper->m_SaveSettingDirty;
        const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
        auto expectedNormal = *normalData, expectedCommon = *commonData;
        if (projected) {
            expectedNormal[0].Burst = true; expectedNormal[0].Lock = true; expectedNormal[0].LockState = LOCK_STATE_LOCKON;
            expectedCommon[0].Burst = false; expectedCommon[0].Lock = true; expectedCommon[0].LockState = LOCK_STATE_LOCKON_PLUS;
            expectedCommon[1].Burst = false; expectedCommon[1].Lock = true; expectedCommon[1].LockState = LOCK_STATE_LOCKON;
        }
        const auto normalRows = mapper->collectMappingRowsForSave(normal), commonRows = mapper->collectCommonRowsForSave();
        check(rowState(normalRows) == rowState(expectedNormal) && rowState(commonRows) == rowState(expectedCommon)
            && rowState(mapper->collectMappingRowsForSave(normal)) == rowState(normalRows)
            && rowState(mapper->collectCommonRowsForSave()) == rowState(commonRows),
            "readonly row copies match independent three-field projection, source priority and repeated values without losing other fields");
        preparedValues = mapper->collectMappingTableSaveValues(true);
        const auto repeated = mapper->collectMappingTableSaveValues(true);
        bool typed = preparedValues.keys() == repeated.keys() && preparedValues.size() == 97;
        for (auto it = preparedValues.begin(); it != preparedValues.end(); ++it) typed = typed
            && it.value() == repeated.value(it.key()) && it.value().userType() == repeated.value(it.key()).userType();
        preparedCommon = mapper->serializeCommonMappingData(commonRows);
        check(typed && preparedValues.value(QString::fromLatin1(KEYMAPDATA_BURST)).toString()
            == (projected ? QStringLiteral("ON|OFF#OFF") : QStringLiteral("OFF|OFF#OFF")),
            "existing 97-field encoder accepts projected copies with unchanged Qt types and ordered keys");
        check(mapper->collectMappingRowsForSave(-1).isEmpty() && mapper->collectMappingRowsForSave(99).isEmpty(),
            "invalid tab indices return no prepared rows");
        if (!projected) {
            QKeyMapper::s_KeyMappingTabInfoList[common].KeyMappingData = Q_NULLPTR;
            const auto missing = mapper->collectMappingRowsForSave(common), fallback = mapper->collectCommonRowsForSave();
            QKeyMapper::s_KeyMappingTabInfoList[common].KeyMappingData = commonData;
            check(missing.isEmpty() && rowState(fallback) == backupBefore,
                "component missing common source preserves the prior standalone backup without an implicit synchronization");
        }
        check(disk() == before && mapper->m_SaveSettingDirty == dirty && mapper->m_MappingLoadGeneration == load
            && mapper->m_AutomationSourceEpoch == epoch && QKeyMapper::KeyMappingDataList == pointerBefore
            && rowState(*normalData) == sourceBefore && rowState(*commonData) == commonBefore
            && rowState(mapper->m_CommonMappingData) == backupBefore && rowState(QKeyMapper::s_ActiveKeyMappingDataList) == activeBefore
            && rowState(QKeyMapper::s_LastActiveKeyMappingDataList) == lastBefore,
            "preparation changes no disk, dirty, generations, pointer, source, runtime or stale backup");
        clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    }
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini); ini.sync();
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == target
        && mapper->m_LoadedMappingSettingGroup == target && !mapper->m_SaveSettingDirty,
        "actual GUI Save or independent cold load restores the intended profile");
    check(ini.value(prefix + KEYMAPDATA_BURST).toString() == (projected ? QStringLiteral("ON|OFF#OFF") : QStringLiteral("OFF|OFF#OFF"))
        && ini.value(prefix + KEYMAPDATA_LOCK).toString() == (projected ? QStringLiteral("ON|ON#ON") : QStringLiteral("OFF|OFF#OFF")),
        "GUI persists selected runtime projection only, skipping invalid, empty and unmatched records with last binding winning");
    const auto stored = ini.value(prefix + COMMONMAPPINGDATA).toList();
    check(stored.size() == 2 && !stored.first().toMap().value(KEYMAPDATA_BURST).toBool()
        && stored.first().toMap().value(KEYMAPDATA_LOCK).toBool() == projected
        && stored.last().toMap().value(KEYMAPDATA_LOCK).toBool() == projected
        && stored.first().toMap().value(KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("F13")
        && mapper->m_CommonMappingData.size() == 2,
        "GUI syncs the actual attached common source after runtime projection instead of retaining stale backup");
    if (!cold) {
        bool persisted = ini.value(prefix + COMMONMAPPINGDATA).toList() == preparedCommon;
        for (auto it = preparedValues.begin(); it != preparedValues.end(); ++it) persisted = persisted
            && ini.contains(prefix + it.key()) && ini.value(prefix + it.key()) == it.value();
        check(persisted, "original GUI Save writes every prepared mapping and common value without synchronizing during preview");
    }
    if (cold) check(disk() == before, "independent preparation cold read does not rewrite INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete preparation INI matches independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}, {QStringLiteral("artificial_runtime_dependencies"), true}};
}

QJsonObject QkmMappingAdditionTestAccess::saveTarget(QKeyMapper *mapper, bool cold)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    const QString variant = qEnvironmentVariable("QKM_LIFECYCLE_TARGET_VARIANT");
    const QStringList variants{QStringLiteral("empty"), QStringLiteral("invalid"), QStringLiteral("reserved"), QStringLiteral("no"),
        QStringLiteral("cancel"), QStringLiteral("yes"), QStringLiteral("current"), QStringLiteral("new"), QStringLiteral("global")};
    if (!variants.contains(variant) || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) return {{QStringLiteral("passed"), false}};
    const bool global = variant == QStringLiteral("global");
    const bool overwrite = variant == QStringLiteral("no") || variant == QStringLiteral("cancel") || variant == QStringLiteral("yes");
    const bool success = global || variant == QStringLiteral("yes") || variant == QStringLiteral("current") || variant == QStringLiteral("new");
    const QString source = global ? QString::fromLatin1(GROUPNAME_GLOBALSETTING) : QStringLiteral("Target79Seed");
    const QString group = global ? source : (overwrite ? QStringLiteral("Existing79")
        : (variant == QStringLiteral("current") ? source : QStringLiteral("Target79Saved")));
    const QString requested = variant == QStringLiteral("empty") ? QStringLiteral("   ")
        : (variant == QStringLiteral("invalid") ? QStringLiteral("bad[]=/\\")
        : (variant == QStringLiteral("reserved") ? QString::fromLatin1(GROUPNAME_GLOBALSETTING)
        : (variant == QStringLiteral("new") ? QStringLiteral("  Target79Saved  ") : group)));
    const auto disk = [] { QFile file(QString::fromLatin1(CONFIG_FILENAME)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const QByteArray before = disk();
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
    if (!name || !save) return {{QStringLiteral("passed"), false}};
    check(!before.isEmpty() && mapper->m_LoadedMappingSettingGroup == (cold && success ? group : source)
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "save-target fixture is independently loaded and remains idle");
    const quint64 load = mapper->m_MappingLoadGeneration, epoch = mapper->m_AutomationSourceEpoch;
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    if (!cold) {
        if (!global) {
            name->setFocus();
            QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
            QCoreApplication::sendEvent(name, &select); QCoreApplication::sendEvent(name, &selected);
            for (const QChar character : requested) {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
                QCoreApplication::sendEvent(name, &press); QCoreApplication::sendEvent(name, &release);
            }
            check(name->text() == requested, "Qt editor events enter the exact requested save name");
        }
        QCoreApplication::sendPostedEvents(mapper, QEvent::MetaCall);
        const bool dirty = mapper->m_SaveSettingDirty;
        const auto groups = global ? QStringList() : ini.childGroups();
        const auto target = mapper->analyzeSettingSaveTarget(requested, source, global, groups);
        const auto repeated = mapper->analyzeSettingSaveTarget(requested, source, global, groups);
        using TargetError = QKeyMapper::SettingSaveTarget::Error;
        const auto error = variant == QStringLiteral("empty") ? TargetError::EmptyName
            : (variant == QStringLiteral("invalid") ? TargetError::InvalidCharacters
            : (variant == QStringLiteral("reserved") ? TargetError::GlobalSelectionRequired : TargetError::None));
        check(target.error == error && target.error == repeated.error && target.errorMessage == repeated.errorMessage
            && target.settingName == repeated.settingName && target.createNewSetting == repeated.createNewSetting
            && target.requiresOverwriteConfirmation == repeated.requiresOverwriteConfirmation && target.saveGlobalSetting == repeated.saveGlobalSetting
            && (error != TargetError::None || (target.ok() && target.settingName == group && target.saveGlobalSetting == global
                && target.createNewSetting == (variant == QStringLiteral("new")) && target.requiresOverwriteConfirmation == overwrite)),
            "explicit save-target analysis retains error, normalization and all target decisions without prompting");
        if (variant == QStringLiteral("invalid")) {
            const auto newline = mapper->analyzeSettingSaveTarget(QStringLiteral("mid\nline"), source, false, groups);
            const auto localized = mapper->analyzeSettingSaveTarget(QKeyMapper::tr(DISPLAYNAME_GLOBALSETTING), source, false, groups);
            const auto missingCurrent = mapper->analyzeSettingSaveTarget(QStringLiteral("Removed79"), QStringLiteral("Removed79"), false, {});
            check(newline.error == TargetError::InvalidCharacters && localized.error == TargetError::GlobalSelectionRequired
                && missingCurrent.ok() && !missingCurrent.createNewSetting && !missingCurrent.requiresOverwriteConfirmation,
                "component name boundaries retain midline newline, localized global and missing-current-group semantics");
        }
        check(disk() == before && mapper->m_SaveSettingDirty == dirty && mapper->m_LoadedMappingSettingGroup == source
            && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch,
            "target analysis changes no disk, dirty, loaded group or source/load generation");
        int replies = 0;
        int renameReplies = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            if (box->objectName() == QLatin1String("settingRenameSaveConfirmBox")) {
                if (auto *saveAs = box->findChild<QPushButton *>(QStringLiteral("saveAsNewButton"))) {
                    answer.stop(); ++renameReplies; clickMappingButton(saveAs);
                }
                return;
            }
            if (!box->button(QMessageBox::No)) return;
            answer.stop(); ++replies;
            if (variant == QStringLiteral("cancel")) {
                QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier), release(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
                QCoreApplication::sendEvent(box, &press); QCoreApplication::sendEvent(box, &release);
            } else clickMappingButton(box->button(variant == QStringLiteral("yes") ? QMessageBox::Yes : QMessageBox::No));
        });
        answer.start(10);
        clickMappingButton(save);
        answer.stop();
        check(replies == (overwrite ? 1 : 0) && renameReplies == (variant == QStringLiteral("new") ? 1 : 0),
            "only a different existing target asks for overwrite and a new name on a selected profile asks rename-or-save-as");
        if (!success) check(disk() == before && mapper->m_LoadedMappingSettingGroup == source && mapper->m_SaveSettingDirty == dirty
            && mapper->m_MappingLoadGeneration == load && mapper->m_AutomationSourceEpoch == epoch,
            "invalid name, refusal and cancellation change no disk, loaded target, dirty or source/load generation");
    }
    ini.sync();
    const QString expected = success ? group : source;
    check(ini.status() == QSettings::NoError && ini.value(SETTINGSELECT).toString() == expected && mapper->m_LoadedMappingSettingGroup == expected,
        "actual selected disk and loaded groups match the accepted or refused target");
    if (success) check(!mapper->m_SaveSettingDirty && ini.value(group + QLatin1Char('/') + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("A")
        && ini.value(group + QLatin1Char('/') + KEYMAPDATA_MAPPINGKEYS).toString() == QStringLiteral("B"),
        "successful GUI save or cold load persists and restores the intended mapping");
    else check(disk() == before && ini.value(QStringLiteral("Existing79/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("Q"),
        "refused operations preserve both the original file and the different stored profile");
    if (cold) check(disk() == before, "independent target cold read does not rewrite the INI");
    const QString baseline = qEnvironmentVariable("QKM_LIFECYCLE_SAVE_BASELINE");
    if (!baseline.isEmpty()) {
        QDir parent(QCoreApplication::applicationDirPath()); parent.cdUp();
        if (QFileInfo(baseline).absolutePath() != parent.absolutePath() || !QFileInfo(baseline).fileName().startsWith(QStringLiteral("baseline-"))) return {{QStringLiteral("passed"), false}};
        QFile original(baseline);
        check(original.open(QIODevice::ReadOnly) && original.readAll() == disk(), "complete save-target INI matches the independent old GUI baseline");
    }
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("variant"), variant},
        {QStringLiteral("saved_key_count"), ini.allKeys().size()}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::renameSettingsGui(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        return {{QStringLiteral("passed"), false}};
    }
    const QString path = QFileInfo(QString::fromLatin1(CONFIG_FILENAME)).absoluteFilePath();
    const auto disk = [&] { QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    const auto readOrder = [&] {
        QSettings s(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(s); s.sync();
        return s.value(QString::fromLatin1(SETTINGSELECT_ORDER_LIST)).toStringList();
    };
    const auto readGroups = [&] {
        QSettings s(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(s); s.sync();
        return s.childGroups();
    };
    const auto coldReadIni = [&](QStringList &groupsOut, QVariantMap &valuesOut) -> bool {
        groupsOut.clear();
        valuesOut.clear();
        const QByteArray bytes = disk();
        if (bytes.isEmpty()) return false;
        QTemporaryDir dir(QDir::tempPath() + QStringLiteral("/QkmColdIniCheck-XXXXXX"));
        if (!dir.isValid()) return false;
        const QString copyPath = dir.filePath(QStringLiteral("cold.ini"));
        QFile copy(copyPath);
        if (!copy.open(QIODevice::WriteOnly | QIODevice::Truncate)
            || copy.write(bytes) != bytes.size() || !copy.flush()) return false;
        copy.close();
        QSettings cold(copyPath, QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(cold);
        if (cold.status() != QSettings::NoError) return false;
        groupsOut = cold.childGroups();
        const QStringList keys = cold.allKeys();
        for (const QString &k : keys) valuesOut.insert(k, cold.value(k));
        return cold.status() == QSettings::NoError;
    };
    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
    auto *selector = mapper->findChild<QComboBox *>(QStringLiteral("settingselectComboBox"));
    if (!name || !save || !selector) return {{QStringLiteral("passed"), false}};

    // Separate-process cold-start verification for the final INI produced by the main rename run.
    if (qEnvironmentVariableIntValue("QKM_LIFECYCLE_RENAME_COLD") == 1) {
        const QByteArray rawIni = disk();
        QStringList coldGroups;
        QVariantMap coldValues;
        const bool coldOk = coldReadIni(coldGroups, coldValues);
        const int curTabIdx = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
        const QString curTabName = (curTabIdx >= 0 && curTabIdx < QKeyMapper::s_KeyMappingTabInfoList.size())
            ? QKeyMapper::s_KeyMappingTabInfoList.at(curTabIdx).TabName
            : QString();
        check(coldOk && mapper->m_LoadedMappingSettingGroup == QStringLiteral("multitabrenamed")
            && mapper->currentSettingSelectGroupName() == QStringLiteral("multitabrenamed")
            && name->text() == QStringLiteral("multitabrenamed")
            && curTabName == QStringLiteral("Tab2")
            && !QKeyMapper::isCommonMappingTabIndex(curTabIdx)
            && rawIni.contains("[multitabrenamed]")
            && !rawIni.contains("[MultiTabRenamed]")
            && !rawIni.contains("[MultiTabRename]")
            && coldGroups.contains(QStringLiteral("multitabrenamed"))
            && !coldGroups.contains(QStringLiteral("MultiTabRenamed"))
            && !coldGroups.contains(QStringLiteral("MultiTabRename"))
            && coldValues.value(QStringLiteral("multitabrenamed/") + MAPPINGTABLE_LASTTABNAME).toString() == QStringLiteral("Tab2")
            && coldValues.value(QStringLiteral("multitabrenamed/") + PROCESSINFO_FILEPATH).toString() == QStringLiteral("C:/Games/MultiTab/app.exe"),
            "separate-process cold startup restores case-renamed setting, last normal tab Tab2, and preserved FilePath");
        return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
            {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
    }

    const auto enterName = [](QLineEdit *editor, const QString &text) {
        editor->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier), selected(QEvent::KeyRelease, Qt::Key_A, Qt::ControlModifier);
        QCoreApplication::sendEvent(editor, &select); QCoreApplication::sendEvent(editor, &selected);
        for (const QChar character : text) {
            QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(character)), release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(character));
            QCoreApplication::sendEvent(editor, &press); QCoreApplication::sendEvent(editor, &release);
        }
    };

    const bool fixtureReady = (mapper->m_LoadedMappingSettingGroup == QStringLiteral("RenameTarget")
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE
        && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("RenameTarget"), QStringLiteral("LastOrder")});
    check(fixtureReady, "rename fixture starts on RenameTarget with custom three-item order");
    if (!fixtureReady) {
        return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks},
            {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
    }

    // 1. Blank setting selection must NOT trigger the three-way rename prompt.
    check(mapper->selectEmptySettingGroup() && selector->currentIndex() == EMPTYSETTING_INDEX,
        "selecting empty setting resets combo index to EMPTYSETTING_INDEX");
    *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{mapper->createDefaultKeyMappingData(QStringLiteral("G"), QStringLiteral("H"), false)};
    enterName(name, QStringLiteral("BlankCreated"));
    bool createdBlank = false;
    {
        int unexpectedPopups = 0;
        QTimer watcher;
        QObject::connect(&watcher, &QTimer::timeout, mapper, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                watcher.stop(); ++unexpectedPopups; box->reject();
            }
        });
        watcher.start(10);
        const auto outcome = mapper->saveKeyMapSettingWithResult(false);
        watcher.stop();
        createdBlank = outcome.diskSaved && outcome.settingName == QStringLiteral("BlankCreated");
        check(unexpectedPopups == 0 && outcome.reloaded && outcome.settingName == QStringLiteral("BlankCreated")
            && readGroups().contains(QStringLiteral("BlankCreated"))
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("RenameTarget"), QStringLiteral("LastOrder"), QStringLiteral("BlankCreated")},
            "blank setting saves directly as a new setting without any rename prompt");
    }

    // Remove BlankCreated only if created by this run, so order returns to 3 items.
    if (createdBlank) {
        check(mapper->removeSettingByIndex(mapper->findSettingSelectIndexByGroupName(QStringLiteral("BlankCreated")), false, true),
            "cleanup BlankCreated restores three-item order");
    }
    mapper->setCurrentSettingSelectByGroupName(QStringLiteral("RenameTarget"));
    check(mapper->loadSelectedSettingGroup(QStringLiteral("RenameTarget")) == QStringLiteral("RenameTarget")
        && name->text() == QStringLiteral("RenameTarget"),
        "reloaded RenameTarget before rename-save branches");

    // 2. Cancel branch on three-way rename prompt leaves disk and dirty state untouched.
    enterName(name, QStringLiteral("RenameCancelledName"));
    const QByteArray beforeCancel = disk();
    const bool dirtyBeforeCancel = mapper->m_SaveSettingDirty;
    {
        int prompts = 0;
        bool defaultIsRename = false;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) return;
            auto *renameBtn = box->findChild<QPushButton *>(QStringLiteral("renameSaveButton"));
            auto *cancelBtn = box->findChild<QPushButton *>(QStringLiteral("cancelRenameSaveButton"));
            if (!renameBtn || !cancelBtn) return;
            answer.stop(); ++prompts;
            defaultIsRename = (box->defaultButton() == renameBtn);
            clickMappingButton(cancelBtn);
        });
        answer.start(10);
        const auto outcome = mapper->saveKeyMapSettingWithResult(false);
        answer.stop();
        check(prompts == 1 && defaultIsRename
            && outcome.failure == QKeyMapper::SettingSaveResult::Failure::RenameCancelled
            && !outcome.diskSaved && disk() == beforeCancel
            && mapper->m_LoadedMappingSettingGroup == QStringLiteral("RenameTarget")
            && mapper->m_SaveSettingDirty == dirtyBeforeCancel,
            "cancel on rename-or-save-as prompt preserves disk, loaded group and dirty state");
    }

    // 3. Save-as-New branch preserves original and appends new setting to order list.
    enterName(name, QStringLiteral("RenameCopy"));
    bool createdCopy = false;
    {
        const int prompts = clickSaveAsNewPromptIfShown(mapper, [&] {
            const auto outcome = mapper->saveKeyMapSettingWithResult(false);
            createdCopy = outcome.diskSaved && outcome.settingName == QStringLiteral("RenameCopy");
            check(outcome.reloaded && outcome.settingName == QStringLiteral("RenameCopy"),
                "save-as-new branch saves and reloads RenameCopy");
        });
        const QStringList groupsAfterCopy = readGroups();
        check(prompts == 1 && groupsAfterCopy.contains(QStringLiteral("RenameTarget"))
            && groupsAfterCopy.contains(QStringLiteral("RenameCopy"))
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("RenameTarget"), QStringLiteral("LastOrder"), QStringLiteral("RenameCopy")},
            "save-as-new keeps original setting and appends copy to custom order");
    }
    if (createdCopy) {
        check(mapper->removeSettingByIndex(mapper->findSettingSelectIndexByGroupName(QStringLiteral("RenameCopy")), false, true),
            "cleanup RenameCopy restores baseline");
    }
    mapper->setCurrentSettingSelectByGroupName(QStringLiteral("RenameTarget"));
    check(mapper->loadSelectedSettingGroup(QStringLiteral("RenameTarget")) == QStringLiteral("RenameTarget"),
        "reloaded RenameTarget for rename-and-save test");

    // 4. Rename & Save branch removes old group, preserves in-place order, saves edits and updates m_LastAutoMatchedSetting.
    mapper->m_LastAutoMatchedSetting = QStringLiteral("RenameTarget");
    if (QKeyMapper::KeyMappingDataList && !QKeyMapper::KeyMappingDataList->isEmpty()) {
        QKeyMapper::KeyMappingDataList->first().Mapping_Keys = QStringList{QStringLiteral("C")};
        QKeyMapper::KeyMappingDataList->first().Pure_MappingKeys = QStringList{QStringLiteral("C")};
    }
    enterName(name, QStringLiteral("RenameTarget_New"));
    {
        int prompts = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) return;
            if (auto *renameBtn = box->findChild<QPushButton *>(QStringLiteral("renameSaveButton"))) {
                answer.stop(); ++prompts; clickMappingButton(renameBtn);
            }
        });
        answer.start(10);
        const auto outcome = mapper->saveKeyMapSettingWithResult(false);
        answer.stop();
        QSettings ini(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini); ini.sync();
        const QStringList groupsAfterRename = ini.childGroups();
        check(prompts == 1 && outcome.reloaded && outcome.settingName == QStringLiteral("RenameTarget_New")
            && !groupsAfterRename.contains(QStringLiteral("RenameTarget"))
            && groupsAfterRename.contains(QStringLiteral("RenameTarget_New"))
            && ini.value(QString::fromLatin1(SETTINGSELECT)).toString() == QStringLiteral("RenameTarget_New")
            && ini.value(QStringLiteral("RenameTarget_New/") + KEYMAPDATA_MAPPINGKEYS).toString() == QStringLiteral("C")
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("RenameTarget_New"), QStringLiteral("LastOrder")}
            && mapper->m_LoadedMappingSettingGroup == QStringLiteral("RenameTarget_New")
            && name->text() == QStringLiteral("RenameTarget_New") && !mapper->m_SaveSettingDirty
            && mapper->m_LastAutoMatchedSetting == QStringLiteral("RenameTarget_New"),
            "rename-and-save removes old group, preserves custom order slot, persists edits and updates auto-match record");
    }

    // 5. Case-only rename via top input box renames in-place without prompting and writes exact new section casing on Windows.
    enterName(name, QStringLiteral("renametarget_new"));
    {
        int unexpectedPopups = 0;
        QTimer watcher;
        QObject::connect(&watcher, &QTimer::timeout, mapper, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                watcher.stop(); ++unexpectedPopups; box->reject();
            }
        });
        watcher.start(10);
        const auto outcome = mapper->saveKeyMapSettingWithResult(false);
        watcher.stop();
        const QByteArray rawIni = disk();
        const QStringList groupsAfterCase = readGroups();
        check(unexpectedPopups == 0 && outcome.reloaded && outcome.settingName == QStringLiteral("renametarget_new")
            && groupsAfterCase.contains(QStringLiteral("renametarget_new"))
            && !groupsAfterCase.contains(QStringLiteral("RenameTarget_New"))
            && rawIni.contains("[renametarget_new]") && !rawIni.contains("[RenameTarget_New]")
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("renametarget_new"), QStringLiteral("LastOrder")}
            && mapper->m_LastAutoMatchedSetting == QStringLiteral("renametarget_new"),
            "case-only rename saves in-place without modal prompt and writes exact new section casing");
    }

    // 6. Case-insensitive conflict with another existing setting prompts overwrite confirmation and leaves both intact on No.
    enterName(name, QStringLiteral("firstorder"));
    const QByteArray beforeConflict = disk();
    {
        int overwritePrompts = 0;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box && box->button(QMessageBox::No)) { answer.stop(); ++overwritePrompts; clickMappingButton(box->button(QMessageBox::No)); }
        });
        answer.start(10);
        const auto outcome = mapper->saveKeyMapSettingWithResult(false);
        answer.stop();
        check(overwritePrompts == 1 && outcome.failure == QKeyMapper::SettingSaveResult::Failure::OverwriteCancelled
            && disk() == beforeConflict && mapper->m_LoadedMappingSettingGroup == QStringLiteral("renametarget_new"),
            "case-insensitive collision with another profile triggers overwrite confirmation without deleting current profile");
    }

    // Restore name editor to current name and mark dirty to test pure in-place rename preserving unsaved edits.
    {
        QScopedValueRollback<bool> loading(mapper->loadSetting_flag, true);
        name->setText(QStringLiteral("renametarget_new"));
    }
    if (QKeyMapper::KeyMappingDataList && !QKeyMapper::KeyMappingDataList->isEmpty()) {
        QKeyMapper::KeyMappingDataList->first().Mapping_Keys = QStringList{QStringLiteral("Z")};
        QKeyMapper::KeyMappingDataList->first().Pure_MappingKeys = QStringList{QStringLiteral("Z")};
    }
    mapper->markSaveSettingDirty();
    check(mapper->m_SaveSettingDirty, "unsaved mapping edit marks current setting dirty before popup rename");

    // 7. Non-current setting pure rename preserves current selection, unsaved edits, and custom order.
    check(mapper->renameSettingByName(QStringLiteral("LastOrder"), QStringLiteral("LastOrder_Renamed"), false),
        "non-current setting pure rename succeeds");
    {
        QSettings ini(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini); ini.sync();
        check(!ini.childGroups().contains(QStringLiteral("LastOrder"))
            && ini.childGroups().contains(QStringLiteral("LastOrder_Renamed"))
            && ini.value(QStringLiteral("LastOrder_Renamed/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("X")
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("renametarget_new"), QStringLiteral("LastOrder_Renamed")}
            && mapper->currentSettingSelectGroupName() == QStringLiteral("renametarget_new")
            && mapper->m_LoadedMappingSettingGroup == QStringLiteral("renametarget_new")
            && mapper->m_SaveSettingDirty
            && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == QStringList{QStringLiteral("Z")},
            "non-current rename preserves its stored keys, custom order slot and current dirty draft");
    }

    // 8. Interactive rename dialog on current dirty setting shows read-only original name, rejects invalid/reserved/duplicate inline, then renames preserving dirty draft.
    const quint64 epochBeforeDialog = mapper->m_AutomationSourceEpoch;
    {
        bool sawOriginalReadOnly = false;
        bool sawInvalidError = false;
        bool sawReservedError = false;
        bool sawDuplicateError = false;
        int stage = 0;
        QTimer driver;
        QObject::connect(&driver, &QTimer::timeout, mapper, [&] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg || dlg->objectName() != QLatin1String("renameSettingDialog")) return;
            auto *origEdit = dlg->findChild<QLineEdit *>(QStringLiteral("renameSettingOriginalLineEdit"));
            auto *origLabel = dlg->findChild<QLabel *>(QStringLiteral("renameSettingOriginalLabel"));
            auto *edit = dlg->findChild<QLineEdit *>(QStringLiteral("renameSettingLineEdit"));
            auto *err = dlg->findChild<QLabel *>(QStringLiteral("renameSettingErrorLabel"));
            auto *okBtn = dlg->findChild<QPushButton *>(QStringLiteral("renameSettingOkButton"));
            if (!origEdit || !origLabel || !edit || !err || !okBtn) return;
            if (stage == 0) {
                stage = 1;
                sawOriginalReadOnly = origEdit->isReadOnly()
                    && origEdit->text() == QStringLiteral("renametarget_new")
                    && !origLabel->text().isEmpty();
                edit->setText(QStringLiteral("bad[]"));
                clickMappingButton(okBtn);
                sawInvalidError = err->isVisible() && !err->text().isEmpty();
                edit->setText(QStringLiteral("general"));
                clickMappingButton(okBtn);
                sawReservedError = err->isVisible() && !err->text().isEmpty();
                edit->setText(QStringLiteral("firstorder"));
                clickMappingButton(okBtn);
                sawDuplicateError = err->isVisible() && !err->text().isEmpty();
                edit->setText(QStringLiteral("Current_Renamed"));
                driver.stop();
                clickMappingButton(okBtn);
            }
        });
        driver.start(10);
        QString renamedOut;
        const bool ok = mapper->renameSettingInteractively(QStringLiteral("renametarget_new"), &renamedOut);
        driver.stop();
        QSettings ini(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(ini); ini.sync();
        check(ok && renamedOut == QStringLiteral("Current_Renamed")
            && sawOriginalReadOnly && sawInvalidError && sawReservedError && sawDuplicateError
            && !ini.childGroups().contains(QStringLiteral("renametarget_new"))
            && ini.childGroups().contains(QStringLiteral("Current_Renamed"))
            && ini.value(QString::fromLatin1(SETTINGSELECT)).toString() == QStringLiteral("Current_Renamed")
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("Current_Renamed"), QStringLiteral("LastOrder_Renamed")}
            && mapper->currentSettingSelectGroupName() == QStringLiteral("Current_Renamed")
            && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Current_Renamed")
            && name->text() == QStringLiteral("Current_Renamed")
            && mapper->m_SaveSettingDirty
            && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == QStringList{QStringLiteral("Z")}
            && mapper->m_LastAutoMatchedSetting == QStringLiteral("Current_Renamed")
            && mapper->m_AutomationSourceEpoch == epochBeforeDialog + 1,
            "interactive rename shows read-only original name, validates inline, updates disk/order/selection/epoch and preserves unsaved draft");
    }

    // 9. Case-only pure rename via renameSettingByName updates exact INI section casing.
    check(mapper->renameSettingByName(QStringLiteral("Current_Renamed"), QStringLiteral("current_renamed"), false),
        "case-only pure rename succeeds");
    {
        const QByteArray rawIni = disk();
        check(rawIni.contains("[current_renamed]") && !rawIni.contains("[Current_Renamed]")
            && readGroups().contains(QStringLiteral("current_renamed"))
            && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("current_renamed"), QStringLiteral("LastOrder_Renamed")},
            "case-only pure rename writes exact new INI casing and keeps custom order");
    }

    // 10. Write-failure rollback in renameSettingByName does not leak pending keys into shared QSettings cache.
    {
        QVariantMap beforeLockValues;
        {
            QSettings reader(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(reader);
            for (const QString &k : reader.allKeys()) beforeLockValues.insert(k, reader.value(k));
        }
        HANDLE blocker = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, FILE_SHARE_READ,
                                     nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const auto releaseBlocker = qScopeGuard([&] { if (blocker != INVALID_HANDLE_VALUE) CloseHandle(blocker); });
        check(blocker != INVALID_HANDLE_VALUE, "acquired read-only lock to test rename write failure");
        const bool failed = !mapper->renameSettingByName(QStringLiteral("FirstOrder"), QStringLiteral("FirstOrder_Failed"), false);
        if (blocker != INVALID_HANDLE_VALUE) { CloseHandle(blocker); blocker = INVALID_HANDLE_VALUE; }
        QSettings afterReader(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(afterReader); afterReader.sync();
        QVariantMap afterLockValues;
        for (const QString &k : afterReader.allKeys()) afterLockValues.insert(k, afterReader.value(k));
        check(failed && afterReader.status() == QSettings::NoError && afterLockValues == beforeLockValues
            && afterReader.childGroups().contains(QStringLiteral("FirstOrder"))
            && !afterReader.childGroups().contains(QStringLiteral("FirstOrder_Failed")),
            "failed pure rename rolls back shared QSettings pending cache cleanly");
    }

    // 11. Popup F2 shortcut opens rename dialog and refreshes popup on renamed group.
    {
        selector->showPopup();
        QCoreApplication::processEvents();
        QWidget *popup = QApplication::activePopupWidget();
        auto *searchEdit = popup ? popup->findChild<QLineEdit *>() : Q_NULLPTR;
        check(popup != Q_NULLPTR && popup->isVisible() && searchEdit != Q_NULLPTR,
            "setting select custom popup opens for F2 rename check");
        if (popup && searchEdit) {
            bool renamedViaF2 = false;
            QTimer driver;
            QObject::connect(&driver, &QTimer::timeout, mapper, [&] {
                auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dlg || dlg->objectName() != QLatin1String("renameSettingDialog")) return;
                auto *edit = dlg->findChild<QLineEdit *>(QStringLiteral("renameSettingLineEdit"));
                auto *okBtn = dlg->findChild<QPushButton *>(QStringLiteral("renameSettingOkButton"));
                if (!edit || !okBtn) return;
                driver.stop();
                renamedViaF2 = true;
                edit->setText(QStringLiteral("Current_F2_Renamed"));
                clickMappingButton(okBtn);
            });
            driver.start(10);
            QKeyEvent f2Press(QEvent::KeyPress, Qt::Key_F2, Qt::NoModifier);
            QKeyEvent f2Release(QEvent::KeyRelease, Qt::Key_F2, Qt::NoModifier);
            QCoreApplication::sendEvent(searchEdit, &f2Press);
            QCoreApplication::sendEvent(searchEdit, &f2Release);
            driver.stop();
            selector->hidePopup();
            check(renamedViaF2 && mapper->currentSettingSelectGroupName() == QStringLiteral("Current_F2_Renamed")
                && readGroups().contains(QStringLiteral("Current_F2_Renamed"))
                && !readGroups().contains(QStringLiteral("current_renamed")),
                "F2 inside setting select popup renames highlighted setting cleanly");
        }
    }

    // 12. Verify compiled EN/ZH/JA QM files load and resolve all 12 approved strings via QTranslator.
    const QString translationsDir = qEnvironmentVariable("QKM_TRANSLATIONS_DIR");
    if (!translationsDir.isEmpty()) {
        struct TranslationCheck { const char *source; const char *en; const char *zh; const char *ja; };
        const QList<TranslationCheck> entries = {
            {"The setting name has been changed from \"%1\" to \"%2\".",
             "The setting name has been changed from \"%1\" to \"%2\".",
             "设定名称已从「%1」更改为「%2」。",
             "設定名が「%1」から「%2」に変更されました。"},
            {"Do you want to rename the current setting, or save it as a new setting?",
             "Do you want to rename the current setting, or save it as a new setting?",
             "是否重命名当前设定并保存，还是另存为新的设定？",
             "現在の設定名を変更して保存しますか、それとも新しい設定として保存しますか？"},
            {"Rename & Save", "Rename & Save", "重命名保存", "名前変更して保存"},
            {"Save as New", "Save as New", "另存为新设定", "新規設定として保存"},
            {"Cancel", "Cancel", "取消", "キャンセル"},
            {"Rename Setting", "Rename Setting", "重命名设定", "設定名を変更"},
            {"Original setting name:", "Original setting name:", "原设定名称：", "元の設定名："},
            {"New setting name:", "New setting name:", "新设定名称：", "新しい設定名："},
            {"OK", "OK", "确定", "OK"},
            {"Setting \"%1\" already exists.", "Setting \"%1\" already exists.", "设定「%1」已存在。", "設定「%1」は既に存在します。"},
            {"Setting name \"%1\" is reserved. Please enter a different setting name.",
             "Setting name \"%1\" is reserved. Please enter a different setting name.",
             "设定名称「%1」为保留名称，请输入其他设定名称。",
             "設定名「%1」は予約名のため使用できません。別の設定名を入力してください。"},
            {"Rename success : %1 -> %2", "Rename success : %1 -> %2", "重命名成功 : %1 -> %2", "名前変更成功 : %1 -> %2"},
        };
        const QList<QPair<QString, int>> langs = {
            {QStringLiteral("QKeyMapper_en_US.qm"), 0},
            {QStringLiteral("QKeyMapper_zh_CN.qm"), 1},
            {QStringLiteral("QKeyMapper_ja_JP.qm"), 2},
        };
        bool allQmMatched = true;
        for (const auto &lang : langs) {
            QTranslator translator;
            const bool loaded = translator.load(QDir(translationsDir).filePath(lang.first));
            allQmMatched = allQmMatched && loaded;
            for (const auto &entry : entries) {
                const QString expectedText = QString::fromUtf8(lang.second == 0 ? entry.en : (lang.second == 1 ? entry.zh : entry.ja));
                const QString actualText = translator.translate("QKeyMapper", entry.source);
                allQmMatched = allQmMatched && (actualText == expectedText);
            }
        }
        check(allQmMatched, "QTranslator resolves all 12 approved EN/ZH/JA rename strings from compiled QM files");
    }

    // 13. R1-03: Case-insensitive reserved names (Global variants + General) are rejected without prompting or mutating disk/draft,
    // both when [QKeyMapperGlobalSetting] is absent and when it exists; normal global save and legacy [General] rename-out remain intact.
    {
        const auto verifyReservedRejection = [&](const char *phaseLabel) {
            const QStringList candidates = {
                QStringLiteral("qkeymapperglobalsetting"),
                QStringLiteral("QKEYMAPPERGLOBALSETTING"),
                QStringLiteral("globalkeymapping"),
                QKeyMapper::tr(DISPLAYNAME_GLOBALSETTING),
                QStringLiteral("General"),
                QStringLiteral("general"),
                QStringLiteral("GENERAL"),
            };
            const QByteArray diskBefore = disk();
            const QString startupBefore = [&] {
                QSettings s(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(s);
                return s.value(QString::fromLatin1(SETTINGSELECT)).toString();
            }();
            const QStringList orderBefore = readOrder();
            const QString loadedBefore = mapper->m_LoadedMappingSettingGroup;
            const QStringList draftKeysBefore = QKeyMapper::KeyMappingDataList->first().Mapping_Keys;
            bool allRejected = true;
            for (const QString &cand : candidates) {
                // Popup rename entry
                if (mapper->renameSettingByName(loadedBefore, cand, false)) {
                    allRejected = false;
                }
                // Top save entry must reject before any overwrite confirmation modal.
                enterName(name, cand);
                int unexpectedModals = 0;
                QTimer watcher;
                QObject::connect(&watcher, &QTimer::timeout, mapper, [&] {
                    if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        watcher.stop(); ++unexpectedModals; box->reject();
                    }
                });
                watcher.start(10);
                const auto outcome = mapper->saveKeyMapSettingWithResult(false);
                watcher.stop();
                if (unexpectedModals != 0 || outcome.failure != QKeyMapper::SettingSaveResult::Failure::InvalidTarget || outcome.diskSaved) {
                    allRejected = false;
                }
            }
            QStringList coldGroups;
            QVariantMap coldValues;
            const bool coldOk = coldReadIni(coldGroups, coldValues);
            check(allRejected && coldOk && disk() == diskBefore
                && coldValues.value(QString::fromLatin1(SETTINGSELECT)).toString() == startupBefore
                && readOrder() == orderBefore
                && mapper->m_LoadedMappingSettingGroup == loadedBefore
                && QKeyMapper::KeyMappingDataList->first().Mapping_Keys == draftKeysBefore,
                phaseLabel);
        };

        verifyReservedRejection("R1-03: reserved Global/General case variants rejected when GlobalSetting section is absent");

        // Save normal GlobalSetting so [QKeyMapperGlobalSetting] exists on disk, then re-verify.
        selector->setCurrentIndex(GLOBALSETTING_INDEX);
        check(mapper->loadSelectedSettingGroup(QString::fromLatin1(GROUPNAME_GLOBALSETTING)) == QString::fromLatin1(GROUPNAME_GLOBALSETTING),
            "R1-03: selecting GlobalSetting remains functional");
        const auto globalOutcome = mapper->saveKeyMapSettingWithResult(false);
        check(globalOutcome.reloaded && globalOutcome.settingName == QString::fromLatin1(GROUPNAME_GLOBALSETTING)
            && readGroups().contains(QString::fromLatin1(GROUPNAME_GLOBALSETTING)),
            "R1-03: normal GlobalSetting save succeeds");

        mapper->setCurrentSettingSelectByGroupName(QStringLiteral("Current_F2_Renamed"));
        check(mapper->loadSelectedSettingGroup(QStringLiteral("Current_F2_Renamed")) == QStringLiteral("Current_F2_Renamed"),
            "R1-03: switched back to user setting with GlobalSetting present");
        if (QKeyMapper::KeyMappingDataList && !QKeyMapper::KeyMappingDataList->isEmpty()) {
            QKeyMapper::KeyMappingDataList->first().Mapping_Keys = QStringList{QStringLiteral("Z")};
            QKeyMapper::KeyMappingDataList->first().Pure_MappingKeys = QStringList{QStringLiteral("Z")};
        }
        mapper->markSaveSettingDirty();
        verifyReservedRejection("R1-03: reserved Global/General case variants rejected when GlobalSetting section exists");

        // Legacy [General] (serialized as [%General]) can still be renamed OUT to a valid name.
        {
            QSettings seed(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(seed);
            seed.setValue(QStringLiteral("General/") + KEYMAPDATA_ORIGINALKEYS, QStringLiteral("J"));
            seed.setValue(QStringLiteral("General/") + KEYMAPDATA_MAPPINGKEYS, QStringLiteral("K"));
            seed.setValue(QStringLiteral("General/") + MAPPINGTABLE_TABNAMELIST, QStringList{QStringLiteral("Tab1")});
            seed.sync();
            mapper->rebuildSettingSelectComboBox(seed);
            mapper->setCurrentSettingSelectByGroupName(QStringLiteral("Current_F2_Renamed"));
        }
        const bool migrated = mapper->renameSettingByName(QStringLiteral("General"), QStringLiteral("MigratedFromGeneral"), false);
        QStringList coldGroups;
        QVariantMap coldValues;
        const bool coldOk = coldReadIni(coldGroups, coldValues);
        check(migrated && coldOk
            && !coldGroups.contains(QStringLiteral("General"))
            && coldGroups.contains(QStringLiteral("MigratedFromGeneral"))
            && coldValues.value(QStringLiteral("MigratedFromGeneral/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("J"),
            "R1-03: legacy [General] group can still be renamed out cleanly");
        (void)mapper->removeSettingByIndex(mapper->findSettingSelectIndexByGroupName(QStringLiteral("MigratedFromGeneral")), false, false);
    }

    // 14. R1-02: Rapid case-only renames update persistent m_AutomationSettingsReader and cold disk;
    // write-locked ordinary top rename, case-only popup rename, and case-only top rename all leave disk byte-identical.
    {
        mapper->initializeAutomationSettingsReader();
        check(mapper->m_AutomationSettingsReader != Q_NULLPTR, "R1-02: initialized persistent automation settings reader");

        // Rapid back-to-back case-only renames (same byte length, same timestamp tick).
        const bool popCaseOk = mapper->renameSettingByName(QStringLiteral("Current_F2_Renamed"), QStringLiteral("current_f2_renamed"), false);
        const QStringList readerAfterPop = mapper->m_AutomationSettingsReader ? mapper->m_AutomationSettingsReader->childGroups() : QStringList();
        QStringList coldAfterPop;
        QVariantMap coldValsPop;
        const bool coldPopOk = coldReadIni(coldAfterPop, coldValsPop);
        check(popCaseOk && coldPopOk
            && readerAfterPop.contains(QStringLiteral("current_f2_renamed"))
            && !readerAfterPop.contains(QStringLiteral("Current_F2_Renamed"))
            && coldAfterPop.contains(QStringLiteral("current_f2_renamed"))
            && !coldAfterPop.contains(QStringLiteral("Current_F2_Renamed")),
            "R1-02: case-only popup rename is immediately visible to persistent reader and cold parse");

        enterName(name, QStringLiteral("Current_F2_Renamed"));
        const auto topCaseOutcome = mapper->saveKeyMapSettingWithResult(false);
        const QStringList readerAfterTop = mapper->m_AutomationSettingsReader ? mapper->m_AutomationSettingsReader->childGroups() : QStringList();
        QStringList coldAfterTop;
        QVariantMap coldValsTop;
        const bool coldTopOk = coldReadIni(coldAfterTop, coldValsTop);
        check(topCaseOutcome.reloaded && coldTopOk
            && readerAfterTop.contains(QStringLiteral("Current_F2_Renamed"))
            && !readerAfterTop.contains(QStringLiteral("current_f2_renamed"))
            && coldAfterTop.contains(QStringLiteral("Current_F2_Renamed"))
            && !coldAfterTop.contains(QStringLiteral("current_f2_renamed")),
            "R1-02: rapid back-to-back case-only top rename is immediately visible to persistent reader and cold parse");

        // Fault injection: test each write-locked failure independently so each hits its own commit path cleanly.
        const auto runWithWriteBlocker = [&](const std::function<void()> &fn) -> bool {
            HANDLE blocker = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, FILE_SHARE_READ,
                                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (blocker == INVALID_HANDLE_VALUE) return false;
            const auto releaseBlocker = qScopeGuard([&] { CloseHandle(blocker); });
            fn();
            return true;
        };

        // 14a. Ordinary top Rename & Save under write lock must NOT flush deletion via ignore/macro/notes helpers.
        {
            const QByteArray diskBefore = disk();
            QKeyMapper::SettingSaveResult ordinaryLockedOutcome;
            QByteArray diskWhileLocked;
            const bool locked = runWithWriteBlocker([&] {
                enterName(name, QStringLiteral("TopOrdinaryLocked_New"));
                QTimer answer;
                QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
                    auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) return;
                    if (auto *renameBtn = box->findChild<QPushButton *>(QStringLiteral("renameSaveButton"))) {
                        answer.stop(); clickMappingButton(renameBtn);
                    }
                });
                answer.start(10);
                ordinaryLockedOutcome = mapper->saveKeyMapSettingWithResult(false);
                answer.stop();
                diskWhileLocked = disk();
            });
            QSettings postUnlockSync(path, QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(postUnlockSync);
            postUnlockSync.sync();
            QStringList coldGroups;
            QVariantMap coldVals;
            const bool coldOk = coldReadIni(coldGroups, coldVals);
            check(locked
                && ordinaryLockedOutcome.failure == QKeyMapper::SettingSaveResult::Failure::WriteFailed
                && !ordinaryLockedOutcome.diskSaved
                && diskWhileLocked == diskBefore
                && postUnlockSync.status() == QSettings::NoError
                && coldOk
                && coldGroups.contains(QStringLiteral("Current_F2_Renamed"))
                && !coldGroups.contains(QStringLiteral("TopOrdinaryLocked_New")),
                "R1-02: failed ordinary top rename leaves disk byte-identical and rolls back cleanly");
        }

        // 14b. Case-only popup rename under write lock fails at isolated atomic commit leaving disk & cache untouched.
        {
            const QByteArray diskBefore = disk();
            bool casePopupLockedFailed = false;
            bool readerCleanWhileLocked = false;
            QByteArray diskWhileLocked;
            const bool locked = runWithWriteBlocker([&] {
                casePopupLockedFailed = !mapper->renameSettingByName(QStringLiteral("Current_F2_Renamed"), QStringLiteral("current_f2_renamed"), false);
                diskWhileLocked = disk();
                QSettings probe(path, QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(probe);
                readerCleanWhileLocked = (probe.status() == QSettings::NoError)
                    && probe.childGroups().contains(QStringLiteral("Current_F2_Renamed"))
                    && !probe.childGroups().contains(QStringLiteral("current_f2_renamed"));
            });
            QStringList coldGroups;
            QVariantMap coldVals;
            const bool coldOk = coldReadIni(coldGroups, coldVals);
            check(locked && casePopupLockedFailed && readerCleanWhileLocked
                && diskWhileLocked == diskBefore && coldOk
                && coldGroups.contains(QStringLiteral("Current_F2_Renamed"))
                && !coldGroups.contains(QStringLiteral("current_f2_renamed"))
                && mapper->m_AutomationSettingsReader->childGroups().contains(QStringLiteral("Current_F2_Renamed")),
                "R1-02: failed case-only popup rename leaves disk byte-identical and shared cache untouched");
        }

        // 14c. Case-only top rename under write lock fails at isolated atomic commit leaving disk & cache untouched.
        {
            const QByteArray diskBefore = disk();
            QKeyMapper::SettingSaveResult caseTopLockedOutcome;
            bool readerCleanWhileLocked = false;
            QByteArray diskWhileLocked;
            const bool locked = runWithWriteBlocker([&] {
                enterName(name, QStringLiteral("current_f2_renamed"));
                caseTopLockedOutcome = mapper->saveKeyMapSettingWithResult(false);
                diskWhileLocked = disk();
                QSettings probe(path, QSettings::IniFormat);
                QKeyMapperQtCompat::setIniCodecUtf8(probe);
                readerCleanWhileLocked = (probe.status() == QSettings::NoError)
                    && probe.childGroups().contains(QStringLiteral("Current_F2_Renamed"))
                    && !probe.childGroups().contains(QStringLiteral("current_f2_renamed"));
            });
            QStringList coldGroups;
            QVariantMap coldVals;
            const bool coldOk = coldReadIni(coldGroups, coldVals);
            check(locked
                && caseTopLockedOutcome.failure == QKeyMapper::SettingSaveResult::Failure::WriteFailed
                && !caseTopLockedOutcome.diskSaved
                && readerCleanWhileLocked
                && diskWhileLocked == diskBefore && coldOk
                && coldGroups.contains(QStringLiteral("Current_F2_Renamed"))
                && !coldGroups.contains(QStringLiteral("current_f2_renamed"))
                && mapper->m_AutomationSettingsReader->childGroups().contains(QStringLiteral("Current_F2_Renamed")),
                "R1-02: failed case-only top rename leaves disk byte-identical and shared cache untouched");
        }
    }

    // 15. R1-01: Rolling back newly added root scalar SettingSelect_OrderList preserves unrelated group [SettingSelect_OrderList]
    // for BOTH popup renameSettingByName and top saveKeyMapSettingWithResult Rename & Save.
    {
        // Seed unrelated group [SettingSelect_OrderList] and remove root scalar SettingSelect_OrderList while preserving the group.
        {
            QSettings seed(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(seed);
            seed.remove(QString::fromLatin1(SETTINGSELECT_ORDER_LIST));
            seed.setValue(QStringLiteral("SettingSelect_OrderList/") + KEYMAPDATA_ORIGINALKEYS, QStringLiteral("M"));
            seed.setValue(QStringLiteral("SettingSelect_OrderList/") + KEYMAPDATA_MAPPINGKEYS, QStringLiteral("N"));
            seed.setValue(QStringLiteral("SettingSelect_OrderList/") + MAPPINGTABLE_TABNAMELIST, QStringList{QStringLiteral("Tab1")});
            seed.setValue(QStringLiteral("SettingSelect_OrderList/") + PROCESSINFO_DESCRIPTION, QStringLiteral("KeepUnrelatedOrderGroup"));
            seed.sync();
            mapper->rebuildSettingSelectComboBox(seed);
            mapper->setCurrentSettingSelectByGroupName(QStringLiteral("Current_F2_Renamed"));
        }
        const QByteArray diskBeforeR101 = disk();

        // 15a. Popup rename failure under write lock when SettingSelect_OrderList root key did not exist.
        HANDLE blocker1 = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const auto releaseBlocker1 = qScopeGuard([&] { if (blocker1 != INVALID_HANDLE_VALUE) CloseHandle(blocker1); });
        const bool popupFailed = !mapper->renameSettingByName(QStringLiteral("FirstOrder"), QStringLiteral("FirstOrder_R101Fail"), false);
        bool inCacheIntactPopup = false;
        {
            QSettings cached(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(cached);
            inCacheIntactPopup = !cached.childKeys().contains(QString::fromLatin1(SETTINGSELECT_ORDER_LIST))
                && cached.value(QStringLiteral("SettingSelect_OrderList/") + PROCESSINFO_DESCRIPTION).toString() == QStringLiteral("KeepUnrelatedOrderGroup")
                && cached.value(QStringLiteral("SettingSelect_OrderList/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("M");
        }
        if (blocker1 != INVALID_HANDLE_VALUE) { CloseHandle(blocker1); blocker1 = INVALID_HANDLE_VALUE; }
        {
            // Force a same-path sync after unlock; stale removals would corrupt disk here.
            QSettings postSync(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(postSync);
            postSync.sync();
        }
        QStringList coldGroups1;
        QVariantMap coldVals1;
        const bool cold1Ok = coldReadIni(coldGroups1, coldVals1);
        check(popupFailed && inCacheIntactPopup && cold1Ok
            && !coldVals1.contains(QString::fromLatin1(SETTINGSELECT_ORDER_LIST))
            && coldGroups1.contains(QStringLiteral("SettingSelect_OrderList"))
            && coldVals1.value(QStringLiteral("SettingSelect_OrderList/") + PROCESSINFO_DESCRIPTION).toString() == QStringLiteral("KeepUnrelatedOrderGroup")
            && coldVals1.value(QStringLiteral("SettingSelect_OrderList/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("M")
            && coldGroups1.contains(QStringLiteral("FirstOrder"))
            && !coldGroups1.contains(QStringLiteral("FirstOrder_R101Fail")),
            "R1-01: popup rename rollback of added SettingSelect_OrderList preserves unrelated [SettingSelect_OrderList] group in cache, post-unlock sync and cold read");

        // 15b. Top Rename & Save failure under write lock when SettingSelect_OrderList root key does not exist.
        HANDLE blocker2 = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const auto releaseBlocker2 = qScopeGuard([&] { if (blocker2 != INVALID_HANDLE_VALUE) CloseHandle(blocker2); });
        enterName(name, QStringLiteral("TopR101Fail_New"));
        QKeyMapper::SettingSaveResult topR101Outcome;
        {
            QTimer answer;
            QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) return;
                if (auto *renameBtn = box->findChild<QPushButton *>(QStringLiteral("renameSaveButton"))) {
                    answer.stop(); clickMappingButton(renameBtn);
                }
            });
            answer.start(10);
            topR101Outcome = mapper->saveKeyMapSettingWithResult(false);
            answer.stop();
        }
        bool inCacheIntactTop = false;
        {
            QSettings cached(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(cached);
            inCacheIntactTop = !cached.childKeys().contains(QString::fromLatin1(SETTINGSELECT_ORDER_LIST))
                && cached.value(QStringLiteral("SettingSelect_OrderList/") + PROCESSINFO_DESCRIPTION).toString() == QStringLiteral("KeepUnrelatedOrderGroup")
                && cached.value(QStringLiteral("SettingSelect_OrderList/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("M");
        }
        if (blocker2 != INVALID_HANDLE_VALUE) { CloseHandle(blocker2); blocker2 = INVALID_HANDLE_VALUE; }
        {
            QSettings postSync(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(postSync);
            postSync.sync();
        }
        QStringList coldGroups2;
        QVariantMap coldVals2;
        const bool cold2Ok = coldReadIni(coldGroups2, coldVals2);
        check(topR101Outcome.failure == QKeyMapper::SettingSaveResult::Failure::WriteFailed
            && inCacheIntactTop && cold2Ok && disk() == diskBeforeR101
            && !coldVals2.contains(QString::fromLatin1(SETTINGSELECT_ORDER_LIST))
            && coldGroups2.contains(QStringLiteral("SettingSelect_OrderList"))
            && coldVals2.value(QStringLiteral("SettingSelect_OrderList/") + PROCESSINFO_DESCRIPTION).toString() == QStringLiteral("KeepUnrelatedOrderGroup")
            && coldVals2.value(QStringLiteral("SettingSelect_OrderList/") + KEYMAPDATA_ORIGINALKEYS).toString() == QStringLiteral("M")
            && coldGroups2.contains(QStringLiteral("Current_F2_Renamed"))
            && !coldGroups2.contains(QStringLiteral("TopR101Fail_New")),
            "R1-01: top Rename & Save rollback of added SettingSelect_OrderList preserves unrelated [SettingSelect_OrderList] group in cache, post-unlock sync and cold read");

        (void)mapper->removeSettingByIndex(mapper->findSettingSelectIndexByGroupName(QStringLiteral("SettingSelect_OrderList")), false, false);
    }

    // 16. R1-04: Case-different overwrite preserves target's omitted ProcessInfo_FilePath and spelling;
    // Common-tab top Rename & Save (both ordinary and case-only) preserves MappingTable_LastTabName and ProcessInfo_FilePath.
    {
        // 16a. Case-different overwrite: FirstOrder has ProcessInfo_FilePath, current setting has empty FilePath -> enter "firstorder", click Yes.
        {
            QSettings seed(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(seed);
            seed.setValue(QStringLiteral("FirstOrder/") + PROCESSINFO_FILEPATH, QStringLiteral("C:/Games/FirstOrder/game.exe"));
            seed.setValue(QString::fromLatin1(SETTINGSELECT_ORDER_LIST),
                          QStringList{QStringLiteral("FirstOrder"), QStringLiteral("Current_F2_Renamed"), QStringLiteral("LastOrder_Renamed")});
            seed.sync();
        }
        mapper->m_MapProcessInfo.FilePath.clear();
        enterName(name, QStringLiteral("firstorder"));
        QKeyMapper::SettingSaveResult overwriteOutcome;
        {
            int overwriteYesPrompts = 0;
            QTimer answer;
            QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (box && box->button(QMessageBox::Yes)) {
                    answer.stop(); ++overwriteYesPrompts; clickMappingButton(box->button(QMessageBox::Yes));
                }
            });
            answer.start(10);
            overwriteOutcome = mapper->saveKeyMapSettingWithResult(false);
            answer.stop();
            QStringList coldGroups;
            QVariantMap coldVals;
            const bool coldOk = coldReadIni(coldGroups, coldVals);
            check(overwriteYesPrompts == 1 && overwriteOutcome.reloaded
                && overwriteOutcome.settingName == QStringLiteral("FirstOrder")
                && coldOk
                && coldGroups.contains(QStringLiteral("FirstOrder"))
                && !coldGroups.contains(QStringLiteral("firstorder"))
                && coldVals.value(QStringLiteral("FirstOrder/") + PROCESSINFO_FILEPATH).toString() == QStringLiteral("C:/Games/FirstOrder/game.exe")
                && readOrder() == QStringList{QStringLiteral("FirstOrder"), QStringLiteral("Current_F2_Renamed"), QStringLiteral("LastOrder_Renamed")},
                "R1-04: case-different overwrite adopts existing group spelling, preserves omitted ProcessInfo_FilePath and keeps order");
        }

        // 16b. Common-tab top Rename & Save preserves MappingTable_LastTabName=Tab2 and ProcessInfo_FilePath.
        {
            QSettings seed(path, QSettings::IniFormat); QKeyMapperQtCompat::setIniCodecUtf8(seed);
            seed.setValue(QStringLiteral("MultiTabRename/") + MAPPINGTABLE_TABNAMELIST,
                          QStringList{QStringLiteral("Tab1"), QStringLiteral("Tab2"), QStringLiteral("Common")});
            seed.setValue(QStringLiteral("MultiTabRename/") + MAPPINGTABLE_TABINTERNALNAMELIST,
                          QStringList{QStringLiteral("Normal1"), QStringLiteral("Normal2"), QStringLiteral("__QKM_COMMON__")});
            seed.setValue(QStringLiteral("MultiTabRename/") + MAPPINGTABLE_COMMON_ENABLED, true);
            seed.setValue(QStringLiteral("MultiTabRename/") + MAPPINGTABLE_LASTTABNAME, QStringLiteral("Tab2"));
            seed.setValue(QStringLiteral("MultiTabRename/") + KEYMAPDATA_ORIGINALKEYS, QStringLiteral("A|D|G"));
            seed.setValue(QStringLiteral("MultiTabRename/") + KEYMAPDATA_MAPPINGKEYS, QStringLiteral("B|E|H"));
            seed.setValue(QStringLiteral("MultiTabRename/") + PROCESSINFO_FILEPATH, QStringLiteral("C:/Games/MultiTab/app.exe"));
            seed.sync();
            mapper->rebuildSettingSelectComboBox(seed);
        }
        mapper->setCurrentSettingSelectByGroupName(QStringLiteral("MultiTabRename"));
        const QString loadedMulti = mapper->loadSelectedSettingGroup(QStringLiteral("MultiTabRename"));
        const int tab2Idx = QKeyMapper::s_KeyMappingTabWidgetCurrentIndex;
        const QString loadedTabName = (tab2Idx >= 0 && tab2Idx < QKeyMapper::s_KeyMappingTabInfoList.size())
            ? QKeyMapper::s_KeyMappingTabInfoList.at(tab2Idx).TabName : QString();
        const int commonIdx = mapper->findCommonMappingTabIndex();
        check(loadedMulti == QStringLiteral("MultiTabRename") && loadedTabName == QStringLiteral("Tab2") && commonIdx >= 0,
            "R1-04: multi-tab setting loads on Tab2 with Common tab attached");
        if (commonIdx >= 0) {
            mapper->forceSwitchKeyMappingTabWidgetIndex(commonIdx);
            mapper->m_MapProcessInfo.FilePath.clear();
            enterName(name, QStringLiteral("MultiTabRenamed"));
            QKeyMapper::SettingSaveResult multiRenameOutcome;
            {
                QTimer answer;
                QObject::connect(&answer, &QTimer::timeout, mapper, [&] {
                    auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) return;
                    if (auto *renameBtn = box->findChild<QPushButton *>(QStringLiteral("renameSaveButton"))) {
                        answer.stop(); clickMappingButton(renameBtn);
                    }
                });
                answer.start(10);
                multiRenameOutcome = mapper->saveKeyMapSettingWithResult(false);
                answer.stop();
            }
            QStringList coldGroups;
            QVariantMap coldVals;
            const bool coldOk = coldReadIni(coldGroups, coldVals);
            check(multiRenameOutcome.reloaded && multiRenameOutcome.settingName == QStringLiteral("MultiTabRenamed")
                && coldOk
                && !coldGroups.contains(QStringLiteral("MultiTabRename"))
                && coldGroups.contains(QStringLiteral("MultiTabRenamed"))
                && coldVals.value(QStringLiteral("MultiTabRenamed/") + MAPPINGTABLE_LASTTABNAME).toString() == QStringLiteral("Tab2")
                && coldVals.value(QStringLiteral("MultiTabRenamed/") + PROCESSINFO_FILEPATH).toString() == QStringLiteral("C:/Games/MultiTab/app.exe"),
                "R1-04: Common-tab top Rename & Save preserves MappingTable_LastTabName=Tab2 and ProcessInfo_FilePath");

            // Also verify case-only top Rename & Save from Common tab preserves both omitted keys (and leaves INI ready for cold-start process).
            mapper->m_MapProcessInfo.FilePath.clear();
            enterName(name, QStringLiteral("multitabrenamed"));
            const auto multiCaseOutcome = mapper->saveKeyMapSettingWithResult(false);
            QStringList coldCaseGroups;
            QVariantMap coldCaseVals;
            const bool coldCaseOk = coldReadIni(coldCaseGroups, coldCaseVals);
            check(multiCaseOutcome.reloaded && multiCaseOutcome.settingName == QStringLiteral("multitabrenamed")
                && coldCaseOk
                && !coldCaseGroups.contains(QStringLiteral("MultiTabRenamed"))
                && coldCaseGroups.contains(QStringLiteral("multitabrenamed"))
                && coldCaseVals.value(QStringLiteral("multitabrenamed/") + MAPPINGTABLE_LASTTABNAME).toString() == QStringLiteral("Tab2")
                && coldCaseVals.value(QStringLiteral("multitabrenamed/") + PROCESSINFO_FILEPATH).toString() == QStringLiteral("C:/Games/MultiTab/app.exe"),
                "R1-04: Common-tab case-only top Rename & Save preserves MappingTable_LastTabName=Tab2 and ProcessInfo_FilePath");
        }
    }

    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::renameUiCapture(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    const QString stateDir = qEnvironmentVariable("QKM_RENAME_CAPTURE_DIR");
    if (stateDir.isEmpty() || !QDir::cleanPath(stateDir).contains(QStringLiteral("/out/"))
        || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        return {{QStringLiteral("passed"), false}};
    }
    const auto waitCapture = [&](const QString &scene, QWidget *widget) -> bool {
        if (!widget || !widget->isVisible()) return false;
        widget->repaint();
        QCoreApplication::processEvents();
        const QString readyPath = QDir(stateDir).filePath(scene + QStringLiteral("_ready.json"));
        const QString donePath = readyPath + QStringLiteral(".done");
        QFile::remove(donePath);
        wchar_t desktop[256]{};
        GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desktop, sizeof(desktop), nullptr);
        QJsonObject meta{
            {QStringLiteral("scene"), scene},
            {QStringLiteral("pid"), qint64(QCoreApplication::applicationPid())},
            {QStringLiteral("hwnd"), QString::number(quintptr(widget->winId()))},
            {QStringLiteral("desktop"), QString::fromWCharArray(desktop)},
            {QStringLiteral("width"), widget->width()},
            {QStringLiteral("height"), widget->height()},
        };
        QSaveFile out(readyPath);
        const QByteArray bytes = QJsonDocument(meta).toJson();
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) return false;
        QElapsedTimer timer;
        timer.start();
        while (!QFileInfo::exists(donePath) && timer.elapsed() < 20000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            Sleep(15);
        }
        return QFileInfo::exists(donePath);
    };

    auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
    auto *selector = mapper->findChild<QComboBox *>(QStringLiteral("settingselectComboBox"));
    if (!name || !selector) return {{QStringLiteral("passed"), false}};
    const QString originalName = mapper->currentSettingSelectGroupName();
    if (selector->currentIndex() <= GLOBALSETTING_INDEX
        || originalName.isEmpty()
        || originalName == QLatin1String(GROUPNAME_GLOBALSETTING)) {
        return {{QStringLiteral("passed"), false}};
    }
    bool ok = true;

    // Scene 1: Three-way Rename & Save / Save as New / Cancel dialog.
    name->setText(originalName + QStringLiteral("-修改"));
    {
        bool captured = false;
        QTimer driver;
        QObject::connect(&driver, &QTimer::timeout, mapper, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box || box->objectName() != QLatin1String("settingRenameSaveConfirmBox")) return;
            driver.stop();
            captured = waitCapture(QStringLiteral("rename_save_box"), box);
            if (auto *cancelBtn = box->findChild<QPushButton *>(QStringLiteral("cancelRenameSaveButton"))) {
                clickMappingButton(cancelBtn);
            } else {
                box->reject();
            }
        });
        driver.start(30);
        (void)mapper->saveKeyMapSettingWithResult(false);
        driver.stop();
        ok = ok && captured;
    }

    // Scene 2 & 3: Rename Setting modal dialog (normal + inline duplicate error).
    {
        bool capturedNormal = false;
        bool capturedError = false;
        QTimer driver;
        QObject::connect(&driver, &QTimer::timeout, mapper, [&] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg || dlg->objectName() != QLatin1String("renameSettingDialog")) return;
            driver.stop();
            capturedNormal = waitCapture(QStringLiteral("rename_dialog_normal"), dlg);
            auto *edit = dlg->findChild<QLineEdit *>(QStringLiteral("renameSettingLineEdit"));
            auto *okBtn = dlg->findChild<QPushButton *>(QStringLiteral("renameSettingOkButton"));
            if (edit && okBtn) {
                edit->setText(QStringLiteral("Forza Horizon 6"));
                clickMappingButton(okBtn);
                QCoreApplication::processEvents();
                capturedError = waitCapture(QStringLiteral("rename_dialog_error"), dlg);
            }
            dlg->reject();
        });
        driver.start(30);
        QString dummy;
        (void)mapper->renameSettingInteractively(originalName, &dummy);
        driver.stop();
        ok = ok && capturedNormal && capturedError;
    }

    // Scene 4: SettingSelectComboBoxPopup right-click context menu.
    {
        selector->showPopup();
        QCoreApplication::processEvents();
        QWidget *popup = QApplication::activePopupWidget();
        auto *listWidget = popup ? popup->findChild<QListWidget *>() : Q_NULLPTR;
        bool capturedMenu = false;
        if (popup && listWidget) {
            QListWidgetItem *targetItem = Q_NULLPTR;
            for (int r = 0; r < listWidget->count(); ++r) {
                if (listWidget->item(r)->text().contains(originalName)) { targetItem = listWidget->item(r); break; }
            }
            if (targetItem) {
                const QPoint pos = listWidget->visualItemRect(targetItem).center();
                QTimer menuDriver;
                QObject::connect(&menuDriver, &QTimer::timeout, mapper, [&] {
                    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                    if (!menu || !menu->isVisible()) return;
                    menuDriver.stop();
                    capturedMenu = waitCapture(QStringLiteral("popup_context_menu"), menu);
                    menu->close();
                });
                menuDriver.start(30);
                QContextMenuEvent ctx(QContextMenuEvent::Keyboard, pos, listWidget->viewport()->mapToGlobal(pos));
                QCoreApplication::sendEvent(listWidget->viewport(), &ctx);
                menuDriver.stop();
            }
        }
        selector->hidePopup();
        ok = ok && capturedMenu;
    }

    return {{QStringLiteral("passed"), ok}};
}

QJsonObject QkmMappingAdditionTestAccess::itemSetupMouseSpeedUiCapture(QKeyMapper *mapper)
{
    using namespace QKeyMapperConstants;
    const QString stateDir = qEnvironmentVariable("QKM_ITEMSETUP_CAPTURE_DIR");
    if (stateDir.isEmpty() || !QDir::cleanPath(stateDir).contains(QStringLiteral("/out/"))
        || !QDir::currentPath().contains(QStringLiteral("/out/"))
        || QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        return {{QStringLiteral("passed"), false}};
    }

    auto *langCombo = mapper->findChild<QComboBox *>(QStringLiteral("languageComboBox"));
    const int normal = QKeyMapper::firstNormalMappingTabIndex();
    if (!langCombo || normal < 0 || !mapper->m_ItemSetupDialog) {
        return {{QStringLiteral("passed"), false}};
    }

    const bool phase2Mode = (qEnvironmentVariable("QKM_ITEMSETUP_CAPTURE_MODE") == QStringLiteral("phase2"));
    mapper->forceSwitchKeyMappingTabWidgetIndex(normal);
    MAP_KEYDATA k2mFollow = mapper->createDefaultKeyMappingData(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), false);
    k2mFollow.Key2Mouse_XSpeed = 0;
    k2mFollow.Key2Mouse_YSpeed = 0;
    MAP_KEYDATA k2mCustom = mapper->createDefaultKeyMappingData(QStringLiteral("D"), QString::fromLatin1(KEY2MOUSE_RIGHT_STR), false);
    k2mCustom.Key2Mouse_XSpeed = 12;
    k2mCustom.Key2Mouse_YSpeed = 8;
    MAP_KEYDATA joyCustom = mapper->createDefaultKeyMappingData(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), false);
    joyCustom.Key2Mouse_XSpeed = 6;
    joyCustom.Key2Mouse_YSpeed = 4;
    MAP_KEYDATA ordinary = mapper->createDefaultKeyMappingData(QStringLiteral("A"), QStringLiteral("B"), false);
#ifdef VIGEM_CLIENT_SUPPORT
    MAP_KEYDATA m2vFollow = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2LS_STR), QString::fromLatin1(VJOY_MOUSE2LS_STR), false);
    m2vFollow.Mouse2vJoy_XSensitivity = MOUSE2VJOY_SENSITIVITY_INHERIT;
    m2vFollow.Mouse2vJoy_YSensitivity = MOUSE2VJOY_SENSITIVITY_INHERIT;
    MAP_KEYDATA m2vCustomZero = mapper->createDefaultKeyMappingData(QString::fromLatin1(VJOY_MOUSE2RS_STR), QString::fromLatin1(VJOY_MOUSE2RS_STR), false);
    m2vCustomZero.Mouse2vJoy_XSensitivity = 300;
    m2vCustomZero.Mouse2vJoy_YSensitivity = 0;
    *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{k2mFollow, k2mCustom, joyCustom, ordinary, m2vFollow, m2vCustomZero};
#else
    *QKeyMapper::KeyMappingDataList = QList<MAP_KEYDATA>{k2mFollow, k2mCustom, joyCustom, ordinary};
#endif
    mapper->refreshTabsForSourceTabChange(normal);

    // Prefer a 100% scale (DPR == 1.0) screen when available so captured UI screenshots are crisp 100%.
    QScreen *preferredScreen = QGuiApplication::primaryScreen();
    for (QScreen *scr : QGuiApplication::screens()) {
        if (scr && qFuzzyCompare(scr->devicePixelRatio(), 1.0)) {
            preferredScreen = scr;
            break;
        }
    }

    auto captureScene = [&](const QString &scene, int langIndex, int row) -> bool {
        if (langCombo->currentIndex() == langIndex) {
            mapper->reloadUILanguage();
        } else {
            langCombo->setCurrentIndex(langIndex);
        }
        QCoreApplication::processEvents();

        mapper->showItemSetupDialog(normal, row);
        QItemSetupDialog *dlg = mapper->m_ItemSetupDialog;
        if (!dlg || !dlg->isVisible()) {
            return false;
        }
        if (preferredScreen) {
            const QRect avail = preferredScreen->availableGeometry();
            const QPoint targetPos = avail.center() - QPoint(dlg->width() / 2, dlg->height() / 2);
            dlg->move(targetPos);
        }
        dlg->repaint();
        QCoreApplication::processEvents();
        Sleep(80);
        QCoreApplication::processEvents();

        auto *titleLbl = dlg->findChild<QLabel *>(QStringLiteral("mouseMoveSpeedLabel"));
        auto *xLbl = dlg->findChild<QLabel *>(QStringLiteral("key2MouseXSpeedLabel"));
        auto *yLbl = dlg->findChild<QLabel *>(QStringLiteral("key2MouseYSpeedLabel"));
        auto *xSpin = dlg->findChild<QSpinBox *>(QStringLiteral("key2MouseXSpeedSpinBox"));
        auto *ySpin = dlg->findChild<QSpinBox *>(QStringLiteral("key2MouseYSpeedSpinBox"));
        auto rectJson = [&](QWidget *w) -> QJsonObject {
            if (!w) return {};
            const QPoint tl = w->mapTo(dlg, QPoint(0, 0));
            return {
                {QStringLiteral("x"), tl.x()},
                {QStringLiteral("y"), tl.y()},
                {QStringLiteral("w"), w->width()},
                {QStringLiteral("h"), w->height()},
                {QStringLiteral("enabled"), w->isEnabled()},
            };
        };

        wchar_t desktop[256]{};
        GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desktop, sizeof(desktop), nullptr);
        QJsonObject meta{
            {QStringLiteral("scene"), scene},
            {QStringLiteral("pid"), qint64(QCoreApplication::applicationPid())},
            {QStringLiteral("hwnd"), QString::number(quintptr(dlg->winId()))},
            {QStringLiteral("desktop"), QString::fromWCharArray(desktop)},
            {QStringLiteral("width"), dlg->width()},
            {QStringLiteral("height"), dlg->height()},
            {QStringLiteral("dpr"), dlg->devicePixelRatioF()},
            {QStringLiteral("title_text"), titleLbl ? titleLbl->text() : QString()},
            {QStringLiteral("x_label_text"), xLbl ? xLbl->text() : QString()},
            {QStringLiteral("y_label_text"), yLbl ? yLbl->text() : QString()},
            {QStringLiteral("x_spin_text"), xSpin ? xSpin->text() : QString()},
            {QStringLiteral("y_spin_text"), ySpin ? ySpin->text() : QString()},
            {QStringLiteral("tooltip"), xSpin ? xSpin->toolTip() : QString()},
            {QStringLiteral("title_rect"), rectJson(titleLbl)},
            {QStringLiteral("x_label_rect"), rectJson(xLbl)},
            {QStringLiteral("x_spin_rect"), rectJson(xSpin)},
            {QStringLiteral("y_label_rect"), rectJson(yLbl)},
            {QStringLiteral("y_spin_rect"), rectJson(ySpin)},
        };
        const QString readyPath = QDir(stateDir).filePath(scene + QStringLiteral("_ready.json"));
        const QString donePath = readyPath + QStringLiteral(".done");
        QFile::remove(donePath);
        QSaveFile out(readyPath);
        const QByteArray bytes = QJsonDocument(meta).toJson();
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) {
            mapper->closeItemSetupDialog();
            return false;
        }
        QElapsedTimer timer;
        timer.start();
        while (!QFileInfo::exists(donePath) && timer.elapsed() < 25000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            Sleep(15);
        }
        const bool done = QFileInfo::exists(donePath);
        mapper->closeItemSetupDialog();
        QCoreApplication::processEvents();
        return done;
    };

    bool ok = true;
    if (phase2Mode) {
        ok = ok && captureScene(QStringLiteral("p2_01_zh_vjoy_follow"), LANGUAGE_CHINESE, 4);
        ok = ok && captureScene(QStringLiteral("p2_02_zh_vjoy_custom_zero"), LANGUAGE_CHINESE, 5);
        ok = ok && captureScene(QStringLiteral("p2_03_zh_key2mouse_custom"), LANGUAGE_CHINESE, 1);
        ok = ok && captureScene(QStringLiteral("p2_04_en_vjoy_follow"), LANGUAGE_ENGLISH, 4);
        ok = ok && captureScene(QStringLiteral("p2_05_en_vjoy_custom_zero"), LANGUAGE_ENGLISH, 5);
        ok = ok && captureScene(QStringLiteral("p2_06_ja_vjoy_follow"), LANGUAGE_JAPANESE, 4);
        ok = ok && captureScene(QStringLiteral("p2_07_ja_vjoy_custom_zero"), LANGUAGE_JAPANESE, 5);
    } else {
        ok = ok && captureScene(QStringLiteral("01_zh_key2mouse_follow"), LANGUAGE_CHINESE, 0);
        ok = ok && captureScene(QStringLiteral("02_zh_key2mouse_custom"), LANGUAGE_CHINESE, 1);
        ok = ok && captureScene(QStringLiteral("03_zh_joy2mouse_custom"), LANGUAGE_CHINESE, 2);
        ok = ok && captureScene(QStringLiteral("04_zh_disabled_ordinary"), LANGUAGE_CHINESE, 3);
        ok = ok && captureScene(QStringLiteral("05_en_key2mouse_follow"), LANGUAGE_ENGLISH, 0);
        ok = ok && captureScene(QStringLiteral("06_en_disabled_ordinary"), LANGUAGE_ENGLISH, 3);
        ok = ok && captureScene(QStringLiteral("07_ja_key2mouse_follow"), LANGUAGE_JAPANESE, 0);
        ok = ok && captureScene(QStringLiteral("08_ja_disabled_ordinary"), LANGUAGE_JAPANESE, 3);
    }
    return {{QStringLiteral("passed"), ok}};
}

QJsonObject QkmMappingAdditionTestAccess::tableState(QKeyMapper *mapper)
{
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    QFile file(QString::fromLatin1(CONFIG_FILENAME));
    if (!file.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    const auto before = file.readAll(); file.close();
    const bool attached = qEnvironmentVariableIntValue("QKM_LIFECYCLE_COMMON_ATTACHED") == 1;
    const int firstIndex = QKeyMapper::firstNormalMappingTabIndex();
    const int commonIndex = QKeyMapper::findCommonMappingTabIndex();
    check(firstIndex >= 0 && QKeyMapper::s_KeyMappingTabInfoList.size() == (attached ? 4 : 3)
        && (commonIndex >= 0) == attached && mapper->m_LoadedMappingSettingGroup == QStringLiteral("Map67General")
        && !mapper->m_SaveSettingDirty, "three normal tabs, common attachment, profile and clean state restore");
    if (firstIndex < 0 || (attached && commonIndex < 0)) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto &first = QKeyMapper::s_KeyMappingTabInfoList.at(firstIndex);
    check(first.TabHotkey == QStringLiteral("F17") && first.IncludeCommonMappingTable == attached
        && first.CommonMappingCollapsed == attached && first.TabFontColor == QColor(QStringLiteral("#234567"))
        && first.TabBackgroundColor == QColor(QStringLiteral("#80345678")), "tab metadata, include and collapsed rules retain their values");
    check(first.FloatingWindow_Position == QPoint(-27, 96) && first.FloatingWindow_Size == QSize(288, 144)
        && first.FloatingWindow_BackgroundColor == QColor(QStringLiteral("#a0112233"))
        && first.FloatingWindow_Opacity == 0.75 && first.FloatingWindow_Radius == 13
        && first.TabCustomImage_Padding == 7 && first.TabCustomImage_TrayIconPixel.isEmpty()
        && !first.TabCustomImage_ShowAsTrayIcon && !first.TabCustomImage_ShowAsFloatingWindow,
        "typed tab geometry and color restore; missing icon clears its unavailable pixel size");
    check(first.KeyMappingData->size() == 2 && first.KeyMappingData->first().Original_Key == QStringLiteral("A")
        && first.KeyMappingData->first().Mapping_Keys == QStringList{QStringLiteral("B")}, "first row and row ordering restore");
    if (first.KeyMappingData->size() == 2) {
        const auto &row = first.KeyMappingData->at(1);
        check(row.Original_Key == QStringLiteral("F13") && row.Mapping_Keys == QStringList{QStringLiteral("C"), QStringLiteral("D")}
            && row.MappingKeys_KeyUp == QStringList{QStringLiteral("E"), QStringLiteral("F")}
            && row.MappingKeys_Comments == QStringList{QStringLiteral("中文😀\npress"), QString()}
            && row.MappingKeys_KeyUp_Comments == QStringList{QStringLiteral("release\\0"), QStringLiteral("日本語")}
            && row.Note == QStringLiteral("note\n第二行") && row.Category == QStringLiteral("类别α"),
            "both sequences, Unicode comments, blank segments, note and category restore");
        check(row.FloatingButton_Label == QStringLiteral("labelα") && row.FloatingButton_ButtonColor == QColor(QStringLiteral("#123456"))
            && row.FloatingButton_BorderWidth == 3 && row.FloatingButton_Width == 180 && row.FloatingButton_Height == 48
            && row.FloatingButton_FontFamily == QStringLiteral("Segoe UI") && row.FloatingButton_NormalOpacity == 0.25
            && row.FloatingButton_PressedOpacity == 0.5 && row.FloatingButton_LockedOpacity == 0.75
            && row.FloatingButton_SyncGroupId == 23 && row.Crosshair_CenterSize == 7
            && row.Crosshair_CenterColor == QColor(QStringLiteral("#11aa55")) && !row.FloatingButton_Enable,
            "mapping visual parameters and sync group retain configuration without displaying a button");
    }
    bool second = false, empty = false;
    for (const auto &tab : std::as_const(QKeyMapper::s_KeyMappingTabInfoList)) {
        if (tab.TabName == QStringLiteral("Map67序列")) second = tab.KeyMappingData->size() == 1
            && tab.KeyMappingData->first().Original_Key == QStringLiteral("X") && tab.KeyMappingData->first().Disabled;
        if (tab.TabName == QStringLiteral("Map67空")) empty = tab.KeyMappingData->isEmpty();
    }
    check(second && empty, "non-current and empty tabs survive the saved table lists");
    const auto &common = attached ? *QKeyMapper::s_KeyMappingTabInfoList.at(commonIndex).KeyMappingData : mapper->m_CommonMappingData;
    check(common.size() == 1 && common.first().Original_Key == QStringLiteral("G")
        && common.first().Mapping_Keys == QStringList{QStringLiteral("H")}
        && common.first().MappingKeys_Comments == QStringList{QStringLiteral("common备注")}
        && common.first().FloatingButton_SyncGroupId == 17, "attached or detached common content retains comments and sync group");
    if (!file.open(QIODevice::ReadOnly)) return {{QStringLiteral("passed"), false}};
    check(file.readAll() == before, "inspection does not write the persisted profile");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

QJsonObject QkmMappingAdditionTestAccess::commonComments(QKeyMapper *mapper, const QString &mode)
{
    using namespace QKeyMapperConstants;
    bool passed = true;
    QJsonArray checks;
    const auto check = [&](bool value, const char *name) {
        checks.append(QJsonObject{{QStringLiteral("check"), QString::fromLatin1(name)}, {QStringLiteral("passed"), value}});
        passed = passed && value;
    };
    if (!QDir::currentPath().contains(QStringLiteral("/out/")) || QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        return {{QStringLiteral("passed"), false}};
    }
    const bool cold = mode.endsWith(QStringLiteral("_cold")) || mode.endsWith(QStringLiteral("_legacy"));
    const bool legacy = mode.endsWith(QStringLiteral("_legacy"));
    const bool attached = mode.endsWith(QStringLiteral("_attached"));
    MAP_KEYDATA expected = mapper->createDefaultKeyMappingData(QStringLiteral("F13"), QStringLiteral("A»B"), false);
    expected.MappingKeys_KeyUp = QStringList{QStringLiteral("C"), QStringLiteral("D")};
    expected.Pure_MappingKeys_KeyUp = expected.MappingKeys_KeyUp;
    expected.MappingKeys_Comments = QStringList{QStringLiteral("中文😀\npress"), QString()};
    expected.MappingKeys_KeyUp_Comments = QStringList{QStringLiteral("release\\0"), QStringLiteral("日本語")};
    expected.Note = QStringLiteral("Common note");
    expected.FloatingButton_SyncGroupId = 17;
    if (!cold) {
        auto *name = mapper->findChild<QLineEdit *>(QStringLiteral("settingNameLineEdit"));
        auto *save = mapper->findChild<QPushButton *>(QStringLiteral("savemaplistButton"));
        if (!name || !save || mapper->m_KeyMapStatus != QKeyMapper::KEYMAP_IDLE || !save->isEnabled()) {
            return {{QStringLiteral("passed"), false}};
        }
        mapper->m_MappingAdvancedDialog->setCommonMappingTableEnabled(true);
        mapper->updateCommonMappingTabVisibility();
        const int common = QKeyMapper::findCommonMappingTabIndex();
        const int normal = QKeyMapper::firstNormalMappingTabIndex();
        if (common < 0 || normal < 0) return {{QStringLiteral("passed"), false}};
        *QKeyMapper::s_KeyMappingTabInfoList.at(common).KeyMappingData = QList<MAP_KEYDATA>{expected};
        *QKeyMapper::s_KeyMappingTabInfoList.at(normal).KeyMappingData = QList<MAP_KEYDATA>{
            mapper->createDefaultKeyMappingData(QStringLiteral("G"), QStringLiteral("H"), false)};
        mapper->forceSwitchKeyMappingTabWidgetIndex(normal);
        mapper->refreshTabsForSourceTabChange(normal);
        if (!attached) {
            mapper->m_MappingAdvancedDialog->setCommonMappingTableEnabled(false);
            mapper->updateCommonMappingTabVisibility();
        }
        name->setText(QStringLiteral("Common71"));
        mapper->markSaveSettingDirty();
        clickSaveAsNewPromptIfShown(mapper, [&] { clickMappingButton(save); });
    }
    check(mapper->m_LoadedMappingSettingGroup == QStringLiteral("Common71") && !mapper->m_SaveSettingDirty
        && mapper->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE && QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STOPPED,
        "GUI save or cold load completes while mapping remains stopped");
    check((QKeyMapper::findCommonMappingTabIndex() >= 0) == attached, "common source attachment matches the selected fixture");
    if (mapper->m_CommonMappingData.size() != 1) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto actual = mapper->m_CommonMappingData.first();
    QSettings ini(QString::fromLatin1(CONFIG_FILENAME), QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(ini);
    const auto stored = ini.value(QStringLiteral("Common71/") + COMMONMAPPINGDATA).toList();
    if (stored.size() != 1) return {{QStringLiteral("passed"), false}, {QStringLiteral("checks"), checks}};
    const auto fields = stored.first().toMap();
    if (legacy) { expected.MappingKeys_Comments.clear(); expected.MappingKeys_KeyUp_Comments.clear(); }
    check(actual.MappingKeys_Comments == expected.MappingKeys_Comments
        && fields.value(KEYMAPDATA_MAPPINGKEYS_COMMENTS).toStringList() == expected.MappingKeys_Comments,
        "common down-sequence comments survive standalone saving and loading");
    check(actual.MappingKeys_KeyUp_Comments == expected.MappingKeys_KeyUp_Comments
        && fields.value(KEYMAPDATA_MAPPINGKEYS_KEYUP_COMMENTS).toStringList() == expected.MappingKeys_KeyUp_Comments,
        "common up-sequence comments survive standalone saving and loading");
    auto otherFields = actual;
    otherFields.MappingKeys_Comments = expected.MappingKeys_Comments;
    otherFields.MappingKeys_KeyUp_Comments = expected.MappingKeys_KeyUp_Comments;
    check(otherFields == expected, "all other existing common configuration fields retain their values");
    if (attached) {
        const auto *source = QKeyMapper::s_KeyMappingTabInfoList.at(QKeyMapper::findCommonMappingTabIndex()).KeyMappingData;
        check(source && source->size() == 1 && source->first() == expected, "attached common source retains the same configuration");
    }
    if (legacy) check(!fields.contains(KEYMAPDATA_MAPPINGKEYS_COMMENTS) && !fields.contains(KEYMAPDATA_MAPPINGKEYS_KEYUP_COMMENTS),
        "old files without optional comment fields keep empty comments");
    return {{QStringLiteral("passed"), passed}, {QStringLiteral("checks"), checks}, {QStringLiteral("cold"), cold},
        {QStringLiteral("formal_mcp"), false}, {QStringLiteral("system_input"), false}};
}

Q_COREAPP_STARTUP_FUNCTION(installLifecycleTest)
#define main qkmProductMain
#include "../../main.cpp"
#undef main

static int runDemoProcessOwnerFixture(const QString &path)
{
    using namespace QkmAutomation;
    const QString directory = QDir::cleanPath(QFileInfo(path).absolutePath());
    if (!directory.contains(QStringLiteral("/out/"))
        || !initializeStartupPurpose(StartupPurpose::ConfigurationOnly)) return 2;
    const QString childDirectory = directory + QStringLiteral("/child");
    if (!QDir().mkpath(childDirectory)) return 2;
    const QString childResult = childDirectory + QStringLiteral("/case.json");
    const QByteArray originalCase = qgetenv("QKM_LIFECYCLE_CASE"), originalResult = qgetenv("QKM_LIFECYCLE_RESULT");
    const QByteArray originalVariant = qgetenv("QKM_CONTEXT_VARIANT");
    qputenv("QKM_LIFECYCLE_CASE", "settings_save_apply");
    qputenv("QKM_LIFECYCLE_RESULT", childResult.toUtf8());
    qputenv("QKM_CONTEXT_VARIANT", "demo_sequence");
    DemoProcess owner;
    const bool started = owner.start();
    qputenv("QKM_LIFECYCLE_CASE", originalCase); qputenv("QKM_LIFECYCLE_RESULT", originalResult);
    qputenv("QKM_CONTEXT_VARIANT", originalVariant);
    const auto write = [](const QString &filePath, const QJsonObject &object) {
        QSaveFile file(filePath);
        const QByteArray bytes = QJsonDocument(object).toJson();
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
    };
    const auto nativeError = [&]() { return owner.nativeError() ? QJsonValue(int(owner.nativeError().value())) : QJsonValue(QJsonValue::Null); };
    if (!started) {
        write(path, {{QStringLiteral("passed"), false}, {QStringLiteral("failure"), owner.failure()},
            {QStringLiteral("native_error"), nativeError()}});
        return 2;
    }
    const QJsonObject target{{QStringLiteral("pid"), QString::number(owner.target().processId)},
        {QStringLiteral("created"), QString::number(owner.target().creationTime)},
        {QStringLiteral("session"), QString::number(owner.target().sessionId)},
        {QStringLiteral("executable"), owner.executable()}, {QStringLiteral("desktop"), owner.desktop()},
        {QStringLiteral("child_result"), childResult}};
    if (!write(path + QStringLiteral(".owner"), target)) return 2;
    const DWORD wait = WaitForSingleObject(owner.processHandle(), 180000);
    const bool closed = owner.close();
    QFile file(childResult);
    const QJsonObject child = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    const bool passed = wait == WAIT_OBJECT_0 && closed && owner.exitCode() && owner.exitCode().value() == 0
        && child.value(QStringLiteral("passed")).toBool() && child.value(QStringLiteral("desktop")) == owner.desktop()
        && QCoreApplication::instance() == nullptr;
    const QJsonObject summary{{QStringLiteral("passed"), passed}, {QStringLiteral("target"), target},
        {QStringLiteral("owner_parent_pid"), QString::number(GetCurrentProcessId())},
        {QStringLiteral("child_exit"), owner.exitCode() ? QJsonValue(int(owner.exitCode().value())) : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("child_exited_before_close"), wait == WAIT_OBJECT_0}, {QStringLiteral("closed"), closed},
        {QStringLiteral("failure"), owner.failure()}, {QStringLiteral("native_error"), nativeError()},
        {QStringLiteral("parent_application_created"), QCoreApplication::instance() != nullptr}};
    return write(path, summary) && passed ? 0 : 2;
}

static int runAutomationSyntaxBudgetFixture(const QString &path)
{
    if (path.isEmpty()) return 2;
    QJsonArray checks;
    bool allPassed = true;
    auto record = [&](const QString &name, bool ok, const QString &detail = QString()) {
        checks.append(QJsonObject{{QStringLiteral("name"), name}, {QStringLiteral("passed"), ok}, {QStringLiteral("detail"), detail}});
        allPassed = allPassed && ok;
    };

    OrderedMap<QString, MappingMacroData> configMacros;
    configMacros[QStringLiteral("SafeLocal")] = MappingMacroData{QStringLiteral("A"), QString(), QString(), {}};
    configMacros[QStringLiteral("M10")] = MappingMacroData{QStringLiteral("Repeat{A»B}x5"), QString(), QString(), {}};
    configMacros[QStringLiteral("M1000")] = MappingMacroData{QStringLiteral("Repeat{A}x1000"), QString(), QString(), {}};

    OrderedMap<QString, MappingMacroData> universalMacros;
    universalMacros[QStringLiteral("U_Pure")] = MappingMacroData{QStringLiteral("A»B"), QString(), QString(), {}};
    universalMacros[QStringLiteral("U_CallsLocal")] = MappingMacroData{QStringLiteral("Macro(SafeLocal)"), QString(), QString(), {}};

    const auto makeRow = [](const QString &orig, const QStringList &mapKeys, const QStringList &keyUp = QStringList()) {
        MAP_KEYDATA row;
        row.Original_Key = orig;
        row.Mapping_Keys = mapKeys;
        row.MappingKeys_KeyUp = keyUp;
        row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        return row;
    };

    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Repeat{A»B}x10"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        const bool safe = QKeyMapper::isAutomationRowStartSafe(
            makeRow(QStringLiteral("A"), {QStringLiteral("Repeat{A»B}x10")}), configMacros, universalMacros);
        record(QStringLiteral("safe_small_repeat"), !a.blocked() && !a.exceedsExpansionLimit && a.estimatedExpandedLength == 20 && safe,
            QString::number(a.estimatedExpandedLength));
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("OnlyOnce{A»B}x5"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        record(QStringLiteral("safe_small_onlyonce"), !a.blocked() && a.estimatedExpandedLength == 10,
            QString::number(a.estimatedExpandedLength));
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Macro(M10)x4"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        record(QStringLiteral("safe_config_macro_repeat"),
            !a.blocked() && a.estimatedExpandedLength == 40 && a.referencesConfigMacro && a.blockedForUniversalScope(),
            QString::number(a.estimatedExpandedLength));
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Repeat{Repeat{A}x1000}x1000"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        const bool safe = QKeyMapper::isAutomationRowStartSafe(
            makeRow(QStringLiteral("A"), {QStringLiteral("Repeat{Repeat{A}x1000}x1000")}), configMacros, universalMacros);
        record(QStringLiteral("exact_limit_1000000"),
            !a.blocked() && !a.exceedsExpansionLimit && a.estimatedExpandedLength == quint64(KEY_SEQUENCE_MAX) && safe,
            QString::number(a.estimatedExpandedLength));
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Repeat{Repeat{A}x1000}x1000»B"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        const bool safe = QKeyMapper::isAutomationRowStartSafe(
            makeRow(QStringLiteral("A"), {QStringLiteral("Repeat{Repeat{A}x1000}x1000"), QStringLiteral("B")}), configMacros, universalMacros);
        record(QStringLiteral("overflow_limit_1000001"),
            a.blocked() && a.exceedsExpansionLimit && !safe,
            QString::number(a.estimatedExpandedLength));
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Repeat{Repeat{A}x99999}x99999"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        const bool safe = QKeyMapper::isAutomationRowStartSafe(
            makeRow(QStringLiteral("A"), {QStringLiteral("Repeat{Repeat{A}x99999}x99999")}), configMacros, universalMacros);
        record(QStringLiteral("huge_nested_repeat_blocked"), a.blocked() && a.exceedsExpansionLimit && !safe);
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("OnlyOnce{Repeat{A}x1000}x1001"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        record(QStringLiteral("huge_onlyonce_blocked"), a.blocked() && a.exceedsExpansionLimit);
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Macro(M1000)x1001"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        const bool safe = QKeyMapper::isAutomationRowStartSafe(
            makeRow(QStringLiteral("A"), {QStringLiteral("Macro(M1000)x1001")}), configMacros, universalMacros);
        record(QStringLiteral("huge_macro_repeat_blocked"), a.blocked() && a.exceedsExpansionLimit && !safe);
    }
    {
        const auto a = QKeyMapper::analyzeAutomationMappingSequence(
            splitMappingKeyString(QStringLiteral("Repeat{Repeat{Macro(Missing)}x99999}x99999"), SPLIT_WITH_NEXT), configMacros, universalMacros);
        record(QStringLiteral("huge_empty_loop_work_blocked"), a.blocked() && a.exceedsExpansionLimit);
    }
    {
        const bool safe = QKeyMapper::isAutomationRowStartSafe(
            makeRow(QStringLiteral("A"), {QStringLiteral("B")}, {QStringLiteral("Repeat{Repeat{C}x99999}x99999")}),
            configMacros, universalMacros);
        record(QStringLiteral("keyup_oversized_blocked"), !safe);
    }
    {
        const OrderedMap<QString, MappingMacroData> emptyConfig;
        const auto directSafe = QKeyMapper::analyzeAutomationMappingSequence({QStringLiteral("Macro(SafeLocal)")}, emptyConfig, universalMacros);
        const auto directMiss = QKeyMapper::analyzeAutomationMappingSequence({QStringLiteral("Macro(MissingLocal)")}, emptyConfig, universalMacros);
        const auto transitive = QKeyMapper::analyzeAutomationMappingSequence({QStringLiteral("UniversalMacro(U_CallsLocal)")}, emptyConfig, universalMacros);
        const auto pureUniv = QKeyMapper::analyzeAutomationMappingSequence({QStringLiteral("UniversalMacro(U_Pure)x3")}, emptyConfig, universalMacros);
        record(QStringLiteral("universal_blocks_config_refs"),
            directSafe.referencesConfigMacro && directSafe.blockedForUniversalScope()
            && directMiss.referencesConfigMacro && directMiss.blockedForUniversalScope()
            && transitive.referencesConfigMacro && transitive.blockedForUniversalScope()
            && !pureUniv.referencesConfigMacro && !pureUniv.blockedForUniversalScope() && pureUniv.estimatedExpandedLength == 6);
    }
    {
        const auto wsRun = QKeyMapper::analyzeAutomationMappingSequence({QStringLiteral(" Run(calc.exe) ")}, configMacros, universalMacros);
        const auto wsRep = QKeyMapper::analyzeAutomationMappingSequence({QStringLiteral(" Repeat{Repeat{A}x99999}x99999 ")}, configMacros, universalMacros);
        record(QStringLiteral("whitespace_obfuscation_blocked"),
            wsRun.containsDirectRun && wsRun.blocked() && wsRep.exceedsExpansionLimit && wsRep.blocked());
    }

    QSaveFile output(path);
    const QByteArray bytes = QJsonDocument(QJsonObject{
        {QStringLiteral("passed"), allPassed},
        {QStringLiteral("check_count"), checks.size()},
        {QStringLiteral("checks"), checks}
    }).toJson();
    const bool written = output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size() && output.commit();
    if (qEnvironmentVariableIntValue("QKM_LIFECYCLE_WAIT_DONE") != 0) {
        for (int attempt = 0; attempt < 1500 && !QFileInfo::exists(path + QStringLiteral(".done")); ++attempt) {
            Sleep(10);
        }
        return written && allPassed && QFileInfo::exists(path + QStringLiteral(".done")) ? 0 : 2;
    }
    return written && allPassed ? 0 : 2;
}

int main(int argc, char *argv[])
{
    const QString mode = qEnvironmentVariable("QKM_LIFECYCLE_CASE");
    const QString path = qEnvironmentVariable("QKM_LIFECYCLE_RESULT");
    if (mode == QStringLiteral("automation_syntax_budget")) return runAutomationSyntaxBudgetFixture(path);
#ifdef QKM_IBINPUT_OUTPUT_PROBE
    if (mode == QStringLiteral("ibinput_output_control")) {
        if (path.isEmpty() || !QkmAutomation::currentThreadOnPrivateDesktop()
            || !QkmAutomation::initializeStartupPurpose(QkmAutomation::StartupPurpose::Standard)) return 2;
        QCoreApplication app(argc, argv);
        const auto checks = QkmNativeOutputProbe::exercise(false);
        bool passed = true;
        for (const auto &entry : checks) passed = passed && entry.toObject().value(QStringLiteral("passed")).toBool();
        QSaveFile file(path);
        const auto bytes = QJsonDocument(QJsonObject{{QStringLiteral("passed"), passed},
            {QStringLiteral("substituted_native_boundaries"), true}, {QStringLiteral("checks"), checks}}).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) return 2;
        for (int attempt = 0; attempt < 1500 && !QFileInfo::exists(path + QStringLiteral(".done")); ++attempt) Sleep(10);
        return passed && QFileInfo::exists(path + QStringLiteral(".done")) ? 0 : 2;
    }
#endif
    if (mode == QStringLiteral("demo_process_owner")) return runDemoProcessOwnerFixture(path);
    if (mode == QStringLiteral("demo_host_role") || mode == QStringLiteral("demo_host_manage")) {
        const QString directory = QDir::cleanPath(QFileInfo(path).absolutePath());
        if (!directory.contains(QStringLiteral("/out/")) || !QkmAutomation::currentThreadOnPrivateDesktop()
            || !QDir().mkpath(directory + QStringLiteral("/child"))) return 2;
        demoHostFixturePath = path;
        demoManagementProbe = mode == QStringLiteral("demo_host_manage");
        qputenv("QKM_LIFECYCLE_CASE", demoManagementProbe ? "demo_management_probe" : "settings_save_apply");
        qputenv("QKM_LIFECYCLE_RESULT", (directory + QStringLiteral("/child/case.json")).toUtf8());
        qputenv("QKM_CONTEXT_VARIANT", "demo_ready");
        qputenv("QKM_LIFECYCLE_OWNER_CLOSE", "1");
        const int code = qkmProductMain(argc, argv);
        QFile file(path);
        QJsonObject summary = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
        file.close();
        const bool passed = code == 0 && summary.value(QStringLiteral("passed")).toBool();
        summary.insert(QStringLiteral("host_entry_return"), code);
        summary.insert(QStringLiteral("passed"), passed);
        QSaveFile output(path);
        const QByteArray bytes = QJsonDocument(summary).toJson();
        return output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size() && output.commit() && passed ? 0 : 2;
    }
    const QStringList cases{QStringLiteral("sequence_context150"), QStringLiteral("sequence_release150"), QStringLiteral("pressed_state149"), QStringLiteral("wait_clear"), QStringLiteral("pause_clear"), QStringLiteral("queue_keyup"),
        QStringLiteral("cancel_reset"), QStringLiteral("pause_continue"), QStringLiteral("break_one"),
        QStringLiteral("break_all"), QStringLiteral("stop"), QStringLiteral("restart"), QStringLiteral("admission"),
        QStringLiteral("exit_wait"), QStringLiteral("exit_pause"), QStringLiteral("borrowers"),
        QStringLiteral("queued_stop_action"), QStringLiteral("queued_admission"),
        QStringLiteral("discard_dispatch"), QStringLiteral("clear_queue"), QStringLiteral("direct_task_gate"),
        QStringLiteral("idle_input_tracking"), QStringLiteral("queued_button"), QStringLiteral("button_admission"),
        QStringLiteral("lifecycle_dispatch"), QStringLiteral("lifecycle_discard"),
        QStringLiteral("owner_fence"), QStringLiteral("owner_fence_cancel"), QStringLiteral("session_lock_queue"),
        QStringLiteral("burst_timer_cleanup"), QStringLiteral("burst_timer_missing_source"),
        QStringLiteral("burst_timer_removed_source"), QStringLiteral("drain_wait"), QStringLiteral("drain_timeout"),
        QStringLiteral("drain_supersede"), QStringLiteral("drain_shutdown"),
        QStringLiteral("gui_stop_wait"), QStringLiteral("gui_stop_timeout"),
        QStringLiteral("gui_stop_exit"), QStringLiteral("closed_input_tracking"),
        QStringLiteral("gui_stop_repeat"), QStringLiteral("gui_stop_after_timeout"),
        QStringLiteral("gui_stop_restore"), QStringLiteral("gui_stop_restore_timeout"), QStringLiteral("runtime_revision"),
        QStringLiteral("hold_source_context"), QStringLiteral("unlock_source_context"), QStringLiteral("inactive_virtual_release"),
        QStringLiteral("mapping_add_plain"), QStringLiteral("mapping_add_conflicts"), QStringLiteral("mapping_add_guards"),
        QStringLiteral("mapping_add_stale"), QStringLiteral("mapping_add_setup"), QStringLiteral("mapping_config_equality"),
        QStringLiteral("settings_serialization"), QStringLiteral("settings_serialization_cold"), QStringLiteral("settings_general_save"),
        QStringLiteral("common_comments"), QStringLiteral("common_comments_cold"), QStringLiteral("common_comments_legacy"),
        QStringLiteral("common_comments_attached"), QStringLiteral("settings_table_save"), QStringLiteral("settings_table_cold"),
        QStringLiteral("ui_localization"), QStringLiteral("settings_profile_save"), QStringLiteral("settings_profile_cold"),
        QStringLiteral("settings_match_save"), QStringLiteral("settings_match_cold"),
        QStringLiteral("settings_common_save"), QStringLiteral("settings_common_cold"),
        QStringLiteral("settings_notification_save"), QStringLiteral("settings_notification_cold"),
        QStringLiteral("settings_options_save"), QStringLiteral("settings_options_cold"),
        QStringLiteral("settings_target_save"), QStringLiteral("settings_target_cold"),
        QStringLiteral("settings_rename_gui"), QStringLiteral("settings_rename_ui_capture"),
        QStringLiteral("item_setup_mouse_speed_ui_capture"),
        QStringLiteral("settings_prepare_save"), QStringLiteral("settings_prepare_cold"),
        QStringLiteral("settings_hotkey_save"), QStringLiteral("settings_hotkey_cold"),
        QStringLiteral("settings_payload_save"), QStringLiteral("settings_payload_cold"),
        QStringLiteral("settings_save_dependencies"), QStringLiteral("settings_save_snapshot"),
        QStringLiteral("settings_result_save"), QStringLiteral("settings_result_cold"), QStringLiteral("settings_save_context"),
        QStringLiteral("settings_prepared_save"), QStringLiteral("settings_save_preview"), QStringLiteral("settings_save_execution"),
        QStringLiteral("settings_save_apply"), QStringLiteral("settings_save_gui"), QStringLiteral("settings_remove_gui"),
        QStringLiteral("settings_remove_shared"), QStringLiteral("settings_edit_gui"), QStringLiteral("settings_disabled_gui"),
        QStringLiteral("settings_original_conflict_gui"),
        QStringLiteral("phase2_sequence_history_preview"),
        QStringLiteral("demo_management_probe"),
#ifdef QKM_IBINPUT_OUTPUT_PROBE
        QStringLiteral("burst_stop_epoch_release"),
        QStringLiteral("burst_stop_release_interval"),
        QStringLiteral("burst_stop_multiinput_alias"),
        QStringLiteral("fn_burst_stop_epoch_guard"),
        QStringLiteral("ibinput_direct_switch_deadlock"),
        QStringLiteral("ibinput_restart_stop_deadlock"),
        QStringLiteral("ibinput_seamless_to_sendinput_leak"),
        QStringLiteral("ibinput_zero_timeout_global_switch"),
        QStringLiteral("ibinput_duplicate_unhook_preserves_stop_action"),
        QStringLiteral("ibinput_mixed_switch_releases_outputs"),
        QStringLiteral("ibinput_defer_load_preserves_stop_action"),
        QStringLiteral("ibinput_direct_switch_uses_old_source"),
        QStringLiteral("ibinput_abc_switch_preserves_old_source"),
#endif
    };
    bool knownCase = cases.contains(mode);
    for (const auto &spec : repeatSpecs()) { knownCase = knownCase || mode == spec.name; }
    if (!knownCase || path.isEmpty()) { return 2; }
    wchar_t desktop[256]{};
    const bool desktopObserved = GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),
        UOI_NAME, desktop, sizeof(desktop), nullptr);
    result = new LifecycleResult;
    if ((mode == QStringLiteral("gui_stop_restore") || mode == QStringLiteral("gui_stop_restore_timeout"))
        && !prepareGuiStopReturnFixture()) { return 2; }
#ifdef QKM_IBINPUT_OUTPUT_PROBE
    if (mode.startsWith(QStringLiteral("ibinput_")) && !prepareIbInputLifecycleFixture(mode)) { return 2; }
#endif
    QStringList startupArguments;
    for (int index = 1; index < argc; ++index) startupArguments.append(QString::fromLocal8Bit(argv[index]));
    const bool demoMode = QkmAutomation::parseStartupPurpose(startupArguments) == QkmAutomation::StartupPurpose::ConfigurationOnly;
    FILTERKEYS filterBefore{}, filterAfter{};
    filterBefore.cbSize = filterAfter.cbSize = sizeof(FILTERKEYS);
    const bool filterRead = !demoMode || SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof(filterBefore), &filterBefore, 0);
    const int code = qkmProductMain(argc, argv);
    const bool filterUnchanged = !demoMode || (filterRead
        && SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof(filterAfter), &filterAfter, 0)
        && filterBefore.dwFlags == filterAfter.dwFlags && filterBefore.iWaitMSec == filterAfter.iWaitMSec
        && filterBefore.iDelayMSec == filterAfter.iDelayMSec && filterBefore.iRepeatMSec == filterAfter.iRepeatMSec
        && filterBefore.iBounceMSec == filterAfter.iBounceMSec);
#ifdef QKM_ENABLE_ASAN
    const bool asanRuntimeLoaded = GetModuleHandleW(L"clang_rt.asan_dynamic-x86_64.dll") != nullptr;
    result->passed = result->passed && asanRuntimeLoaded;
#endif
    const bool passed = code == 0 && result->passed && filterUnchanged && SendInputTask::s_SendInputTaskControllerMap.isEmpty()
        && InputProducerWorkItem::outstanding() == 0
        && result->downStarted.loadAcquire() == result->downFinished.loadAcquire();
    QJsonObject evidence{{QStringLiteral("case"), mode}, {QStringLiteral("passed"), passed},
        {QStringLiteral("activeAtCleanup"), result->activeAtCleanup}, {QStringLiteral("pauseAtCleanup"), result->pauseAtCleanup},
        {QStringLiteral("cleanupMs"), result->cleanupMs}, {QStringLiteral("downStarted"), result->downStarted.loadAcquire()},
        {QStringLiteral("downFinished"), result->downFinished.loadAcquire()}, {QStringLiteral("upStarted"), result->upStarted.loadAcquire()},
        {QStringLiteral("upFinished"), result->upFinished.loadAcquire()}, {QStringLiteral("cancelledDown"), result->cancelledDown.loadAcquire()},
        {QStringLiteral("borrowerCalls"), result->borrowerCalls.loadAcquire()},
        {QStringLiteral("desktop"), desktopObserved ? QString::fromWCharArray(desktop) : QString()},
        {QStringLiteral("stoppedBeforeSubmission"), result->stoppedBeforeSubmission},
        {QStringLiteral("controllersEmptyBeforeDispatch"), result->controllersEmptyBeforeDispatch},
        {QStringLiteral("pendingAfterDispatch"), result->pendingAfterDispatch},
        {QStringLiteral("stopDownQueued"), result->stopDownQueued},
        {QStringLiteral("stopUpQueued"), result->stopUpQueued},
        {QStringLiteral("workAtSubmission"), QString::number(result->workAtSubmission)},
        {QStringLiteral("workAtBarrier"), QString::number(result->workAtBarrier)},
        {QStringLiteral("workAtSecondBarrier"), QString::number(result->workAtSecondBarrier)},
        {QStringLiteral("workAfterQueueClear"), QString::number(result->workAfterQueueClear)},
        {QStringLiteral("workAfterJoin"), QString::number(result->workAfterJoin)},
        {QStringLiteral("workAtExit"), QString::number(SendInputWorkItem::outstanding())},
        {QStringLiteral("sourceGateBefore"), result->sourceGateBefore},
        {QStringLiteral("sourceRevisionTrace"), QJsonArray::fromStringList(result->sourceRevisionTrace)},
        {QStringLiteral("sourceGateAfter"), result->sourceGateAfter},
        {QStringLiteral("idleStatesChecked"), result->idleStatesChecked},
        {QStringLiteral("callbackDownsTracked"), result->callbackDownsTracked},
        {QStringLiteral("callbackUpsTracked"), result->callbackUpsTracked},
        {QStringLiteral("inputProducerTrace"), QJsonArray::fromStringList(result->inputProducerTrace)},
        {QStringLiteral("producerSubmissions"), result->producerSubmissions},
        {QStringLiteral("producersWhileTaskWaiting"), QString::number(result->producersWhileTaskWaiting)},
        {QStringLiteral("producersAtExit"), QString::number(InputProducerWorkItem::outstanding())},
        {QStringLiteral("fenceFirstGeneration"), QString::number(result->fenceFirstGeneration)},
        {QStringLiteral("fenceLastGeneration"), QString::number(result->fenceLastGeneration)},
        {QStringLiteral("fenceCancelledGeneration"), QString::number(result->fenceCancelledGeneration)},
        {QStringLiteral("fenceReachedCount"), result->fenceReachedCount},
        {QStringLiteral("fenceGuiTurns"), result->fenceGuiTurns},
        {QStringLiteral("fenceOwnersAtRelease"), result->fenceOwnersAtRelease},
        {QStringLiteral("fencePendingAtRelease"), result->fencePendingAtRelease},
        {QStringLiteral("fenceCancelledHookIgnored"), result->fenceCancelledHookIgnored},
        {QStringLiteral("fenceInterceptionContextAvailable"), result->fenceInterceptionContextAvailable},
        {QStringLiteral("ownerFenceTrace"), QJsonArray::fromStringList(result->ownerFenceTrace)},
        {QStringLiteral("burstCycleTimerDestroyed"), result->burstCycleTimerDestroyed},
        {QStringLiteral("burstPressTimerDestroyed"), result->burstPressTimerDestroyed},
        {QStringLiteral("burstSourceContainsKeyAtCleanup"), result->burstSourceContainsKeyAtCleanup},
        {QStringLiteral("drainGuiTurns"), result->drainGuiTurns.loadAcquire()},
        {QStringLiteral("drainTrace"), QJsonArray::fromStringList(result->drainTrace)},
        {QStringLiteral("guiStopDowns"), result->guiStopDowns.loadAcquire()},
        {QStringLiteral("guiStopUps"), result->guiStopUps.loadAcquire()},
        {QStringLiteral("guiStopUnhooks"), result->guiStopUnhooks},
        {QStringLiteral("guiStopTimeouts"), result->guiStopTimeouts},
        {QStringLiteral("guiStopCompletions"), result->guiStopCompletions},
        {QStringLiteral("guiStopTurns"), result->guiStopTurns},
        {QStringLiteral("guiStopBlockedBeforeUnhook"), result->guiStopBlockedBeforeUnhook},
        {QStringLiteral("guiStopBlockedAtTimeout"), result->guiStopBlockedAtTimeout},
        {QStringLiteral("guiStopAdmissionRejected"), result->guiStopAdmissionRejected},
        {QStringLiteral("guiStopTrace"), QJsonArray::fromStringList(result->guiStopTrace)},
        {QStringLiteral("guiStopLastOperation"), QString::number(result->guiStopLastOperation)},
        {QStringLiteral("guiStopLastFence"), QString::number(result->guiStopLastFence)},
        {QStringLiteral("guiStopStaleIgnored"), result->guiStopStaleIgnored},
        {QStringLiteral("guiStopReturnCaptured"), result->guiStopReturnCaptured},
        {QStringLiteral("guiStopReturnLoaded"), result->guiStopReturnLoaded},
        {QStringLiteral("guiStopBusySourceChecks"), result->guiStopBusySourceChecks},
        {QStringLiteral("drainResourcesIntact"), result->drainResourcesIntact},
        {QStringLiteral("drainFinalPoolsFinished"), result->drainFinalPoolsFinished},
        {QStringLiteral("buttonLockAfterDispatch"), result->buttonLockAfterDispatch},
        {QStringLiteral("lifecycleDispatchTrace"), QJsonArray::fromStringList(result->lifecycleDispatchTrace)},
        {QStringLiteral("sourceContextTrace"), QJsonArray::fromStringList(result->sourceContextTrace)},
        {QStringLiteral("virtualReleaseTrace"), QJsonArray::fromStringList(result->virtualReleaseTrace)},
        {QStringLiteral("mappingAddition"), result->mappingAdditionEvidence},
        {QStringLiteral("mappingEquality"), result->mappingEqualityEvidence},
        {QStringLiteral("settingsSerialization"), result->settingsSerializationEvidence},
        {QStringLiteral("settingsGeneral"), result->settingsGeneralEvidence},
        {QStringLiteral("commonComments"), result->commonCommentsEvidence},
        {QStringLiteral("uiLocalization"), result->uiLocalizationEvidence},
        {QStringLiteral("ibInputLifecycle"), result->ibInputLifecycleEvidence},
        {QStringLiteral("repeatRounds"), result->repeatRounds.loadAcquire()},
        {QStringLiteral("repeatRuns"), result->repeatRuns},
        {QStringLiteral("repeatTrace"), QJsonArray::fromStringList(result->repeatTrace)}};
    if (demoMode) {
        evidence.insert(QStringLiteral("execution_policy"), QkmAutomation::configurationOnlyPolicy());
        evidence.insert(QStringLiteral("system_filter_keys_unchanged"), filterUnchanged);
        evidence.insert(QStringLiteral("effect_denials"), QString::number(QkmAutomation::demoEffectDenialsForTest()));
#ifdef QKM_IBINPUT_OUTPUT_PROBE
        evidence.insert(QStringLiteral("native_boundary_calls_at_exit"), QkmNativeOutputProbe::counts());
        for (const auto &value : QkmNativeOutputProbe::counts()) {
            if (value.toInt() != 0) evidence.insert(QStringLiteral("passed"), false);
        }
#endif
    }
#ifdef QKM_ENABLE_ASAN
    evidence.insert(QStringLiteral("asan_runtime_loaded"), asanRuntimeLoaded);
#endif
    delete result;
    result = nullptr;
    QFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(QJsonDocument(evidence).toJson()) < 0) { return 2; }
    return evidence.value(QStringLiteral("passed")).toBool() ? 0 : 2;
}
