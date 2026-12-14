#include <windows.h>
#include <ViGEm/Client.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

namespace {

struct ManagedTarget {
    enum class Kind {
        Xbox360,
        DualShock4
    };

    PVIGEM_TARGET handle = nullptr;
    Kind kind = Kind::Xbox360;
    std::uint16_t ds4Timestamp = 0;
    std::uint8_t ds4PacketCounter = 0;
};

struct FeederContext {
    PVIGEM_CLIENT client = nullptr;
    std::map<std::string, ManagedTarget> targets;

    void cleanupAll()
    {
        if (client != nullptr) {
            for (auto &entry : targets) {
                if (entry.second.handle != nullptr) {
                    if (vigem_target_is_attached(entry.second.handle)) {
                        vigem_target_remove(client, entry.second.handle);
                    }
                    vigem_target_free(entry.second.handle);
                    entry.second.handle = nullptr;
                }
            }
            targets.clear();
            vigem_disconnect(client);
            vigem_free(client);
            client = nullptr;
        }
        else {
            for (auto &entry : targets) {
                if (entry.second.handle != nullptr) {
                    vigem_target_free(entry.second.handle);
                    entry.second.handle = nullptr;
                }
            }
            targets.clear();
        }
    }

    ~FeederContext()
    {
        cleanupAll();
    }
};

std::atomic<bool> g_stopRequested{false};

BOOL WINAPI consoleCtrlHandler(DWORD ctrlType)
{
    switch (ctrlType) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
    case CTRL_CLOSE_EVENT:
    case CTRL_SHUTDOWN_EVENT:
        g_stopRequested.store(true);
        return TRUE;
    default:
        return FALSE;
    }
}

bool parseUInt32(const std::string &token, std::uint32_t &outValue, int base = 0)
{
    if (token.empty()) {
        return false;
    }
    char *endPtr = nullptr;
    const unsigned long parsed = std::strtoul(token.c_str(), &endPtr, base);
    if (endPtr == token.c_str() || *endPtr != '\0') {
        return false;
    }
    outValue = static_cast<std::uint32_t>(parsed);
    return true;
}

bool parseInt32(const std::string &token, std::int32_t &outValue)
{
    if (token.empty()) {
        return false;
    }
    char *endPtr = nullptr;
    const long parsed = std::strtol(token.c_str(), &endPtr, 0);
    if (endPtr == token.c_str() || *endPtr != '\0') {
        return false;
    }
    outValue = static_cast<std::int32_t>(parsed);
    return true;
}

void writeReply(const std::string &line)
{
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

std::string formatHex4(std::uint16_t value)
{
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "0x%04X", static_cast<unsigned int>(value));
    return std::string(buf);
}

bool handleAttach(FeederContext &ctx, ManagedTarget::Kind kind, std::istringstream &iss)
{
    std::string alias;
    if (!(iss >> alias) || alias.empty()) {
        writeReply("ERR missing_alias");
        return true;
    }
    if (ctx.targets.find(alias) != ctx.targets.end()) {
        writeReply("ERR alias_already_attached");
        return true;
    }

    std::string vidToken;
    std::string pidToken;
    bool hasCustomIds = false;
    std::uint32_t customVid = 0;
    std::uint32_t customPid = 0;
    if (iss >> vidToken >> pidToken) {
        if (!parseUInt32(vidToken, customVid, 0) || !parseUInt32(pidToken, customPid, 0)
            || customVid > 0xFFFFu || customPid > 0xFFFFu) {
            writeReply("ERR invalid_vid_pid");
            return true;
        }
        hasCustomIds = true;
    }

    PVIGEM_TARGET target = (kind == ManagedTarget::Kind::Xbox360)
        ? vigem_target_x360_alloc()
        : vigem_target_ds4_alloc();
    if (target == nullptr) {
        writeReply("ERR vigem_target_alloc_failed");
        return true;
    }

    if (hasCustomIds) {
        vigem_target_set_vid(target, static_cast<USHORT>(customVid));
        vigem_target_set_pid(target, static_cast<USHORT>(customPid));
    }

    const VIGEM_ERROR addErr = vigem_target_add(ctx.client, target);
    if (!VIGEM_SUCCESS(addErr)) {
        vigem_target_free(target);
        char msg[64]{};
        std::snprintf(msg, sizeof(msg), "ERR vigem_target_add_0x%08X", static_cast<unsigned int>(addErr));
        writeReply(msg);
        return true;
    }

    ManagedTarget managed;
    managed.handle = target;
    managed.kind = kind;
    ctx.targets.emplace(alias, managed);

    const std::uint16_t actualVid = static_cast<std::uint16_t>(vigem_target_get_vid(target));
    const std::uint16_t actualPid = static_cast<std::uint16_t>(vigem_target_get_pid(target));
    const char *kindStr = (kind == ManagedTarget::Kind::Xbox360) ? "x360" : "ds4";
    writeReply("OK ATTACHED " + alias + " " + kindStr + " " + formatHex4(actualVid) + " " + formatHex4(actualPid));
    return true;
}

