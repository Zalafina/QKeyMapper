#ifndef QKM_CRASH_CLIENT_H
#define QKM_CRASH_CLIENT_H
#include "crash_protocol.h"

namespace QkmDiagnostics {
bool start(const char *qtVersion, const char *variant);
void stop();
DWORD startupError();
const WCHAR *applicationDirectory();
HANDLE reporterHandle();
HANDLE notificationHandle();
struct SlotPulseSnapshot {
    bool expected = false;
    DWORD threadId = 0;
    LONG count = 0;
};
struct StatusSnapshot {
    bool available = false;
    bool reporterRunning = false;
    DWORD startupError = 0;
    bool hangEnabled = false;
    DWORD hangSeconds = DefaultHangSeconds;
    Phase phase = Starting;
    LONG progress = 0;
    LONG expectedThreadsMask = 0;
    SlotPulseSnapshot pulses[SlotCount] = {};
    bool hasResult = false;
    Result lastResult = {};
};
bool readResult(Result &result);
void readStatusSnapshot(StatusSnapshot &snapshot);
void configureHang(bool enabled, DWORD seconds);
bool hangEnabled();
void markPhase(Phase phase);
void markProgress();
void expectThread(Slot slot);
void beginHeartbeat(Slot slot);
void heartbeat(Slot slot);
void disableHang();
struct Session {
    Session(const char *qtVersion, const char *variant) { start(qtVersion, variant); }
    ~Session() { stop(); }
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;
};
}
#endif
