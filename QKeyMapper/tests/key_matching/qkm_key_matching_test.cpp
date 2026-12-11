#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <cstdio>
#include <cstdlib>

#define QKM_KEY_MATCHING_TESTING
#include "../../qkeymapper_worker.cpp"

namespace {
using Worker = QKeyMapper_Worker;
using namespace QKeyMapperConstants;

void keyMatchingTestUnexpectedDirectSend()
{
    std::fprintf(stderr, "FATAL: direct sendInputKeys() was reached in zero-input test!\n");
    std::fflush(stderr);
    std::_Exit(99);
}

struct EmittedEvent
{
    int rowIndex = -1;
    QStringList mappingKeys;
    int keyUpDown = KEY_DOWN;
    QString originalKey;
    int sendMode = SENDMODE_NORMAL;
};

int g_passedChecks = 0;
int g_failedChecks = 0;

void check(bool condition, const char *label)
{
    if (condition) {
        ++g_passedChecks;
        std::printf("PASS: %s\n", label);
    } else {
        ++g_failedChecks;
        std::printf("FAIL: %s\n", label);
    }
    std::fflush(stdout);
}

QString lpKey(const QString &base, int ms)
{
    return base + QString::fromUtf8(SEPARATOR_LONGPRESS) + QString::number(ms);
}

QString dpKey(const QString &base, int ms)
{
    return base + QString::fromUtf8(SEPARATOR_DOUBLEPRESS) + QString::number(ms);
}

QString dpStateKey(const QString &base)
{
    return base + QString::fromUtf8(SEPARATOR_DOUBLEPRESS);
}

MAP_KEYDATA makeRow(const QString &oriKey, const QString &mapKey, bool passThrough = false)
{
    MAP_KEYDATA row;
    row.Original_Key = oriKey;
    row.Mapping_Keys = QStringList{mapKey};
    row.MappingKeys_KeyUp = QStringList{mapKey};
    row.Pure_OriginalKeys = QStringList{oriKey};
    row.Pure_MappingKeys = QStringList{mapKey};
    row.PassThrough = passThrough;
    row.DisableFnKeySwitch = true;
    row.SendTiming = SENDTIMING_NORMAL;
    return row;
}

int countEvents(const QList<EmittedEvent> &events, const QString &mapKey, int keyUpDown)
{
    int count = 0;
    for (const EmittedEvent &ev : events) {
        if (ev.mappingKeys == QStringList{mapKey} && ev.keyUpDown == keyUpDown) {
            ++count;
        }
    }
    return count;
}

void resetWorkerState(QList<MAP_KEYDATA> &rows, QList<EmittedEvent> &events)
{
    events.clear();
    Worker::clearAllLongPressTimers();
    Worker::clearAllDoublePressTimers();
    {
        QMutexLocker locker(&s_PressedRealKeysListMutex);
        Worker::pressedRealKeysList.clear();
        Worker::pressedRealKeysListRemoveMultiInput.clear();
    }
    {
        QMutexLocker locker(&s_PressedTimedKeysListMutex);
        Worker::pressedLongPressKeysList.clear();
        Worker::pressedDoublePressKeysList.clear();
    }
    {
        QMutexLocker locker(&Worker::s_PressedMappingKeysMapMutex);
        Worker::pressedMappingKeysMap.clear();
    }
    Worker::combinationOriginalKeysList.clear();
    Worker::longPressOriginalKeysMap.clear();
    Worker::doublePressOriginalKeysMap.clear();
    QKeyMapper::KeyMappingDataList = &rows;
    Worker::collectCombinationOriginalKeysList();
    Worker::collectLongPressOriginalKeysMap();
    Worker::collectDoublePressOriginalKeysMap();
    Worker::s_MappingInputClosed.storeRelease(false);
    Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
}

// Replay the exact hook order: updatePressedRealKeysList -> handleTimedInterceptBeforeCombination -> detectCombinationKeys
struct HookStepResult
{
    int intercept = KEY_INTERCEPT_NONE;
    bool returnedEarlyFromTimed = false;
    bool timedBlocked = false;
    int comboDetected = KEY_INTERCEPT_NONE;
};

HookStepResult replayHookOrder(const QString &keycodeString, int keyupdown)
{
    HookStepResult r;
    r.intercept = Worker::updatePressedRealKeysList(keycodeString, keyupdown);
    r.returnedEarlyFromTimed = Worker::handleTimedInterceptBeforeCombination(keycodeString, keyupdown, r.intercept, r.timedBlocked);
    if (!r.returnedEarlyFromTimed) {
        r.comboDetected = Worker::detectCombinationKeys(keycodeString, keyupdown);
    }
    return r;
}

void runPureHelperMatrix()
{
    // Long-press prefix & device isolation matrix
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Space"), 300), QStringLiteral("S"), QStringLiteral("S")),
          "helper: Space⏲300 does not match S");
    check(Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Space"), 300), QStringLiteral("Space"), QStringLiteral("Space")),
          "helper: Space⏲300 matches Space");
    check(Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Space"), 300), QStringLiteral("Space@1"), QStringLiteral("Space")),
          "helper: generic Space⏲300 matches Space@1");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Space@1"), 300), QStringLiteral("Space@2"), QStringLiteral("Space")),
          "helper: device-specific Space@1⏲300 does not match Space@2");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Space@1"), 300), QStringLiteral("Space"), QStringLiteral("Space")),
          "helper: device-specific Space@1⏲300 does not match bare Space");
    check(Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Space@1"), 300), QStringLiteral("Space@1"), QStringLiteral("Space")),
          "helper: device-specific Space@1⏲300 matches Space@1");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Backspace"), 300), QStringLiteral("B"), QStringLiteral("B")),
          "helper: Backspace⏲300 does not match B");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("F10"), 300), QStringLiteral("F"), QStringLiteral("F")),
          "helper: F10⏲300 does not match F");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("F10"), 300), QStringLiteral("F1"), QStringLiteral("F1")),
          "helper: F10⏲300 does not match F1");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("L-Ctrl"), 300), QStringLiteral("L"), QStringLiteral("L")),
          "helper: L-Ctrl⏲300 does not match L");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("Joy-LS-Left_Light"), 300), QStringLiteral("Joy-LS-Left@0"), QStringLiteral("Joy-LS-Left")),
          "helper: Joy-LS-Left_Light⏲300 does not match Joy-LS-Left@0");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("L-Ctrl+Space"), 300), QStringLiteral("L"), QStringLiteral("L")),
          "helper: L-Ctrl+Space⏲300 does not match L");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("L-Ctrl+Space"), 300), QStringLiteral("L-Ctrl"), QStringLiteral("L-Ctrl")),
          "helper: L-Ctrl+Space⏲300 does not match L-Ctrl");
    check(Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("L-Ctrl+Space"), 300), QStringLiteral("L-Ctrl+Space"), QStringLiteral("L-Ctrl+Space")),
          "helper: L-Ctrl+Space⏲300 matches L-Ctrl+Space");
    check(!Worker::matchesLongPressOriginalKey(lpKey(QStringLiteral("L-Ctrl@1+Space"), 300), QStringLiteral("L-Ctrl@1+Space@2"), QStringLiteral("L-Ctrl@1+Space")),
          "helper: L-Ctrl@1+Space⏲300 does not match L-Ctrl@1+Space@2");
    check(!Worker::matchesLongPressOriginalKey(QStringLiteral("Space"), QStringLiteral("Space"), QStringLiteral("Space")),
          "helper: entry without long-press separator returns false");
    check(!Worker::matchesLongPressOriginalKey(QString::fromUtf8(SEPARATOR_LONGPRESS) + QStringLiteral("300"), QString(), QString()),
          "helper: empty base before long-press separator returns false");

    // Double-press helper matrix (handles both Space✖ and Space✖300)
    check(!Worker::matchesDoublePressOriginalKey(dpStateKey(QStringLiteral("Space")), QStringLiteral("S"), QStringLiteral("S")),
          "helper: Space✖ does not match S");
    check(Worker::matchesDoublePressOriginalKey(dpStateKey(QStringLiteral("Space")), QStringLiteral("Space"), QStringLiteral("Space")),
          "helper: Space✖ matches Space");
    check(Worker::matchesDoublePressOriginalKey(dpKey(QStringLiteral("Space"), 300), QStringLiteral("Space@1"), QStringLiteral("Space")),
          "helper: Space✖300 matches Space@1");
    check(!Worker::matchesDoublePressOriginalKey(dpStateKey(QStringLiteral("Space@1")), QStringLiteral("Space@2"), QStringLiteral("Space")),
          "helper: Space@1✖ does not match Space@2");
    check(Worker::matchesDoublePressOriginalKey(dpStateKey(QStringLiteral("Space@1")), QStringLiteral("Space@1"), QStringLiteral("Space")),
          "helper: Space@1✖ matches Space@1");
    check(!Worker::matchesDoublePressOriginalKey(QStringLiteral("Space"), QStringLiteral("Space"), QStringLiteral("Space")),
          "helper: entry without double-press separator returns false");

    // Combination token matrix
    const QStringList comboGeneric{QStringLiteral("L-Ctrl"), QStringLiteral("Space")};
    check(!Worker::matchesCombinationKeyToken(comboGeneric, QStringLiteral("S"), QStringLiteral("S")),
          "helper: combo [L-Ctrl, Space] does not match S");
    check(!Worker::matchesCombinationKeyToken(comboGeneric, QStringLiteral("L"), QStringLiteral("L")),
          "helper: combo [L-Ctrl, Space] does not match L");
    check(!Worker::matchesCombinationKeyToken(comboGeneric, QStringLiteral("C"), QStringLiteral("C")),
          "helper: combo [L-Ctrl, Space] does not match C");
    check(Worker::matchesCombinationKeyToken(comboGeneric, QStringLiteral("Space@1"), QStringLiteral("Space")),
          "helper: combo [L-Ctrl, Space] matches Space@1");

    const QStringList comboDevice{QStringLiteral("L-Ctrl"), QStringLiteral("Space@1")};
    check(!Worker::matchesCombinationKeyToken(comboDevice, QStringLiteral("Space@2"), QStringLiteral("Space")),
          "helper: combo [L-Ctrl, Space@1] does not match Space@2");
    check(Worker::matchesCombinationKeyToken(comboDevice, QStringLiteral("Space@1"), QStringLiteral("Space")),
          "helper: combo [L-Ctrl, Space@1] matches Space@1");
    check(Worker::matchesCombinationKeyToken(comboDevice, QStringLiteral("L-Ctrl@2"), QStringLiteral("L-Ctrl")),
          "helper: combo [L-Ctrl, Space@1] matches L-Ctrl@2 for device-agnostic modifier");

    // Hotkey trigger matrix (shared by DisplaySwitch / MappingStart / MappingStop / TabHotkeys)
    const QStringList heldCtrlF6{QStringLiteral("L-Ctrl"), QStringLiteral("F6")};
    check(Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), heldCtrlF6, QStringLiteral("F6"), KEY_DOWN),
          "helper: hotkey L-Ctrl+F6 triggers on F6 KEY_DOWN");
    check(Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), heldCtrlF6, QStringLiteral("F6@1"), KEY_DOWN),
          "helper: hotkey L-Ctrl+F6 triggers on F6@1 KEY_DOWN");
    check(!Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), heldCtrlF6, QStringLiteral("F"), KEY_DOWN),
          "helper: hotkey L-Ctrl+F6 does not trigger on substring F");
    check(!Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), heldCtrlF6, QStringLiteral("L"), KEY_DOWN),
          "helper: hotkey L-Ctrl+F6 does not trigger on substring L");
    check(!Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), heldCtrlF6, QStringLiteral("C"), KEY_DOWN),
          "helper: hotkey L-Ctrl+F6 does not trigger on substring C");
    check(!Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), heldCtrlF6, QStringLiteral("F6"), KEY_UP),
          "helper: hotkey L-Ctrl+F6 ignores KEY_UP");
    const QStringList reversedCtrlF6{QStringLiteral("F6"), QStringLiteral("L-Ctrl")};
    check(!Worker::matchesHotkeyTrigger(QStringLiteral("L-Ctrl+F6"), reversedCtrlF6, QStringLiteral("F6"), KEY_DOWN),
          "helper: hotkey L-Ctrl+F6 enforces press order");
    const QStringList heldSpace{QStringLiteral("Space")};
    check(!Worker::matchesHotkeyTrigger(QStringLiteral("Space"), heldSpace, QStringLiteral("S"), KEY_DOWN),
          "helper: single hotkey Space does not trigger on substring S");
    check(Worker::matchesHotkeyTrigger(QStringLiteral("Space"), heldSpace, QStringLiteral("Space"), KEY_DOWN),
          "helper: single hotkey Space triggers on Space KEY_DOWN");
    check(!Worker::matchesHotkeyTrigger(QString(), heldSpace, QStringLiteral("Space"), KEY_DOWN),
          "helper: empty hotkey returns false");
}