bool handleDetach(FeederContext &ctx, std::istringstream &iss)
{
    std::string alias;
    if (!(iss >> alias) || alias.empty()) {
        writeReply("ERR missing_alias");
        return true;
    }
    auto it = ctx.targets.find(alias);
    if (it == ctx.targets.end()) {
        writeReply("ERR unknown_alias");
        return true;
    }

    PVIGEM_TARGET target = it->second.handle;
    VIGEM_ERROR rmErr = VIGEM_ERROR_NONE;
    if (target != nullptr) {
        if (vigem_target_is_attached(target)) {
            rmErr = vigem_target_remove(ctx.client, target);
        }
        vigem_target_free(target);
    }
    ctx.targets.erase(it);

    if (!VIGEM_SUCCESS(rmErr)) {
        char msg[64]{};
        std::snprintf(msg, sizeof(msg), "ERR vigem_target_remove_0x%08X", static_cast<unsigned int>(rmErr));
        writeReply(msg);
        return true;
    }
    writeReply("OK DETACHED " + alias);
    return true;
}

bool handleX360Report(FeederContext &ctx, std::istringstream &iss)
{
    std::string alias;
    std::string buttonsTok;
    std::string ltTok;
    std::string rtTok;
    std::string lxTok;
    std::string lyTok;
    std::string rxTok;
    std::string ryTok;
    if (!(iss >> alias >> buttonsTok >> ltTok >> rtTok >> lxTok >> lyTok >> rxTok >> ryTok)) {
        writeReply("ERR usage_X360_REPORT");
        return true;
    }

    auto it = ctx.targets.find(alias);
    if (it == ctx.targets.end() || it->second.kind != ManagedTarget::Kind::Xbox360) {
        writeReply("ERR invalid_x360_alias");
        return true;
    }

    std::uint32_t buttons = 0;
    std::uint32_t lt = 0;
    std::uint32_t rt = 0;
    std::int32_t lx = 0;
    std::int32_t ly = 0;
    std::int32_t rx = 0;
    std::int32_t ry = 0;
    if (!parseUInt32(buttonsTok, buttons, 0) || !parseUInt32(ltTok, lt, 0) || !parseUInt32(rtTok, rt, 0)
        || !parseInt32(lxTok, lx) || !parseInt32(lyTok, ly) || !parseInt32(rxTok, rx) || !parseInt32(ryTok, ry)) {
        writeReply("ERR invalid_x360_values");
        return true;
    }

    XUSB_REPORT report{};
    XUSB_REPORT_INIT(&report);
    report.wButtons = static_cast<USHORT>(buttons & 0xFFFFu);
    report.bLeftTrigger = static_cast<BYTE>(lt > 255u ? 255u : lt);
    report.bRightTrigger = static_cast<BYTE>(rt > 255u ? 255u : rt);
    report.sThumbLX = static_cast<SHORT>(lx < -32768 ? -32768 : (lx > 32767 ? 32767 : lx));
    report.sThumbLY = static_cast<SHORT>(ly < -32768 ? -32768 : (ly > 32767 ? 32767 : ly));
    report.sThumbRX = static_cast<SHORT>(rx < -32768 ? -32768 : (rx > 32767 ? 32767 : rx));
    report.sThumbRY = static_cast<SHORT>(ry < -32768 ? -32768 : (ry > 32767 ? 32767 : ry));

    const VIGEM_ERROR err = vigem_target_x360_update(ctx.client, it->second.handle, report);
    if (!VIGEM_SUCCESS(err)) {
        char msg[64]{};
        std::snprintf(msg, sizeof(msg), "ERR x360_update_0x%08X", static_cast<unsigned int>(err));
        writeReply(msg);
        return true;
    }
    writeReply("OK");
    return true;
}

