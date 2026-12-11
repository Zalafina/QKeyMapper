#include "qkm_diagnostic_events.h"
#include "../diagnostics/crash_files.h"

#include <QDir>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <functional>
#include <map>
#include <utility>
#include <vector>
#include <windows.h>
#include <winternl.h>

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
        QStringLiteral("display_generation"),
        QStringLiteral("failure_stage"),
        QStringLiteral("fallback"),
        QStringLiteral("file_name"),
        QStringLiteral("foreground_verified"),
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
        QStringLiteral("target_role"),
        QStringLiteral("timed_out"),
        QStringLiteral("win32_error"),
        QStringLiteral("window_minimized"),
        QStringLiteral("window_visible"),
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

constexpr ULONG NtFileOpenReparsePoint = 0x00200000UL;
constexpr ULONG NtFileFullDirectoryInformation = 2UL;
constexpr ULONG NtFileIdBothDirectoryInformation = 37UL;
constexpr NTSTATUS NtStatusPending = static_cast<NTSTATUS>(0x00000103L);
constexpr NTSTATUS NtStatusNoMoreFiles = static_cast<NTSTATUS>(0x80000006L);
constexpr NTSTATUS NtStatusNoSuchFile = static_cast<NTSTATUS>(0xC000000FL);
constexpr NTSTATUS NtStatusInvalidInfoClass = static_cast<NTSTATUS>(0xC0000003L);
constexpr NTSTATUS NtStatusInvalidParameter = static_cast<NTSTATUS>(0xC000000DL);
constexpr NTSTATUS NtStatusObjectNameNotFound = static_cast<NTSTATUS>(0xC0000034L);
constexpr NTSTATUS NtStatusObjectPathNotFound = static_cast<NTSTATUS>(0xC000003AL);
constexpr NTSTATUS NtStatusNotSupported = static_cast<NTSTATUS>(0xC00000BBL);

static_assert(offsetof(FILE_ID_BOTH_DIR_INFO, FileName) == 104, "Unexpected FILE_ID_BOTH_DIR_INFO layout");
static_assert(offsetof(FILE_FULL_DIR_INFO, FileName) == 68, "Unexpected FILE_FULL_DIR_INFO layout");

using NtCreateFileFn = NTSTATUS(NTAPI *)(
    PHANDLE FileHandle, ACCESS_MASK DesiredAccess, POBJECT_ATTRIBUTES ObjectAttributes,
    PIO_STATUS_BLOCK IoStatusBlock, PLARGE_INTEGER AllocationSize, ULONG FileAttributes,
    ULONG ShareAccess, ULONG CreateDisposition, ULONG CreateOptions,
    PVOID EaBuffer, ULONG EaLength);

using NtQueryDirectoryFileFn = NTSTATUS(NTAPI *)(
    HANDLE FileHandle, HANDLE Event, PVOID ApcRoutine, PVOID ApcContext,
    PIO_STATUS_BLOCK IoStatusBlock, PVOID FileInformation, ULONG Length,
    ULONG FileInformationClass, BOOLEAN ReturnSingleEntry,
    PUNICODE_STRING FileName, BOOLEAN RestartScan);

struct NtFsApi {
    NtCreateFileFn createFile = nullptr;
    NtQueryDirectoryFileFn queryDirectoryFile = nullptr;
    bool ready() const { return createFile != nullptr && queryDirectoryFile != nullptr; }
};

const NtFsApi &ntFsApi()
{
    static const NtFsApi api = [] {
        NtFsApi resolved;
        if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll")) {
            resolved.createFile = reinterpret_cast<NtCreateFileFn>(GetProcAddress(ntdll, "NtCreateFile"));
            resolved.queryDirectoryFile = reinterpret_cast<NtQueryDirectoryFileFn>(GetProcAddress(ntdll, "NtQueryDirectoryFile"));
        }
        return resolved;
    }();
    return api;
}