void runStateMachineScenarios(QList<EmittedEvent> &events)
{
    // Scenario 1: Exact reported bug (Space⏲300 -> W + Backspace⏲300 -> R)
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("Space"), 300), QStringLiteral("W")),
            makeRow(lpKey(QStringLiteral("Backspace"), 300), QStringLiteral("R"))
        };
        resetWorkerState(rows, events);

        Worker::updatePressedRealKeysList(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        check(countEvents(events, QStringLiteral("W"), KEY_DOWN) == 1 && countEvents(events, QStringLiteral("W"), KEY_UP) == 0,
              "S1: Space⏲300 -> W enters held-down state");

        Worker::updatePressedRealKeysList(QStringLiteral("S"), KEY_DOWN);
        const int interceptS = Worker::updatePressedRealKeysList(QStringLiteral("S"), KEY_UP);
        check(interceptS == KEY_INTERCEPT_NONE
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 0
              && Worker::isPressedLongPressKeysContains(rows[0].Original_Key),
              "S1: tapping S does not interrupt Space⏲300 -> W");

        const int interceptSpace = Worker::updatePressedRealKeysList(QStringLiteral("Space"), KEY_UP);
        check(interceptSpace == KEY_INTERCEPT_LONGPRESS_HANDLED
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S1: releasing Space emits W KEY_UP once and clears state");

        events.clear();
        Worker::updatePressedRealKeysList(QStringLiteral("Backspace"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("S"), KEY_DOWN);
        const int interceptSOnBS = Worker::updatePressedRealKeysList(QStringLiteral("S"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("B"), KEY_DOWN);
        const int interceptBOnBS = Worker::updatePressedRealKeysList(QStringLiteral("B"), KEY_UP);
        check(interceptSOnBS == KEY_INTERCEPT_NONE
              && interceptBOnBS == KEY_INTERCEPT_NONE
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 0
              && Worker::isPressedLongPressKeysContains(rows[1].Original_Key),
              "S1: neither S nor B interrupts Backspace⏲300 -> R");
        Worker::updatePressedRealKeysList(QStringLiteral("Backspace"), KEY_UP);
        check(countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S1: releasing Backspace emits R KEY_UP once");
    }

    // Scenario 2: F10/F1, Joy-LS-Left_Light/Joy-LS-Left@0, and dual-threshold Space⏲300 + Space⏲800
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("F10"), 300), QStringLiteral("X")),
            makeRow(lpKey(QStringLiteral("Joy-LS-Left_Light"), 300), QStringLiteral("Y")),
            makeRow(lpKey(QStringLiteral("Space"), 300), QStringLiteral("W")),
            makeRow(lpKey(QStringLiteral("Space"), 800), QStringLiteral("E"))
        };
        resetWorkerState(rows, events);

        Worker::updatePressedRealKeysList(QStringLiteral("F10"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Joy-LS-Left_Light@0"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[2].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[3].Original_Key, KEY_DOWN);

        Worker::updatePressedRealKeysList(QStringLiteral("F"), KEY_DOWN);
        const int intF = Worker::updatePressedRealKeysList(QStringLiteral("F"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("F1"), KEY_DOWN);
        const int intF1 = Worker::updatePressedRealKeysList(QStringLiteral("F1"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("Joy-LS-Left@0"), KEY_DOWN);
        const int intJoy = Worker::updatePressedRealKeysList(QStringLiteral("Joy-LS-Left@0"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("S"), KEY_DOWN);
        const int intS = Worker::updatePressedRealKeysList(QStringLiteral("S"), KEY_UP);
        check(intF == KEY_INTERCEPT_NONE && intF1 == KEY_INTERCEPT_NONE && intJoy == KEY_INTERCEPT_NONE && intS == KEY_INTERCEPT_NONE
              && countEvents(events, QStringLiteral("X"), KEY_UP) == 0
              && countEvents(events, QStringLiteral("Y"), KEY_UP) == 0
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 0
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 0
              && Worker::getPressedLongPressKeysListSnapshot().size() == 4,
              "S2: F/F1, Joy-LS-Left@0, and S do not interrupt F10, Joy-LS-Left_Light, or dual-threshold Space");

        Worker::updatePressedRealKeysList(QStringLiteral("Space"), KEY_UP);
        check(countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && Worker::getPressedLongPressKeysListSnapshot().size() == 2,
              "S2: releasing Space releases both Space⏲300 and Space⏲800 while leaving F10 and Joy-LS-Left_Light intact");

        Worker::updatePressedRealKeysList(QStringLiteral("F10"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("Joy-LS-Left_Light@0"), KEY_UP);
        check(countEvents(events, QStringLiteral("X"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("Y"), KEY_UP) == 1
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S2: releasing F10 and Joy-LS-Left_Light@0 releases X and Y cleanly");
    }

    // Scenario 3: Multi-input device isolation for both long-press and double-press
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("Space@1"), 300), QStringLiteral("W")),
            makeRow(dpKey(QStringLiteral("Tab@1"), 300), QStringLiteral("T"))
        };
        resetWorkerState(rows, events);

        Worker::updatePressedRealKeysList(QStringLiteral("Space@1"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Tab@1"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::clearAllDoublePressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        Worker::doublePressKeyProc(dpStateKey(QStringLiteral("Tab@1")), KEY_DOWN);

        Worker::updatePressedRealKeysList(QStringLiteral("Space@2"), KEY_DOWN);
        const int intSpace2 = Worker::updatePressedRealKeysList(QStringLiteral("Space@2"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("Tab@2"), KEY_DOWN);
        const int intTab2 = Worker::updatePressedRealKeysList(QStringLiteral("Tab@2"), KEY_UP);
        check(intSpace2 == KEY_INTERCEPT_NONE && intTab2 == KEY_INTERCEPT_NONE
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 0
              && countEvents(events, QStringLiteral("T"), KEY_UP) == 0
              && Worker::isPressedLongPressKeysContains(rows[0].Original_Key)
              && Worker::isPressedDoublePressKeysContains(dpStateKey(QStringLiteral("Tab@1"))),
              "S3: device @2 cannot interrupt @1 long-press or double-press");

        Worker::updatePressedRealKeysList(QStringLiteral("Space@1"), KEY_UP);
        Worker::updatePressedRealKeysList(QStringLiteral("Tab@1"), KEY_UP);
        check(countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("T"), KEY_UP) == 1
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty()
              && Worker::getPressedDoublePressKeysListSnapshot().isEmpty(),
              "S3: device @1 releases W and T cleanly");
    }

    // Scenario 4: Combination long-press alone (L-Ctrl+Space⏲300 -> W): tapping L does not interrupt, releasing L-Ctrl first cleans up
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("L-Ctrl+Space"), 300), QStringLiteral("W"))
        };
        resetWorkerState(rows, events);

        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        check(countEvents(events, QStringLiteral("W"), KEY_DOWN) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space"))
              && Worker::isPressedLongPressKeysContains(rows[0].Original_Key),
              "S4: L-Ctrl+Space⏲300 activates");

        replayHookOrder(QStringLiteral("L"), KEY_DOWN);
        const HookStepResult resLUp = replayHookOrder(QStringLiteral("L"), KEY_UP);
        check(resLUp.intercept == KEY_INTERCEPT_NONE
              && !resLUp.returnedEarlyFromTimed
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 0
              && Worker::isPressedLongPressKeysContains(rows[0].Original_Key),
              "S4: tapping L does not interrupt L-Ctrl+Space⏲300");

        const HookStepResult resCtrlUp = replayHookOrder(QStringLiteral("L-Ctrl"), KEY_UP);
        check(!resCtrlUp.returnedEarlyFromTimed
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("Space"))
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S4: releasing L-Ctrl first cleanly releases L-Ctrl+Space⏲300 and keeps Space pressed");

        replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S4: subsequent Space release clears remaining key without duplicate W KEY_UP");
    }

    // Scenario 5A: Shared key between single-key Space⏲300 -> W and combination L-Ctrl+Space⏲300 -> E (BOTH release orders)
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("Space"), 300), QStringLiteral("W")),
            makeRow(lpKey(QStringLiteral("L-Ctrl+Space"), 300), QStringLiteral("E"))
        };

        // Order 1: Release Space first while L-Ctrl remains held
        resetWorkerState(rows, events);
        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);
        check(countEvents(events, QStringLiteral("W"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("E"), KEY_DOWN) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space")),
              "S5A-Order1: both Space⏲300 and L-Ctrl+Space⏲300 active");

        const HookStepResult resSpaceFirst = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceFirst.returnedEarlyFromTimed && !resSpaceFirst.timedBlocked
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl"))
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S5A-Order1: releasing Space first releases both W and E once, returns passthrough, and keeps L-Ctrl held");

        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_UP);
        check(countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S5A-Order1: later L-Ctrl release clears L-Ctrl with no duplicate E KEY_UP");

        // Order 2: Release L-Ctrl first while Space remains held
        resetWorkerState(rows, events);
        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);

        const HookStepResult resCtrlFirst = replayHookOrder(QStringLiteral("L-Ctrl"), KEY_UP);
        check(!resCtrlFirst.returnedEarlyFromTimed
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 0
              && !Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("Space"))
              && Worker::isPressedLongPressKeysContains(rows[0].Original_Key)
              && !Worker::isPressedLongPressKeysContains(rows[1].Original_Key),
              "S5A-Order2: releasing L-Ctrl first releases E once while preserving Space and Space⏲300 (W)");

        const HookStepResult resSpaceLater = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceLater.returnedEarlyFromTimed && !resSpaceLater.timedBlocked
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty()
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S5A-Order2: later Space release releases W once with no duplicate E KEY_UP");
    }

    // Scenario 5B: Shared key between Space⏲300 -> W and plain L-Ctrl+Space -> E (Space released first)
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("Space"), 300), QStringLiteral("W")),
            makeRow(QStringLiteral("L-Ctrl+Space"), QStringLiteral("E"))
        };
        resetWorkerState(rows, events);
        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);

        const HookStepResult resSpaceFirst = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceFirst.returnedEarlyFromTimed && !resSpaceFirst.timedBlocked
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl")),
              "S5B: Space⏲300 + plain L-Ctrl+Space releasing Space first releases both W and E once and keeps L-Ctrl");

        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_UP);
        check(countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S5B: later L-Ctrl release clears L-Ctrl without duplicate E KEY_UP");
    }

    // Scenario 5C: Shared key between Space✖300 -> W (KEY_INTERCEPT_BLOCK on KEY_UP) and L-Ctrl+Space -> E
    {
        QList<MAP_KEYDATA> rows{
            makeRow(dpKey(QStringLiteral("Space"), 300), QStringLiteral("W")),
            makeRow(QStringLiteral("L-Ctrl+Space"), QStringLiteral("E"))
        };
        resetWorkerState(rows, events);
        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        Worker::clearAllDoublePressTimers();
        Worker::doublePressKeyProc(dpStateKey(QStringLiteral("Space")), KEY_DOWN);

        const HookStepResult resSpaceFirst = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceFirst.returnedEarlyFromTimed && resSpaceFirst.timedBlocked
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl"))
              && Worker::getPressedDoublePressKeysListSnapshot().isEmpty(),
              "S5C: Space✖300 + L-Ctrl+Space releasing Space first blocks Space UP and still cleans up L-Ctrl+Space once");

        replayHookOrder(QStringLiteral("L-Ctrl"), KEY_UP);
        check(countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S5C: later L-Ctrl release clears remaining key without duplicate E KEY_UP");
    }

    // Scenario 6: Combination substring & device isolation in detectCombinationKeys
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("L-Ctrl+Space"), QStringLiteral("X")),
            makeRow(QStringLiteral("L-Alt+Space@1"), QStringLiteral("Z"))
        };
        resetWorkerState(rows, events);

        Worker::updatePressedRealKeysList(QStringLiteral("L-Ctrl"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Space"), KEY_DOWN);
        const int comboDown = Worker::detectCombinationKeys(QStringLiteral("Space"), KEY_DOWN);
        check(comboDown == KEY_INTERCEPT_BLOCK && countEvents(events, QStringLiteral("X"), KEY_DOWN) == 1,
              "S6: L-Ctrl+Space triggers once on Space KEY_DOWN");

        for (const QString &subKey : {QStringLiteral("S"), QStringLiteral("L"), QStringLiteral("C")}) {
            Worker::updatePressedRealKeysList(subKey, KEY_DOWN);
            const int subDown = Worker::detectCombinationKeys(subKey, KEY_DOWN);
            Worker::updatePressedRealKeysList(subKey, KEY_UP);
            const int subUp = Worker::detectCombinationKeys(subKey, KEY_UP);
            check(subDown == KEY_INTERCEPT_NONE && subUp == KEY_INTERCEPT_NONE,
                  "S6: substring key does not trigger or intercept active L-Ctrl+Space");
        }
        check(countEvents(events, QStringLiteral("X"), KEY_DOWN) == 1 && countEvents(events, QStringLiteral("X"), KEY_UP) == 0,
              "S6: L-Ctrl+Space unaffected by S/L/C taps");

        // Multi-input combination isolation: L-Alt+Space@1 must ignore Space@2
        resetWorkerState(rows, events);
        Worker::updatePressedRealKeysList(QStringLiteral("L-Alt@1"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Space@1"), KEY_DOWN);
        const int dev1Down = Worker::detectCombinationKeys(QStringLiteral("Space@1"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Space@2"), KEY_DOWN);
        const int dev2Down = Worker::detectCombinationKeys(QStringLiteral("Space@2"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Space@2"), KEY_UP);
        const int dev2Up = Worker::detectCombinationKeys(QStringLiteral("Space@2"), KEY_UP);
        check(dev1Down == KEY_INTERCEPT_BLOCK
              && dev2Down == KEY_INTERCEPT_NONE
              && dev2Up == KEY_INTERCEPT_NONE
              && countEvents(events, QStringLiteral("Z"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("Z"), KEY_UP) == 0,
              "S6: L-Alt+Space@1 ignores Space@2 DOWN/UP");
    }

    // Scenario 7: clearLongPressTimer and clearDoublePressTimer exact matching and @device isolation
    {
        QList<MAP_KEYDATA> rows;
        resetWorkerState(rows, events);

        {
            QMutexLocker locker(&g_longPressStateMutex);
            g_longPressStateMap.insert(lpKey(QStringLiteral("Space"), 300), PressTimerState{1, 999999});
            g_longPressStateMap.insert(lpKey(QStringLiteral("Space@1"), 300), PressTimerState{2, 999999});
            g_longPressStateMap.insert(lpKey(QStringLiteral("Backspace"), 300), PressTimerState{3, 999999});
        }
        Worker::clearLongPressTimer(QStringLiteral("S"));
        Worker::clearLongPressTimer(QStringLiteral("B"));
        Worker::clearLongPressTimer(QStringLiteral("Space@2"));
        {
            QMutexLocker locker(&g_longPressStateMutex);
            check(g_longPressStateMap.contains(lpKey(QStringLiteral("Space@1"), 300))
                  && g_longPressStateMap.contains(lpKey(QStringLiteral("Backspace"), 300))
                  && !g_longPressStateMap.contains(lpKey(QStringLiteral("Space"), 300)),
                  "S7: clearLongPressTimer ignores S/B and keeps Space@1 on Space@2 while clearing generic Space");
        }
        Worker::clearLongPressTimer(QStringLiteral("Space@1"));
        {
            QMutexLocker locker(&g_longPressStateMutex);
            check(!g_longPressStateMap.contains(lpKey(QStringLiteral("Space@1"), 300))
                  && g_longPressStateMap.contains(lpKey(QStringLiteral("Backspace"), 300)),
                  "S7: clearLongPressTimer(\"Space@1\") removes only Space@1⏲300");
        }

        {
            QMutexLocker locker(&g_doublePressStateMutex);
            g_doublePressStateMap.insert(dpStateKey(QStringLiteral("Space")), PressTimerState{1, 999999});
            g_doublePressStateMap.insert(dpStateKey(QStringLiteral("Space@1")), PressTimerState{2, 999999});
            g_doublePressStateMap.insert(dpStateKey(QStringLiteral("F10")), PressTimerState{3, 999999});
        }
        Worker::clearDoublePressTimer(QStringLiteral("S"));
        Worker::clearDoublePressTimer(QStringLiteral("1"));
        Worker::clearDoublePressTimer(QStringLiteral("F1"));
        {
            QMutexLocker locker(&g_doublePressStateMutex);
            check(g_doublePressStateMap.size() == 3,
                  "S7: clearDoublePressTimer ignores substring keys S, 1, F1");
        }
        Worker::clearDoublePressTimer(QStringLiteral("Space@2"));
        {
            QMutexLocker locker(&g_doublePressStateMutex);
            check(g_doublePressStateMap.contains(dpStateKey(QStringLiteral("Space@1")))
                  && g_doublePressStateMap.contains(dpStateKey(QStringLiteral("F10")))
                  && !g_doublePressStateMap.contains(dpStateKey(QStringLiteral("Space"))),
                  "S7: clearDoublePressTimer(\"Space@2\") preserves Space@1✖ and F10✖ while clearing generic Space✖");
        }
        Worker::clearDoublePressTimer(QStringLiteral("Space@1"));
        {
            QMutexLocker locker(&g_doublePressStateMutex);
            check(!g_doublePressStateMap.contains(dpStateKey(QStringLiteral("Space@1")))
                  && g_doublePressStateMap.contains(dpStateKey(QStringLiteral("F10"))),
                  "S7: clearDoublePressTimer(\"Space@1\") removes Space@1✖ and preserves F10✖");
        }
    }

    // Scenario 8A: Overlapping active long-press combinations sharing Space WITH single-key Space⏲300 early return
    // (Space⏲300 -> W, Space+F8⏲300 -> E, Space+F9⏲300 -> R, plus unrelated F8+F9 -> Q)
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("Space"), 300), QStringLiteral("W")),
            makeRow(lpKey(QStringLiteral("Space+F8"), 300), QStringLiteral("E")),
            makeRow(lpKey(QStringLiteral("Space+F9"), 300), QStringLiteral("R")),
            makeRow(QStringLiteral("F8+F9"), QStringLiteral("Q"))
        };
        resetWorkerState(rows, events);

        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F8"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F9"), KEY_DOWN);
        // Activate F8+F9 explicitly as well since F9 KEY_DOWN hit Space+F9 first by table order.
        Worker::CombinationKeyProc(3, QStringLiteral("F8+F9"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[2].Original_Key, KEY_DOWN);
        check(countEvents(events, QStringLiteral("W"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("E"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("R"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("Q"), KEY_DOWN) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("Space+F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("Space+F9"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F8+F9")),
              "S8A: Space⏲300, Space+F8⏲300, Space+F9⏲300, and F8+F9 are all active");

        const HookStepResult resSpaceUp = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceUp.intercept == KEY_INTERCEPT_LONGPRESS_HANDLED
              && resSpaceUp.returnedEarlyFromTimed && !resSpaceUp.timedBlocked
              && countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("Q"), KEY_UP) == 0
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F8"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F9"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F9"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F8+F9"))
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S8A: releasing Space releases W, E, and R once, preserves passthrough, and keeps F8/F9/F8+F9 held");

        replayHookOrder(QStringLiteral("F8"), KEY_UP);
        replayHookOrder(QStringLiteral("F9"), KEY_UP);
        check(countEvents(events, QStringLiteral("W"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("Q"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty()
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S8A: subsequent F8 and F9 releases clean up Q without duplicate W/E/R KEY_UP");
    }

    // Scenario 8B: Overlapping active long-press combinations sharing Space WITHOUT single-key timed early return
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("Space+F8"), 300), QStringLiteral("E")),
            makeRow(lpKey(QStringLiteral("Space+F9"), 300), QStringLiteral("R"))
        };
        resetWorkerState(rows, events);

        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F8"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F9"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);
        check(countEvents(events, QStringLiteral("E"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("R"), KEY_DOWN) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("Space+F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("Space+F9")),
              "S8B: Space+F8⏲300 and Space+F9⏲300 both active without single-key timed mapping");

        const HookStepResult resSpaceUp = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceUp.intercept == KEY_INTERCEPT_NONE
              && !resSpaceUp.returnedEarlyFromTimed
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F8"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F9"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F9"))
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S8B: releasing Space cleans up both Space+F8⏲300 and Space+F9⏲300 while keeping F8 and F9 held");

        replayHookOrder(QStringLiteral("F8"), KEY_UP);
        replayHookOrder(QStringLiteral("F9"), KEY_UP);
        check(countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S8B: subsequent F8 and F9 releases do not duplicate E/R KEY_UP");
    }

    // Scenario 8C: Overlapping plain combinations preserve intercept semantics on shared KEY_UP
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("Space+F8"), QStringLiteral("E"), false),
            makeRow(QStringLiteral("Space+F9"), QStringLiteral("R"), true)
        };
        resetWorkerState(rows, events);

        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F8"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F9"), KEY_DOWN);
        const HookStepResult resSpaceUp = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceUp.comboDetected == KEY_INTERCEPT_BLOCK_COMBINATIONKEYUP
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F9"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F8"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F9")),
              "S8C: overlapping plain combinations release both E and R and preserve first-match intercept");

        replayHookOrder(QStringLiteral("F8"), KEY_UP);
        replayHookOrder(QStringLiteral("F9"), KEY_UP);
        check(countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S8C: later F8/F9 releases leave clean state with no duplicate KEY_UP");
    }

    // Scenario 8D: Overlapping wheel combinations let blocking combo override passthrough on KEY_UP
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("L-Ctrl+Mouse-WheelUp"), QStringLiteral("E"), true),
            makeRow(QStringLiteral("L-Shift+Mouse-WheelUp"), QStringLiteral("R"), false)
        };
        resetWorkerState(rows, events);

        Worker::updatePressedRealKeysList(QStringLiteral("L-Ctrl"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("L-Shift"), KEY_DOWN);
        Worker::updatePressedRealKeysList(QStringLiteral("Mouse-WheelUp"), KEY_DOWN);
        Worker::CombinationKeyProc(0, QStringLiteral("L-Ctrl+Mouse-WheelUp"), KEY_DOWN);
        Worker::CombinationKeyProc(1, QStringLiteral("L-Shift+Mouse-WheelUp"), KEY_DOWN);
        const HookStepResult resWheelUp = replayHookOrder(QStringLiteral("Mouse-WheelUp"), KEY_UP);
        check(resWheelUp.comboDetected == KEY_INTERCEPT_BLOCK
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Ctrl"))
              && Worker::isPressedRealKeysContains(QStringLiteral("L-Shift")),
              "S8D: overlapping wheel combinations clean up both and preserve KEY_INTERCEPT_BLOCK");
    }

    // Scenario 8E: Mixed overlapping timed-only first (F8+Space⏲300 -> E) + plain second (Space+F9 -> R)
    // while F10 -> Space holds virtual Space: first timed combo's KEY_INTERCEPT_NONE must be preserved
    // so Hook reaches isPressedVirtualKeysContains("Space") guard while both E and R release once.
    {
        QList<MAP_KEYDATA> rows{
            makeRow(lpKey(QStringLiteral("F8+Space"), 300), QStringLiteral("E")),
            makeRow(QStringLiteral("Space+F9"), QStringLiteral("R"), false),
            makeRow(QStringLiteral("F10"), QStringLiteral("Space"))
        };
        resetWorkerState(rows, events);
        Worker::clearPressedVirtualKeysList();
        Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Space"));

        replayHookOrder(QStringLiteral("F8"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F9"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[0].Original_Key, KEY_DOWN);
        check(countEvents(events, QStringLiteral("E"), KEY_DOWN) == 1
              && countEvents(events, QStringLiteral("R"), KEY_DOWN) == 1
              && Worker::isPressedRealKeysContains(QStringLiteral("F8+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("Space+F9"))
              && Worker::isPressedVirtualKeysContains(QStringLiteral("Space")),
              "S8E: timed F8+Space⏲300, plain Space+F9, and virtual Space (from F10) are all active");

        const int bareSpaceRow = QKeyMapper::findOriKeyInKeyMappingDataList(QStringLiteral("Space"));
        const HookStepResult resSpaceUp = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        // Mirror LowLevelKeyboardHookProc virtual-key guard reached only when comboDetected == KEY_INTERCEPT_NONE:
        const bool hookReachedVirtualKeyGuard = (!resSpaceUp.returnedEarlyFromTimed
                                                 && resSpaceUp.comboDetected == KEY_INTERCEPT_NONE
                                                 && bareSpaceRow < 0
                                                 && Worker::isPressedVirtualKeysContains(QStringLiteral("Space")));
        check(resSpaceUp.intercept == KEY_INTERCEPT_NONE
              && !resSpaceUp.returnedEarlyFromTimed
              && resSpaceUp.comboDetected == KEY_INTERCEPT_NONE
              && hookReachedVirtualKeyGuard
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("F8+Space"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F9"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F9"))
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S8E: releasing Space cleans up both E and R while preserving KEY_INTERCEPT_NONE for virtual Space protection");

        replayHookOrder(QStringLiteral("F8"), KEY_UP);
        replayHookOrder(QStringLiteral("F9"), KEY_UP);
        Worker::removePressedVirtualKey(QStringLiteral("Space"));
        check(countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty()
              && !Worker::isPressedVirtualKeysContains(QStringLiteral("Space")),
              "S8E: subsequent F8/F9 releases leave clean state with no duplicate E/R KEY_UP");
    }

    // Scenario 8F: Reverse mixed order (plain Space+F9 first, timed-only F8+Space⏲300 second)
    // preserves first plain combination's KEY_INTERCEPT_BLOCK_COMBINATIONKEYUP while still releasing E.
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("Space+F9"), QStringLiteral("R"), false),
            makeRow(lpKey(QStringLiteral("F8+Space"), 300), QStringLiteral("E"))
        };
        resetWorkerState(rows, events);

        replayHookOrder(QStringLiteral("F8"), KEY_DOWN);
        replayHookOrder(QStringLiteral("Space"), KEY_DOWN);
        replayHookOrder(QStringLiteral("F9"), KEY_DOWN);
        Worker::clearAllLongPressTimers();
        Worker::longPressKeyProc(rows[1].Original_Key, KEY_DOWN);

        const HookStepResult resSpaceUp = replayHookOrder(QStringLiteral("Space"), KEY_UP);
        check(resSpaceUp.comboDetected == KEY_INTERCEPT_BLOCK_COMBINATIONKEYUP
              && countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && !Worker::isPressedRealKeysContains(QStringLiteral("Space+F9"))
              && !Worker::isPressedRealKeysContains(QStringLiteral("F8+Space"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F8"))
              && Worker::isPressedRealKeysContains(QStringLiteral("F9"))
              && Worker::getPressedLongPressKeysListSnapshot().isEmpty(),
              "S8F: plain-first mixed combinations release both R and E and preserve KEY_INTERCEPT_BLOCK_COMBINATIONKEYUP");

        replayHookOrder(QStringLiteral("F8"), KEY_UP);
        replayHookOrder(QStringLiteral("F9"), KEY_UP);
        check(countEvents(events, QStringLiteral("R"), KEY_UP) == 1
              && countEvents(events, QStringLiteral("E"), KEY_UP) == 1
              && Worker::getPressedRealKeysListSnapshot().isEmpty(),
              "S8F: subsequent F8/F9 releases leave clean state without duplicate KEY_UP");
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    Worker *worker = Worker::getInstance();
    const bool disconnected = QObject::disconnect(worker, &Worker::sendInputKeys_Signal, worker, &Worker::onSendInputKeys);
    QList<EmittedEvent> events;
    const auto observer = QObject::connect(
        worker,
        &Worker::sendInputKeys_Signal,
        worker,
        [&](int rowindex, QStringList inputKeys, int keyupdown, QString original_key, int sendmode, int /*sendvirtualkey_state*/,
            QList<MAP_KEYDATA> * /*keyMappingDataList*/, quint64 /*ibInputGeneration*/, QSharedPointer<SendInputWorkItem> /*work*/) {
            events.append(EmittedEvent{rowindex, inputKeys, keyupdown, original_key, sendmode});
        },
        Qt::DirectConnection);

    check(disconnected, "native sendInputKeys_Signal -> onSendInputKeys disconnected");
    runPureHelperMatrix();
    runStateMachineScenarios(events);

    QObject::disconnect(observer);
    Worker::clearAllLongPressTimers();
    Worker::clearAllDoublePressTimers();
    QKeyMapper::KeyMappingDataList = Q_NULLPTR;
    Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
    QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);

    std::printf("SUMMARY: passed=%d failed=%d\n", g_passedChecks, g_failedChecks);
    std::fflush(stdout);
    // Avoid atexit destruction of static QKeyMapper_Worker singleton after ~QCoreApplication().
    std::_Exit((g_failedChecks == 0) ? 0 : 2);
}