bool handleDs4Report(FeederContext &ctx, std::istringstream &iss)
{
    std::string alias;
    std::string buttonsTok;
    std::string specialTok;
    std::string dpadTok;
    std::string ltTok;
    std::string rtTok;
    std::string lxTok;
    std::string lyTok;
    std::string rxTok;
    std::string ryTok;
    if (!(iss >> alias >> buttonsTok >> specialTok >> dpadTok >> ltTok >> rtTok >> lxTok >> lyTok >> rxTok >> ryTok)) {
        writeReply("ERR usage_DS4_REPORT");
        return true;
    }

    auto it = ctx.targets.find(alias);
    if (it == ctx.targets.end() || it->second.kind != ManagedTarget::Kind::DualShock4) {
        writeReply("ERR invalid_ds4_alias");
        return true;
    }

    std::uint32_t buttons = 0;
    std::uint32_t special = 0;
    std::uint32_t dpad = DS4_BUTTON_DPAD_NONE;
    std::uint32_t lt = 0;
    std::uint32_t rt = 0;
    std::uint32_t lx = 0x80u;
    std::uint32_t ly = 0x80u;
    std::uint32_t rx = 0x80u;
    std::uint32_t ry = 0x80u;
    if (!parseUInt32(buttonsTok, buttons, 0) || !parseUInt32(specialTok, special, 0)
        || !parseUInt32(dpadTok, dpad, 0) || !parseUInt32(ltTok, lt, 0) || !parseUInt32(rtTok, rt, 0)
        || !parseUInt32(lxTok, lx, 0) || !parseUInt32(lyTok, ly, 0)
        || !parseUInt32(rxTok, rx, 0) || !parseUInt32(ryTok, ry, 0)) {
        writeReply("ERR invalid_ds4_values");
        return true;
    }

    DS4_REPORT_EX report{};
    DS4_REPORT_INIT_EX(&report);
    report.Report.wButtons = static_cast<USHORT>(buttons & 0xFFF0u);
    DS4_SET_DPAD_EX(&report, static_cast<DS4_DPAD_DIRECTIONS>(dpad & 0xFu));
    report.Report.bSpecial = static_cast<BYTE>(special & 0xFFu);
    report.Report.bTriggerL = static_cast<BYTE>(lt > 255u ? 255u : lt);
    report.Report.bTriggerR = static_cast<BYTE>(rt > 255u ? 255u : rt);
    report.Report.bThumbLX = static_cast<BYTE>(lx > 255u ? 255u : lx);
    report.Report.bThumbLY = static_cast<BYTE>(ly > 255u ? 255u : ly);
    report.Report.bThumbRX = static_cast<BYTE>(rx > 255u ? 255u : rx);
    report.Report.bThumbRY = static_cast<BYTE>(ry > 255u ? 255u : ry);

    // Optional extended IMU + Touchpad parameters:
    // gyroX gyroY gyroZ accelX accelY accelZ touchDown touchX touchY
    std::string gxTok;
    if (iss >> gxTok) {
        std::string gyTok;
        std::string gzTok;
        std::string axTok;
        std::string ayTok;
        std::string azTok;
        std::string touchDownTok;
        std::string touchXTok;
        std::string touchYTok;
        if (!(iss >> gyTok >> gzTok >> axTok >> ayTok >> azTok >> touchDownTok >> touchXTok >> touchYTok)) {
            writeReply("ERR usage_DS4_REPORT_EXT");
            return true;
        }
        std::int32_t gx = 0;
        std::int32_t gy = 0;
        std::int32_t gz = 0;
        std::int32_t ax = 0;
        std::int32_t ay = 0;
        std::int32_t az = 0;
        std::uint32_t touchDown = 0;
        std::uint32_t touchX = 0;
        std::uint32_t touchY = 0;
        if (!parseInt32(gxTok, gx) || !parseInt32(gyTok, gy) || !parseInt32(gzTok, gz)
            || !parseInt32(axTok, ax) || !parseInt32(ayTok, ay) || !parseInt32(azTok, az)
            || !parseUInt32(touchDownTok, touchDown, 0)
            || !parseUInt32(touchXTok, touchX, 0)
            || !parseUInt32(touchYTok, touchY, 0)) {
            writeReply("ERR invalid_ds4_ext_values");
            return true;
        }
        it->second.ds4Timestamp = static_cast<std::uint16_t>(it->second.ds4Timestamp + 188u);
        report.Report.wTimestamp = it->second.ds4Timestamp;
        report.Report.wGyroX = static_cast<SHORT>(gx);
        report.Report.wGyroY = static_cast<SHORT>(gy);
        report.Report.wGyroZ = static_cast<SHORT>(gz);
        report.Report.wAccelX = static_cast<SHORT>(ax);
        report.Report.wAccelY = static_cast<SHORT>(ay);
        report.Report.wAccelZ = static_cast<SHORT>(az);
        report.Report.bTouchPacketsN = 1;
        report.Report.sCurrentTouch.bPacketCounter = ++it->second.ds4PacketCounter;
        if (touchDown != 0u) {
            const std::uint16_t x12 = static_cast<std::uint16_t>(touchX > 1919u ? 1919u : touchX);
            const std::uint16_t y12 = static_cast<std::uint16_t>(touchY > 942u ? 942u : touchY);
            report.Report.sCurrentTouch.bIsUpTrackingNum1 = 0x01; // bit 7 clear => finger down
            report.Report.sCurrentTouch.bTouchData1[0] = static_cast<BYTE>(x12 & 0xFFu);
            report.Report.sCurrentTouch.bTouchData1[1] = static_cast<BYTE>(((x12 >> 8) & 0x0Fu) | ((y12 & 0x0Fu) << 4));
            report.Report.sCurrentTouch.bTouchData1[2] = static_cast<BYTE>((y12 >> 4) & 0xFFu);
        }
        else {
            report.Report.sCurrentTouch.bIsUpTrackingNum1 = 0x81; // bit 7 set => finger up
        }
    }

    const VIGEM_ERROR err = vigem_target_ds4_update_ex(ctx.client, it->second.handle, report);
    if (!VIGEM_SUCCESS(err)) {
        char msg[64]{};
        std::snprintf(msg, sizeof(msg), "ERR ds4_update_ex_0x%08X", static_cast<unsigned int>(err));
        writeReply(msg);
        return true;
    }
    writeReply("OK");
    return true;
}

} // namespace