bool initUnicodeString(const std::wstring &text, UNICODE_STRING &out)
{
    const size_t bytes = text.size() * sizeof(WCHAR);
    if (text.empty() || bytes > 0xFFFEu) return false;
    out.Length = static_cast<USHORT>(bytes);
    out.MaximumLength = static_cast<USHORT>(bytes + sizeof(WCHAR));
    out.Buffer = const_cast<PWSTR>(text.c_str());
    return true;
}

bool isSinglePathComponent(const std::wstring &name)
{
    if (name.empty() || name == L"." || name == L"..") return false;
    for (WCHAR ch : name) {
        if (ch == L'\\' || ch == L'/' || ch == L'\0') return false;
    }
    return true;
}

struct VerifiedDirectory {
    HANDLE handle = INVALID_HANDLE_VALUE;
    std::wstring finalPath;
    DWORD volumeSerial = 0;
    DWORD fileIndexHigh = 0;
    DWORD fileIndexLow = 0;
    FILE_ID_INFO fileId128 = {};
    bool hasFileId128 = false;
    const VerifiedDirectory *parent = nullptr;
    bool compromised = false;
};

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

bool verifyDirectoryIdentity(const VerifiedDirectory &dir)
{
    if (dir.handle == INVALID_HANDLE_VALUE || dir.compromised) return false;
    BY_HANDLE_FILE_INFORMATION info = {};
    if (!GetFileInformationByHandle(dir.handle, &info)) return false;
    if (!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        return false;
    }
    if (info.dwVolumeSerialNumber != dir.volumeSerial
        || info.nFileIndexHigh != dir.fileIndexHigh
        || info.nFileIndexLow != dir.fileIndexLow) {
        return false;
    }
    if (dir.hasFileId128) {
        FILE_ID_INFO currentId = {};
        if (!GetFileInformationByHandleEx(dir.handle, FileIdInfo, &currentId, sizeof(currentId))
            || currentId.VolumeSerialNumber != dir.fileId128.VolumeSerialNumber
            || std::memcmp(&currentId.FileId, &dir.fileId128.FileId, sizeof(currentId.FileId)) != 0) {
            return false;
        }
    }
    std::wstring currentFinal;
    if (!queryNormalizedFinalPath(dir.handle, currentFinal)
        || _wcsicmp(currentFinal.c_str(), dir.finalPath.c_str()) != 0) {
        return false;
    }
    if (dir.parent && !verifyDirectoryIdentity(*dir.parent)) return false;
    return true;
}

