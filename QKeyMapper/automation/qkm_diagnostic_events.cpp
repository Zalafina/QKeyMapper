#include "qkm_diagnostic_events.h"
#include "../diagnostics/crash_files.h"

#include <QDir>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <map>
#include <vector>
#include <windows.h>

namespace QkmAutomation {
namespace {

constexpr int MaxDetailStringCodeUnits = 128;
constexpr qint64 MaxSafeJsonInteger = 9007199254740991LL;

bool isAllowedCategory(const QString &category)
{
    return category == QLatin1String("mapping_run")
        || category == QLatin1String("mapping_change")
        || category == QLatin1String("diagnostics")
        || category == QLatin1String("ibinput")
        || category == QLatin1String("mcp_session");
}

QString normalizeSeverity(const QString &severity)
{
    if (severity == QLatin1String("warning") || severity == QLatin1String("error")) return severity;
    return QStringLiteral("info");
}

QString sanitizeShortText(const QString &input)
{
    QString out;
    out.reserve(qMin(input.size(), MaxDetailStringCodeUnits));
    for (int i = 0; i < input.size() && out.size() < MaxDetailStringCodeUnits; ++i) {
        const QChar ch = input.at(i);
        if (ch.unicode() < 0x20 || ch.unicode() == 0x7F) continue;
        out.append(ch);
    }
    return out;
}

bool isAllowedDetailKey(const QString &key)
{
    static const QSet<QString> allowed{
        QStringLiteral("action"),
        QStringLiteral("backend"),
        QStringLiteral("cancelled"),
        QStringLiteral("cleanup_completed"),
        QStringLiteral("cleanup_generation"),
        QStringLiteral("connected"),
        QStringLiteral("directory_error"),
        QStringLiteral("failure_stage"),
        QStringLiteral("fallback"),
        QStringLiteral("file_name"),
        QStringLiteral("gui_state"),
        QStringLiteral("kind"),
        QStringLiteral("metadata_error"),
        QStringLiteral("mode"),
        QStringLiteral("modified"),
        QStringLiteral("probe_send_supported"),
        QStringLiteral("requested_backend"),
        QStringLiteral("saved"),
        QStringLiteral("send_attempted"),
        QStringLiteral("send_call_accepted"),
        QStringLiteral("timed_out"),
        QStringLiteral("win32_error"),
    };
    return allowed.contains(key);
}

QJsonObject sanitizeDetails(const QJsonObject &details)
{
    QJsonObject clean;
    for (auto it = details.constBegin(); it != details.constEnd(); ++it) {
        if (!isAllowedDetailKey(it.key())) continue;
        const QJsonValue &val = it.value();
        if (val.isBool() || val.isNull()) {
            clean.insert(it.key(), val);
        } else if (val.isDouble()) {
            const double d = val.toDouble();
            if (std::isfinite(d)) clean.insert(it.key(), d);
        } else if (val.isString()) {
            clean.insert(it.key(), sanitizeShortText(val.toString()));
        }
    }
    return clean;
}

bool parseNonNegativeInt(const QJsonValue &value, qint64 maxValue, qint64 &out)
{
    if (!value.isDouble()) return false;
    const double d = value.toDouble();
    if (!std::isfinite(d) || std::floor(d) != d || d < 0.0 || d > double(maxValue)) return false;
    out = static_cast<qint64>(d);
    return true;
}

bool normalizeDirectoryPath(const QString &path, std::wstring &nativeOut)
{
    nativeOut.clear();
    if (path.isEmpty() || path.size() >= MAX_PATH) return false;
    QString native = QDir::toNativeSeparators(path);
    // Reject relative traversal segments; caller must supply an absolute local directory path.
    const QStringList parts = native.split(QLatin1Char('\\'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == QLatin1String(".") || part == QLatin1String("..")) return false;
    }
    while (native.size() > 3 && native.endsWith(QLatin1Char('\\'))) {
        native.chop(1);
    }
    if (native.isEmpty() || native.size() >= MAX_PATH) return false;
    nativeOut = native.toStdWString();
    return QkmDiagnostics::supportedPath(nativeOut);
}

bool queryNormalizedFinalPath(HANDLE handle, std::wstring &finalPathOut)
{
    finalPathOut.clear();
    WCHAR buf[QkmDiagnostics::PathCapacity + 16] = {};
    const DWORD len = GetFinalPathNameByHandleW(handle, buf, QkmDiagnostics::PathCapacity + 16, FILE_NAME_NORMALIZED);
    if (!len || len >= QkmDiagnostics::PathCapacity + 16) return false;
    finalPathOut.assign(buf, len);
    return true;
}

bool lockVerifiedDirectory(const std::wstring &nativePath, HANDLE &handleOut, std::wstring &finalPathOut, DWORD &volumeSerialOut)
{
    handleOut = INVALID_HANDLE_VALUE;
    finalPathOut.clear();
    volumeSerialOut = 0;
    // Reuse QkmDiagnostics::lockDirectory: denies FILE_SHARE_DELETE, rejects reparse points,
    // and enforces exact GetFinalPathNameByHandleW match against expected normalized path.
    HANDLE handle = QkmDiagnostics::lockDirectory(nativePath);
    if (handle == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info = {};
    if (!GetFileInformationByHandle(handle, &info)
        || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
        || !queryNormalizedFinalPath(handle, finalPathOut)) {
        CloseHandle(handle);
        return false;
    }
    volumeSerialOut = info.dwVolumeSerialNumber;
    handleOut = handle;
    return true;
}

QString fileTimeToIsoUtc(const FILETIME &ft)
{
    SYSTEMTIME st = {};
    if (!FileTimeToSystemTime(&ft, &st)) return {};
    return QStringLiteral("%1-%2-%3T%4:%5:%6.%7Z")
        .arg(st.wYear, 4, 10, QLatin1Char('0'))
        .arg(st.wMonth, 2, 10, QLatin1Char('0'))
        .arg(st.wDay, 2, 10, QLatin1Char('0'))
        .arg(st.wHour, 2, 10, QLatin1Char('0'))
        .arg(st.wMinute, 2, 10, QLatin1Char('0'))
        .arg(st.wSecond, 2, 10, QLatin1Char('0'))
        .arg(st.wMilliseconds, 3, 10, QLatin1Char('0'));
}

bool verifyDiagnosticMetadataHeader(const std::wstring &folderNative, const std::wstring &folderFinal,
    DWORD folderVolumeSerial, const QString &fileName, const QString &stem)
{
    if (fileName.isEmpty() || fileName.contains(QLatin1Char('\\')) || fileName.contains(QLatin1Char('/'))) {
        return false;
    }
    const std::wstring wFileName = fileName.toStdWString();
    const std::wstring fullPath = QkmDiagnostics::childPath(folderNative, wFileName);
    if (!QkmDiagnostics::supportedPath(fullPath)) return false;
    HANDLE file = CreateFileW(fullPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    QkmDiagnostics::FileHandle guard(file);
    BY_HANDLE_FILE_INFORMATION info = {};
    if (!GetFileInformationByHandle(file, &info)
        || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        || info.dwVolumeSerialNumber != folderVolumeSerial) {
        return false;
    }
    std::wstring actualFinal;
    const std::wstring expectedFinal = QkmDiagnostics::childPath(folderFinal, wFileName);
    if (!queryNormalizedFinalPath(file, actualFinal)
        || _wcsicmp(actualFinal.c_str(), expectedFinal.c_str()) != 0) {
        return false;
    }
    char buffer[512] = {};
    DWORD readBytes = 0;
    if (!ReadFile(file, buffer, sizeof(buffer), &readBytes, nullptr)) {
        return false;
    }
    const QByteArray expected = QByteArrayLiteral("QKM-DIAGNOSTICS-V1\ngroup=") + stem.toUtf8() + '\n';
    return readBytes >= static_cast<DWORD>(expected.size())
        && QByteArray(buffer, expected.size()) == expected;
}

} // namespace

DiagnosticEventLog::DiagnosticEventLog(int capacity)
    : m_capacity(qBound(1, capacity, 1024))
{
}

void DiagnosticEventLog::record(const QString &category, const QString &event, const QString &severity,
    const QString &status, const QString &errorCode, const QJsonObject &details,
    const QString &operationId, const DiagnosticEventOwner &owner)
{
    if (!isAllowedCategory(category) || event.isEmpty()) return;
    if (static_cast<int>(m_entries.size()) >= m_capacity) {
        m_entries.pop_front();
        ++m_droppedCount;
    }
    Entry entry;
    entry.seq = m_nextSeq++;
    entry.timestampUtc = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    entry.category = category;
    entry.event = sanitizeShortText(event);
    entry.severity = normalizeSeverity(severity);
    entry.status = sanitizeShortText(status);
    entry.errorCode = sanitizeShortText(errorCode);
    entry.details = sanitizeDetails(details);
    if (!operationId.isEmpty() && !owner.isEmpty()) {
        entry.operationId = sanitizeShortText(operationId);
        entry.owner = owner;
    }
    m_entries.push_back(std::move(entry));
    ++m_totalRecorded;
}

void DiagnosticEventLog::clear()
{
    m_entries.clear();
    m_droppedCount = 0;
    m_totalRecorded = 0;
    m_nextSeq = 1;
}

DiagnosticQueryResult DiagnosticEventLog::query(const QString &instanceId, const QString &pairId,
    quint64 permissionEpoch, const QJsonObject &arguments) const
{
    DiagnosticQueryResult out;
    const auto fail = [&](const QString &code, const QString &message) {
        out.errorCode = code;
        out.message = message;
        return out;
    };
    static const QSet<QString> allowed{
        QStringLiteral("entity"), QStringLiteral("since_seq"), QStringLiteral("limit"), QStringLiteral("category")
    };
    for (auto it = arguments.constBegin(); it != arguments.constEnd(); ++it) {
        if (!allowed.contains(it.key()))
            return fail(QStringLiteral("invalid_arguments"), QStringLiteral("Unknown diagnostic_events query argument."));
    }
    if (arguments.value(QStringLiteral("entity")).toString() != QLatin1String("diagnostic_events"))
        return fail(QStringLiteral("invalid_arguments"), QStringLiteral("Unsupported diagnostic_events entity."));

    qint64 sinceSeq = 0;
    if (arguments.contains(QStringLiteral("since_seq"))) {
        if (!parseNonNegativeInt(arguments.value(QStringLiteral("since_seq")), MaxSafeJsonInteger, sinceSeq))
            return fail(QStringLiteral("invalid_arguments"), QStringLiteral("since_seq must be a non-negative integer."));
    }
    qint64 limit = DefaultLimit;
    if (arguments.contains(QStringLiteral("limit"))) {
        if (!parseNonNegativeInt(arguments.value(QStringLiteral("limit")), MaxLimit, limit) || limit < 1)
            return fail(QStringLiteral("invalid_arguments"), QStringLiteral("limit must be an integer between 1 and 100."));
    }
    QString categoryFilter;
    if (arguments.contains(QStringLiteral("category"))) {
        const QJsonValue catVal = arguments.value(QStringLiteral("category"));
        if (!catVal.isString() || !isAllowedCategory(catVal.toString()))
            return fail(QStringLiteral("invalid_arguments"), QStringLiteral("Invalid diagnostic_events category."));
        categoryFilter = catVal.toString();
    }

    const quint64 oldest = oldestSeq();
    const quint64 latest = latestSeq();
    const bool truncatedByCapacity = sinceSeq > 0 && oldest > 0 && static_cast<quint64>(sinceSeq) + 1 < oldest;

    QJsonArray items;
    bool hasMore = false;
    quint64 nextSinceSeq = static_cast<quint64>(sinceSeq);
    qsizetype budgetBytes = 2048;

    for (const auto &entry : m_entries) {
        if (entry.seq <= static_cast<quint64>(sinceSeq)) continue;
        if (!categoryFilter.isEmpty() && entry.category != categoryFilter) continue;
        if (items.size() >= static_cast<int>(limit)) {
            hasMore = true;
            break;
        }
        QJsonObject item{
            {QStringLiteral("seq"), double(entry.seq)},
            {QStringLiteral("timestamp_utc"), entry.timestampUtc},
            {QStringLiteral("category"), entry.category},
            {QStringLiteral("event"), entry.event},
            {QStringLiteral("severity"), entry.severity},
        };
        if (!entry.status.isEmpty()) item.insert(QStringLiteral("status"), entry.status);
        if (!entry.errorCode.isEmpty()) item.insert(QStringLiteral("error_code"), entry.errorCode);
        if (!entry.details.isEmpty()) item.insert(QStringLiteral("details"), entry.details);
        if (!entry.operationId.isEmpty() && entry.owner.matches(instanceId, pairId, permissionEpoch)) {
            item.insert(QStringLiteral("operation_id"), entry.operationId);
        }
        const qsizetype itemBytes = QJsonDocument(item).toJson(QJsonDocument::Compact).size() + 2;
        if (budgetBytes + itemBytes > MaxFramePayload - 256) {
            hasMore = true;
            break;
        }
        budgetBytes += itemBytes;
        items.append(item);
        nextSinceSeq = entry.seq;
    }

    out.page = {
        {QStringLiteral("schema_version"), 1},
        {QStringLiteral("entity"), QStringLiteral("diagnostic_events")},
        {QStringLiteral("instance"), instanceId},
        {QStringLiteral("capacity"), m_capacity},
        {QStringLiteral("total_recorded"), double(m_totalRecorded)},
        {QStringLiteral("dropped_count"), double(m_droppedCount)},
        {QStringLiteral("oldest_seq"), double(oldest)},
        {QStringLiteral("latest_seq"), double(latest)},
        {QStringLiteral("truncated_by_capacity"), truncatedByCapacity},
        {QStringLiteral("has_more"), hasMore},
        {QStringLiteral("next_since_seq"), double(nextSinceSeq)},
        {QStringLiteral("sampled_at_utc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("items"), items},
    };
    return out;
}

DiagnosticArtifactScanResult scanDiagnosticArtifacts(const QString &appDirectory, int limit)
{
    DiagnosticArtifactScanResult result;
    const int clampedLimit = qBound(1, limit, DiagnosticArtifactScanResult::MaxLimit);
    std::wstring appNative;
    if (!normalizeDirectoryPath(appDirectory, appNative)) return result;

    HANDLE rawAppHandle = INVALID_HANDLE_VALUE;
    std::wstring appFinal;
    DWORD appVolumeSerial = 0;
    result.appDirAccessible = lockVerifiedDirectory(appNative, rawAppHandle, appFinal, appVolumeSerial);
    if (!result.appDirAccessible) return result;
    QkmDiagnostics::FileHandle appGuard(rawAppHandle);

    const std::wstring logNative = QkmDiagnostics::childPath(appNative, L"log");
    HANDLE rawLogHandle = INVALID_HANDLE_VALUE;
    std::wstring logFinal;
    DWORD logVolumeSerial = 0;
    const DWORD logAttrs = QkmDiagnostics::supportedPath(logNative)
        ? GetFileAttributesW(logNative.c_str()) : INVALID_FILE_ATTRIBUTES;
    if (logAttrs != INVALID_FILE_ATTRIBUTES) {
        result.logDirPresent = true;
        if (lockVerifiedDirectory(logNative, rawLogHandle, logFinal, logVolumeSerial)) {
            const std::wstring expectedLogFinal = QkmDiagnostics::childPath(appFinal, L"log");
            if (logVolumeSerial == appVolumeSerial
                && _wcsicmp(logFinal.c_str(), expectedLogFinal.c_str()) == 0) {
                result.logDirAccessible = true;
            } else {
                CloseHandle(rawLogHandle);
                rawLogHandle = INVALID_HANDLE_VALUE;
            }
        }
    }
    QkmDiagnostics::FileHandle logGuard(rawLogHandle);

    struct GroupEntry {
        QString stem;
        QString kind;
        QString location;
        QString metadataFileName;
        std::wstring folderNative;
        std::wstring folderFinal;
        DWORD folderVolumeSerial = 0;
        bool hasDmp = false;
        bool hasTxt = false;
        bool hasPartial = false;
        bool metadataHeaderValid = false;
        quint64 sizeBytes = 0;
        FILETIME latestWrite = {};
    };
    std::vector<GroupEntry> allGroups;

    static const QRegularExpression nameRegex(
        QStringLiteral("^(QKM_Diag_v1_[0-9]{8}_[0-9]{6}_[0-9]{3}_[0-9]+_[0-9A-F]{16}_[0-9]+_(Crash|Hang))\\.(partial|dmp|txt)$"));

    const auto scanFolder = [&](HANDLE folderHandle, const std::wstring &folderNative,
        const std::wstring &folderFinal, DWORD folderVol, const QString &locationLabel) {
        std::wstring checkFinal;
        if (!queryNormalizedFinalPath(folderHandle, checkFinal)
            || _wcsicmp(checkFinal.c_str(), folderFinal.c_str()) != 0) {
            return;
        }
        const std::wstring pattern = QkmDiagnostics::childPath(folderNative, L"QKM_Diag_v1_*");
        if (!QkmDiagnostics::supportedPath(pattern)) return;
        WIN32_FIND_DATAW found = {};
        HANDLE search = FindFirstFileW(pattern.c_str(), &found);
        if (search == INVALID_HANDLE_VALUE) return;
        struct FindGuard { HANDLE handle; ~FindGuard() { FindClose(handle); } } findGuard{search};
        if (!queryNormalizedFinalPath(folderHandle, checkFinal)
            || _wcsicmp(checkFinal.c_str(), folderFinal.c_str()) != 0) {
            return;
        }
        std::map<QString, GroupEntry> inFolder;
        int scanned = 0;
        do {
            if (scanned >= DiagnosticArtifactScanResult::MaxScannedEntriesPerFolder) {
                result.scanTruncated = true;
                break;
            }
            ++scanned;
            if (found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            const QString fileName = QString::fromWCharArray(found.cFileName);
            const auto match = nameRegex.match(fileName);
            if (!match.hasMatch()) continue;
            const QString stem = match.captured(1);
            const QString kind = match.captured(2).toLower();
            const QString ext = match.captured(3);
            GroupEntry &entry = inFolder[stem];
            entry.stem = stem;
            entry.kind = kind;
            entry.location = locationLabel;
            entry.folderNative = folderNative;
            entry.folderFinal = folderFinal;
            entry.folderVolumeSerial = folderVol;
            const quint64 fileSize = (static_cast<quint64>(found.nFileSizeHigh) << 32) | found.nFileSizeLow;
            entry.sizeBytes += fileSize;
            if (CompareFileTime(&found.ftLastWriteTime, &entry.latestWrite) > 0) {
                entry.latestWrite = found.ftLastWriteTime;
            }
            if (ext == QLatin1String("dmp")) entry.hasDmp = true;
            else if (ext == QLatin1String("partial")) entry.hasPartial = true;
            else if (ext == QLatin1String("txt")) {
                entry.hasTxt = true;
                entry.metadataFileName = fileName;
            }
        } while (FindNextFileW(search, &found));
        for (auto &kv : inFolder) allGroups.push_back(std::move(kv.second));
    };

    if (result.logDirAccessible) scanFolder(logGuard.value, logNative, logFinal, logVolumeSerial, QStringLiteral("log"));
    scanFolder(appGuard.value, appNative, appFinal, appVolumeSerial, QStringLiteral("app_dir"));

    std::sort(allGroups.begin(), allGroups.end(), [](const GroupEntry &a, const GroupEntry &b) {
        if (a.stem != b.stem) return a.stem > b.stem;
        return a.location > b.location;
    });

    int metadataReads = 0;
    for (auto &entry : allGroups) {
        if (result.items.size() >= clampedLimit) break;
        if (entry.hasTxt && !entry.metadataFileName.isEmpty()) {
            if (metadataReads < DiagnosticArtifactScanResult::MaxMetadataReads) {
                ++metadataReads;
                entry.metadataHeaderValid = verifyDiagnosticMetadataHeader(
                    entry.folderNative, entry.folderFinal, entry.folderVolumeSerial,
                    entry.metadataFileName, entry.stem);
            } else {
                result.scanTruncated = true;
            }
        }
        const bool complete = entry.hasDmp && !entry.hasPartial && entry.metadataHeaderValid;
        result.items.append(QJsonObject{
            {QStringLiteral("stem"), entry.stem},
            {QStringLiteral("kind"), entry.kind},
            {QStringLiteral("location"), entry.location},
            {QStringLiteral("has_dmp"), entry.hasDmp},
            {QStringLiteral("has_txt"), entry.hasTxt},
            {QStringLiteral("has_partial"), entry.hasPartial},
            {QStringLiteral("metadata_header_valid"), entry.metadataHeaderValid},
            {QStringLiteral("complete"), complete},
            {QStringLiteral("size_bytes"), double(entry.sizeBytes)},
            {QStringLiteral("modified_utc"), fileTimeToIsoUtc(entry.latestWrite)},
        });
    }

    return result;
}

bool validateDiagnosticsSnapshotArguments(const QJsonObject &arguments, int &limitOut, QString &errorCodeOut, QString &messageOut)
{
    limitOut = DiagnosticArtifactScanResult::DefaultLimit;
    errorCodeOut.clear();
    messageOut.clear();
    static const QSet<QString> allowed{QStringLiteral("entity"), QStringLiteral("limit")};
    for (auto it = arguments.constBegin(); it != arguments.constEnd(); ++it) {
        if (!allowed.contains(it.key())) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("Unknown diagnostics query argument.");
            return false;
        }
    }
    if (arguments.value(QStringLiteral("entity")).toString() != QLatin1String("diagnostics")) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("Unsupported diagnostics entity.");
        return false;
    }
    if (arguments.contains(QStringLiteral("limit"))) {
        qint64 parsed = 0;
        if (!parseNonNegativeInt(arguments.value(QStringLiteral("limit")), DiagnosticArtifactScanResult::MaxLimit, parsed) || parsed < 1) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("limit must be an integer between 1 and 20.");
            return false;
        }
        limitOut = static_cast<int>(parsed);
    }
    return true;
}

bool validateIbInputProbeArguments(const QJsonObject &arguments, IbInputProbeArguments &parsedOut,
    QString &errorCodeOut, QString &messageOut)
{
    parsedOut = IbInputProbeArguments{};
    errorCodeOut.clear();
    messageOut.clear();
    static const QSet<QString> allowed{
        QStringLiteral("mode"), QStringLiteral("backend"),
        QStringLiteral("confirm_probe_send"), QStringLiteral("payload")
    };
    for (auto it = arguments.constBegin(); it != arguments.constEnd(); ++it) {
        if (!allowed.contains(it.key())) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("Unknown qkm_probe_ibinput argument.");
            return false;
        }
    }
    if (arguments.contains(QStringLiteral("mode"))) {
        const QJsonValue v = arguments.value(QStringLiteral("mode"));
        if (!v.isString()) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("mode must be connection_check or probe_send.");
            return false;
        }
        parsedOut.mode = v.toString();
    }
    if (parsedOut.mode != QLatin1String("connection_check") && parsedOut.mode != QLatin1String("probe_send")) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("mode must be connection_check or probe_send.");
        return false;
    }
    if (arguments.contains(QStringLiteral("backend"))) {
        const QJsonValue v = arguments.value(QStringLiteral("backend"));
        if (!v.isString()) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("backend must be preferred, logitech_ghub, logitech_legacy, or razer.");
            return false;
        }
        const QString b = v.toString();
        if (b != QLatin1String("preferred") && b != QLatin1String("logitech_ghub")
            && b != QLatin1String("logitech_legacy") && b != QLatin1String("razer")) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("backend must be preferred, logitech_ghub, logitech_legacy, or razer.");
            return false;
        }
        parsedOut.backend = b;
    }
    if (parsedOut.mode == QLatin1String("connection_check")) {
        if (arguments.contains(QStringLiteral("confirm_probe_send")) || arguments.contains(QStringLiteral("payload"))) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("confirm_probe_send and payload are only valid for mode=probe_send.");
            return false;
        }
        return true;
    }
    // mode == "probe_send"
    if (!arguments.contains(QStringLiteral("payload")) || !arguments.value(QStringLiteral("payload")).isString()
        || arguments.value(QStringLiteral("payload")).toString() != QLatin1String("mouse_move_zero")) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("mode=probe_send requires payload=\"mouse_move_zero\".");
        return false;
    }
    parsedOut.payload = QStringLiteral("mouse_move_zero");
    if (!arguments.contains(QStringLiteral("confirm_probe_send")) || !arguments.value(QStringLiteral("confirm_probe_send")).isBool()) {
        errorCodeOut = QStringLiteral("confirmation_required");
        messageOut = QStringLiteral("mode=probe_send requires explicit confirm_probe_send=true.");
        return false;
    }
    parsedOut.confirmProbeSend = arguments.value(QStringLiteral("confirm_probe_send")).toBool();
    if (!parsedOut.confirmProbeSend) {
        errorCodeOut = QStringLiteral("confirmation_required");
        messageOut = QStringLiteral("mode=probe_send requires explicit confirm_probe_send=true.");
        return false;
    }
    return true;
}