int main()
{
    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    FeederContext ctx;
    ctx.client = vigem_alloc();
    if (ctx.client == nullptr) {
        writeReply("ERR vigem_alloc_failed");
        return 2;
    }

    const VIGEM_ERROR connectErr = vigem_connect(ctx.client);
    if (!VIGEM_SUCCESS(connectErr)) {
        char msg[64]{};
        std::snprintf(msg, sizeof(msg), "ERR vigem_connect_0x%08X", static_cast<unsigned int>(connectErr));
        writeReply(msg);
        return 3;
    }

    writeReply("READY VIGEM");

    std::string line;
    while (!g_stopRequested.load() && std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }

        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            continue;
        }

        if (cmd == "PING") {
            writeReply("OK PONG");
        }
        else if (cmd == "ATTACH_X360") {
            handleAttach(ctx, ManagedTarget::Kind::Xbox360, iss);
        }
        else if (cmd == "ATTACH_DS4") {
            handleAttach(ctx, ManagedTarget::Kind::DualShock4, iss);
        }
        else if (cmd == "DETACH") {
            handleDetach(ctx, iss);
        }
        else if (cmd == "X360_REPORT") {
            handleX360Report(ctx, iss);
        }
        else if (cmd == "DS4_REPORT") {
            handleDs4Report(ctx, iss);
        }
        else if (cmd == "QUIT") {
            ctx.cleanupAll();
            writeReply("OK BYE");
            return 0;
        }
        else {
            writeReply("ERR unknown_command");
        }
    }

    ctx.cleanupAll();
    return 0;
}