bool openVerifiedRootDirectory(const std::wstring &nativePath, VerifiedDirectory &out)
{
    out = VerifiedDirectory{};
    if (!QkmDiagnostics::supportedPath(nativePath)) return false;
    // Request FILE_LIST_DIRECTORY (non-metadata data access) without FILE_SHARE_DELETE so MS-FSA
    // share-access checks actively reject concurrent DELETE/rename opens while this handle is held.
    HANDLE handle = CreateFileW(nativePath.c_str(),
        FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info = {};
    std::wstring finalPath;
    const std::wstring expected = nativePath.compare(0, 2, L"\\\\") == 0
        ? L"\\\\?\\UNC\\" + nativePath.substr(2) : L"\\\\?\\" + nativePath;
    if (!GetFileInformationByHandle(handle, &info)
        || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
        || !queryNormalizedFinalPath(handle, finalPath)
        || _wcsicmp(finalPath.c_str(), expected.c_str()) != 0) {
        CloseHandle(handle);
        return false;
    }
    out.handle = handle;
    out.finalPath = std::move(finalPath);
    out.volumeSerial = info.dwVolumeSerialNumber;
    out.fileIndexHigh = info.nFileIndexHigh;
    out.fileIndexLow = info.nFileIndexLow;
    out.hasFileId128 = GetFileInformationByHandleEx(handle, FileIdInfo, &out.fileId128, sizeof(out.fileId128)) != FALSE;
    return true;
}

bool openVerifiedChildDirectory(const VerifiedDirectory &parent, const std::wstring &childName,
    VerifiedDirectory &out, bool &presentOut)
{
    out = VerifiedDirectory{};
    presentOut = false;
    const auto &nt = ntFsApi();
    if (!nt.ready() || !isSinglePathComponent(childName) || !verifyDirectoryIdentity(parent)) return false;
    UNICODE_STRING nameUs = {};
    if (!initUnicodeString(childName, nameUs)) return false;
    OBJECT_ATTRIBUTES oa = {};
    InitializeObjectAttributes(&oa, &nameUs, OBJ_CASE_INSENSITIVE, parent.handle, nullptr);
    IO_STATUS_BLOCK iosb = {};
    HANDLE handle = INVALID_HANDLE_VALUE;
    const NTSTATUS status = nt.createFile(
        &handle,
        FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        &oa,
        &iosb,
        nullptr,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        FILE_OPEN,
        FILE_DIRECTORY_FILE | NtFileOpenReparsePoint | FILE_SYNCHRONOUS_IO_NONALERT,
        nullptr,
        0);
    if (!NT_SUCCESS(status)) {
        if (status != NtStatusObjectNameNotFound && status != NtStatusObjectPathNotFound) {
            presentOut = true;
        }
        return false;
    }
    presentOut = true;
    BY_HANDLE_FILE_INFORMATION info = {};
    std::wstring finalPath;
    const std::wstring expectedFinal = QkmDiagnostics::childPath(parent.finalPath, childName);
    if (!GetFileInformationByHandle(handle, &info)
        || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
        || info.dwVolumeSerialNumber != parent.volumeSerial
        || (info.nFileIndexHigh == parent.fileIndexHigh && info.nFileIndexLow == parent.fileIndexLow)
        || !queryNormalizedFinalPath(handle, finalPath)
        || _wcsicmp(finalPath.c_str(), expectedFinal.c_str()) != 0
        || !verifyDirectoryIdentity(parent)) {
        CloseHandle(handle);
        return false;
    }
    out.handle = handle;
    out.finalPath = std::move(finalPath);
    out.volumeSerial = info.dwVolumeSerialNumber;
    out.fileIndexHigh = info.nFileIndexHigh;
    out.fileIndexLow = info.nFileIndexLow;
    out.hasFileId128 = GetFileInformationByHandleEx(handle, FileIdInfo, &out.fileId128, sizeof(out.fileId128)) != FALSE;
    out.parent = &parent;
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

bool verifyDiagnosticMetadataHeader(const VerifiedDirectory &folder, const QString &fileName,
    const QString &stem, quint64 expectedFileId, bool &folderInvalidOut)
{
    folderInvalidOut = false;
    const auto &nt = ntFsApi();
    if (!nt.ready()) return false;
    const std::wstring wFileName = fileName.toStdWString();
    if (!isSinglePathComponent(wFileName)) return false;
    if (!verifyDirectoryIdentity(folder)) {
        folderInvalidOut = true;
        return false;
    }
    UNICODE_STRING nameUs = {};
    if (!initUnicodeString(wFileName, nameUs)) return false;
    OBJECT_ATTRIBUTES oa = {};
    InitializeObjectAttributes(&oa, &nameUs, OBJ_CASE_INSENSITIVE, folder.handle, nullptr);
    IO_STATUS_BLOCK iosb = {};
    HANDLE file = INVALID_HANDLE_VALUE;
    const NTSTATUS status = nt.createFile(
        &file,
        FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        &oa,
        &iosb,
        nullptr,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | NtFileOpenReparsePoint | FILE_SYNCHRONOUS_IO_NONALERT,
        nullptr,
        0);
    if (!NT_SUCCESS(status)) {
        if (!verifyDirectoryIdentity(folder)) folderInvalidOut = true;
        return false;
    }
    QkmDiagnostics::FileHandle guard(file);
    BY_HANDLE_FILE_INFORMATION info = {};
    if (!GetFileInformationByHandle(file, &info)
        || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        || info.dwVolumeSerialNumber != folder.volumeSerial) {
        if (!verifyDirectoryIdentity(folder)) folderInvalidOut = true;
        return false;
    }
    if (expectedFileId != 0) {
        const quint64 actualFileId = (static_cast<quint64>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
        if (actualFileId != expectedFileId) return false;
    }
    std::wstring actualFinal;
    const std::wstring expectedFinal = QkmDiagnostics::childPath(folder.finalPath, wFileName);
    if (!queryNormalizedFinalPath(file, actualFinal)
        || _wcsicmp(actualFinal.c_str(), expectedFinal.c_str()) != 0) {
        if (!verifyDirectoryIdentity(folder)) folderInvalidOut = true;
        return false;
    }
    char buffer[512] = {};
    DWORD readBytes = 0;
    if (!ReadFile(file, buffer, sizeof(buffer), &readBytes, nullptr)) {
        if (!verifyDirectoryIdentity(folder)) folderInvalidOut = true;
        return false;
    }
    if (!verifyDirectoryIdentity(folder)) {
        folderInvalidOut = true;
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

namespace {

DiagnosticArtifactScanResult scanDiagnosticArtifactsImpl(const QString &appDirectory, int limit,
    const std::function<void(const QString &, const QString &)> *stageHook)
{
    DiagnosticArtifactScanResult result;
    const auto &nt = ntFsApi();
    if (!nt.ready()) return result;

    const auto notifyStage = [&](const QString &stage, const QString &location) {
        if (stageHook && *stageHook) (*stageHook)(stage, location);
    };

    const int clampedLimit = qBound(1, limit, DiagnosticArtifactScanResult::MaxLimit);
    std::wstring appNative;
    if (!normalizeDirectoryPath(appDirectory, appNative)) return result;

    VerifiedDirectory appDir;
    result.appDirAccessible = openVerifiedRootDirectory(appNative, appDir);
    if (!result.appDirAccessible) return result;
    QkmDiagnostics::FileHandle appGuard(appDir.handle);

    VerifiedDirectory logDir;
    result.logDirAccessible = openVerifiedChildDirectory(appDir, L"log", logDir, result.logDirPresent);
    QkmDiagnostics::FileHandle logGuard(logDir.handle);

    struct GroupEntry {
        QString stem;
        QString kind;
        QString location;
        QString metadataFileName;
        quint64 metadataFileId = 0;
        VerifiedDirectory *folder = nullptr;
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

    const auto scanFolder = [&](VerifiedDirectory &folder, const QString &locationLabel) {
        notifyStage(QStringLiteral("before_enumerate"), locationLabel);
        if (!verifyDirectoryIdentity(folder)) {
            folder.compromised = true;
            return;
        }
        std::map<QString, GroupEntry> inFolder;
        int scanned = 0;
        bool useFileIdClass = true;
        bool firstCall = true;
        const std::wstring patternText = L"QKM_Diag_v1_*";
        UNICODE_STRING patternUs = {};
        if (!initUnicodeString(patternText, patternUs)) return;
        alignas(8) unsigned char buffer[16384] = {};

        while (true) {
            IO_STATUS_BLOCK iosb = {};
            const ULONG infoClass = useFileIdClass ? NtFileIdBothDirectoryInformation : NtFileFullDirectoryInformation;
            NTSTATUS status = nt.queryDirectoryFile(
                folder.handle,
                nullptr,
                nullptr,
                nullptr,
                &iosb,
                buffer,
                static_cast<ULONG>(sizeof(buffer)),
                infoClass,
                FALSE,
                firstCall ? &patternUs : nullptr,
                firstCall ? TRUE : FALSE);
            if (status == NtStatusPending) {
                WaitForSingleObject(folder.handle, INFINITE);
                status = iosb.Status;
            }
            if (firstCall && useFileIdClass
                && (status == NtStatusInvalidInfoClass || status == NtStatusNotSupported || status == NtStatusInvalidParameter)) {
                useFileIdClass = false;
                continue;
            }
            firstCall = false;
            if (status == NtStatusNoMoreFiles || status == NtStatusNoSuchFile) break;
            if (!NT_SUCCESS(status)) {
                if (!verifyDirectoryIdentity(folder)) folder.compromised = true;
                return;
            }
            if (!verifyDirectoryIdentity(folder)) {
                folder.compromised = true;
                return;
            }

            const size_t validBytes = iosb.Information <= sizeof(buffer) ? static_cast<size_t>(iosb.Information) : sizeof(buffer);
            size_t offset = 0;
            bool hitCap = false;
            while (offset < validBytes) {
                if (scanned >= DiagnosticArtifactScanResult::MaxScannedEntriesPerFolder) {
                    result.scanTruncated = true;
                    hitCap = true;
                    break;
                }
                DWORD nextOffset = 0;
                DWORD attrs = 0;
                DWORD nameBytes = 0;
                const WCHAR *namePtr = nullptr;
                quint64 fileSize = 0;
                LARGE_INTEGER lastWrite = {};
                quint64 fileId = 0;

                if (useFileIdClass) {
                    if (offset + offsetof(FILE_ID_BOTH_DIR_INFO, FileName) > validBytes) break;
                    const auto *info = reinterpret_cast<const FILE_ID_BOTH_DIR_INFO *>(buffer + offset);
                    nextOffset = info->NextEntryOffset;
                    attrs = info->FileAttributes;
                    nameBytes = info->FileNameLength;
                    if (nameBytes % sizeof(WCHAR) != 0
                        || offset + offsetof(FILE_ID_BOTH_DIR_INFO, FileName) + nameBytes > validBytes) {
                        break;
                    }
                    namePtr = info->FileName;
                    fileSize = info->EndOfFile.QuadPart > 0 ? static_cast<quint64>(info->EndOfFile.QuadPart) : 0ULL;
                    lastWrite = info->LastWriteTime;
                    fileId = static_cast<quint64>(info->FileId.QuadPart);
                } else {
                    if (offset + offsetof(FILE_FULL_DIR_INFO, FileName) > validBytes) break;
                    const auto *info = reinterpret_cast<const FILE_FULL_DIR_INFO *>(buffer + offset);
                    nextOffset = info->NextEntryOffset;
                    attrs = info->FileAttributes;
                    nameBytes = info->FileNameLength;
                    if (nameBytes % sizeof(WCHAR) != 0
                        || offset + offsetof(FILE_FULL_DIR_INFO, FileName) + nameBytes > validBytes) {
                        break;
                    }
                    namePtr = info->FileName;
                    fileSize = info->EndOfFile.QuadPart > 0 ? static_cast<quint64>(info->EndOfFile.QuadPart) : 0ULL;
                    lastWrite = info->LastWriteTime;
                }

                ++scanned;
                if (!(attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
                    const QString fileName = QString::fromWCharArray(namePtr, static_cast<int>(nameBytes / sizeof(WCHAR)));
                    const auto match = nameRegex.match(fileName);
                    if (match.hasMatch()) {
                        const QString stem = match.captured(1);
                        const QString kind = match.captured(2).toLower();
                        const QString ext = match.captured(3);
                        GroupEntry &entry = inFolder[stem];
                        entry.stem = stem;
                        entry.kind = kind;
                        entry.location = locationLabel;
                        entry.folder = &folder;
                        entry.sizeBytes += fileSize;
                        FILETIME writeFt = {};
                        writeFt.dwLowDateTime = lastWrite.LowPart;
                        writeFt.dwHighDateTime = static_cast<DWORD>(lastWrite.HighPart);
                        if (CompareFileTime(&writeFt, &entry.latestWrite) > 0) {
                            entry.latestWrite = writeFt;
                        }
                        if (ext == QLatin1String("dmp")) entry.hasDmp = true;
                        else if (ext == QLatin1String("partial")) entry.hasPartial = true;
                        else if (ext == QLatin1String("txt")) {
                            entry.hasTxt = true;
                            entry.metadataFileName = fileName;
                            entry.metadataFileId = fileId;
                        }
                    }
                }

                if (nextOffset == 0 || offset + nextOffset > validBytes || nextOffset < sizeof(DWORD)) break;
                offset += nextOffset;
            }
            if (hitCap) break;
        }

        notifyStage(QStringLiteral("after_enumerate"), locationLabel);
        if (!verifyDirectoryIdentity(folder)) {
            folder.compromised = true;
            return;
        }
        for (auto &kv : inFolder) allGroups.push_back(std::move(kv.second));
    };

    if (result.logDirAccessible) {
        scanFolder(logDir, QStringLiteral("log"));
        if (logDir.compromised) result.logDirAccessible = false;
    }
    if (!appDir.compromised) {
        scanFolder(appDir, QStringLiteral("app_dir"));
        if (appDir.compromised) {
            result.appDirAccessible = false;
            result.logDirAccessible = false;
            return result;
        }
    }

    std::sort(allGroups.begin(), allGroups.end(), [](const GroupEntry &a, const GroupEntry &b) {
        if (a.stem != b.stem) return a.stem > b.stem;
        return a.location > b.location;
    });

    int metadataReads = 0;
    for (auto &entry : allGroups) {
        if (result.items.size() >= clampedLimit) break;
        if (!entry.folder || entry.folder->compromised) continue;
        if (entry.hasTxt && !entry.metadataFileName.isEmpty()) {
            notifyStage(QStringLiteral("before_metadata_read"), entry.location);
            if (metadataReads < DiagnosticArtifactScanResult::MaxMetadataReads) {
                ++metadataReads;
                bool folderInvalid = false;
                entry.metadataHeaderValid = verifyDiagnosticMetadataHeader(
                    *entry.folder, entry.metadataFileName, entry.stem, entry.metadataFileId, folderInvalid);
                if (folderInvalid) {
                    entry.folder->compromised = true;
                    continue;
                }
            } else {
                result.scanTruncated = true;
            }
        }
        if (!verifyDirectoryIdentity(*entry.folder)) {
            entry.folder->compromised = true;
            continue;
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

    notifyStage(QStringLiteral("before_finalize"), QStringLiteral("all"));
    if (!verifyDirectoryIdentity(appDir)) {
        appDir.compromised = true;
        result.appDirAccessible = false;
        result.logDirAccessible = false;
        result.items = QJsonArray();
        return result;
    }
    if (result.logDirAccessible && !verifyDirectoryIdentity(logDir)) {
        logDir.compromised = true;
    }
    if (logDir.compromised) {
        result.logDirAccessible = false;
        QJsonArray filtered;
        for (const QJsonValue &val : std::as_const(result.items)) {
            if (val.toObject().value(QStringLiteral("location")).toString() != QLatin1String("log")) {
                filtered.append(val);
            }
        }
        result.items = std::move(filtered);
    }

    return result;
}

} // namespace

DiagnosticArtifactScanResult scanDiagnosticArtifacts(const QString &appDirectory, int limit)
{
    return scanDiagnosticArtifactsImpl(appDirectory, limit, nullptr);
}

#ifdef QKM_AUTOMATION_TESTING
DiagnosticArtifactScanResult scanDiagnosticArtifactsForTest(const QString &appDirectory, int limit,
    const DiagnosticScanTestHooks &hooks)
{
    return scanDiagnosticArtifactsImpl(appDirectory, limit, hooks.onStage ? &hooks.onStage : nullptr);
}
#endif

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