QJsonObject diagnosticEventsCapability()
{
    return {
        {QStringLiteral("id"), QStringLiteral("diagnostics.events.read")},
        {QStringLiteral("method"), QStringLiteral("qkm_query")},
        {QStringLiteral("required_scopes"), int(Read)},
        {QStringLiteral("read_only"), true},
        {QStringLiteral("capacity"), DiagnosticEventLog::DefaultCapacity},
        {QStringLiteral("arguments_schema"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false},
            {QStringLiteral("required"), QJsonArray{QStringLiteral("entity")}},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("entity"), QJsonObject{{QStringLiteral("const"), QStringLiteral("diagnostic_events")}}},
                {QStringLiteral("since_seq"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                    {QStringLiteral("minimum"), 0}, {QStringLiteral("maximum"), double(MaxSafeJsonInteger)}}},
                {QStringLiteral("limit"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                    {QStringLiteral("minimum"), 1}, {QStringLiteral("maximum"), DiagnosticEventLog::MaxLimit}}},
                {QStringLiteral("category"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), QJsonArray{QStringLiteral("mapping_run"), QStringLiteral("mapping_change"),
                        QStringLiteral("diagnostics"), QStringLiteral("ibinput"), QStringLiteral("mcp_session")}}}}}}}},
        {QStringLiteral("limitations"), QJsonArray{
            QStringLiteral("bounded_in_memory_ring_buffer"),
            QStringLiteral("discrete_control_events_only_no_hot_path_input_tracing"),
            QStringLiteral("operation_id_scoped_to_instance_pair_and_permission_epoch"),
            QStringLiteral("allowlisted_sanitized_fields_only")}}
    };
}

QJsonObject diagnosticsSnapshotCapability()
{
    return {
        {QStringLiteral("id"), QStringLiteral("diagnostics.external.read")},
        {QStringLiteral("method"), QStringLiteral("qkm_query")},
        {QStringLiteral("required_scopes"), int(Read)},
        {QStringLiteral("read_only"), true},
        {QStringLiteral("max_artifacts"), DiagnosticArtifactScanResult::MaxLimit},
        {QStringLiteral("arguments_schema"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false},
            {QStringLiteral("required"), QJsonArray{QStringLiteral("entity")}},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("entity"), QJsonObject{{QStringLiteral("const"), QStringLiteral("diagnostics")}}},
                {QStringLiteral("limit"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                    {QStringLiteral("minimum"), 1}, {QStringLiteral("maximum"), DiagnosticArtifactScanResult::MaxLimit}}}}}}},
        {QStringLiteral("limitations"), QJsonArray{
            QStringLiteral("read_only_bounded_artifact_scan"),
            QStringLiteral("reparse_points_excluded"),
            QStringLiteral("external_crash_reporter_persists_independently_when_gui_unresponsive"),
            QStringLiteral("ibinput_driver_observation_is_passive_only")}}
    };
}

QJsonObject ibInputProbeCapability()
{
    return {
        {QStringLiteral("id"), QStringLiteral("ibinput.probe")},
        {QStringLiteral("method"), QStringLiteral("qkm_probe_ibinput")},
        {QStringLiteral("required_scopes"), int(Read | RunMapping)},
        {QStringLiteral("read_only"), false},
        {QStringLiteral("arguments_schema"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("mode"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), QJsonArray{QStringLiteral("connection_check"), QStringLiteral("probe_send")}}}},
                {QStringLiteral("backend"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), QJsonArray{QStringLiteral("preferred"), QStringLiteral("logitech_ghub"),
                        QStringLiteral("logitech_legacy"), QStringLiteral("razer")}}}},
                {QStringLiteral("confirm_probe_send"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
                {QStringLiteral("payload"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), QJsonArray{QStringLiteral("mouse_move_zero")}}}}}}}},
        {QStringLiteral("limitations"), QJsonArray{
            QStringLiteral("standard_instance_idle_only"),
            QStringLiteral("shares_exclusive_admission_with_gui_check_and_mapping_start"),
            QStringLiteral("probe_send_requires_explicit_confirm_and_relative_move_capability"),
            QStringLiteral("no_sendinput_fallback_and_always_disconnects"),
            QStringLiteral("accepted_call_does_not_prove_target_reception")}}
    };
}

} // namespace QkmAutomation
