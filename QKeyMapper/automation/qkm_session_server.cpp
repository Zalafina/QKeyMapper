#include "qkm_session_server.h"
#include "qkm_demo_mode.h"
#include "qkm_private_storage.h"

#include <QUuid>
#include <QDir>
#include <QTimer>
#include <QJsonArray>
#include <QScopeGuard>
#include <limits>
#include <utility>

namespace QkmAutomation {
namespace {

quint32 minimumScopes(const QString &method)
{
    if (method == QStringLiteral("qkm_open_mapping_editor") || method == QStringLiteral("qkm_close_mapping_editor")
        || method == QStringLiteral("qkm_open_mapping_settings") || method == QStringLiteral("qkm_close_mapping_settings")
        || method == QStringLiteral("qkm_show_target_window") || method == QStringLiteral("qkm_observe_target_window")
        || method == QStringLiteral("qkm_clear_target_display"))
        return Read | ShowWindows;
    if (method == QStringLiteral("qkm_capture_window")) return Read | CaptureWindows;
    if (method == QStringLiteral("qkm_preview_changes") || method == QStringLiteral("qkm_apply_changes")
        || method == QStringLiteral("qkm_cancel_changes"))
        return Read | Configure;
    if (method == QStringLiteral("qkm_start_mapping") || method == QStringLiteral("qkm_stop_mapping")
        || method == QStringLiteral("qkm_probe_ibinput"))
        return Read | RunMapping;
    for (const char *name : {"qkm_get_capabilities", "qkm_get_state", "qkm_query", "qkm_get_help",
                            "qkm_get_operation", "qkm_wait_state", "qkm_export_macros", "qkm_export_mapping_table",
                            "qkm_export_configurations"}) {
        if (method == QLatin1String(name)) return Read;
    }
    return 0;
}

void eraseSecret(QByteArray &secret)
{
    if (!secret.isEmpty()) SecureZeroMemory(secret.data(), static_cast<SIZE_T>(secret.size()));
    secret.clear();
}

PairingInfo info(const PairCredential &pair)
{
    return {pair.pairId, pair.clientName, pair.permissionEpoch, pair.scopes};
}

PairStoreError leaseError(DWORD error)
{
    return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_BUSY
        ? PairStoreError::Busy : PairStoreError::UnsafeStorage;
}

void eraseCredentials(QList<PairCredential> &credentials)
{
    for (PairCredential &credential : credentials) eraseSecret(credential.secret);
    credentials.clear();
}

} // namespace

AutomationSessionServer::AutomationSessionServer(QString storeDirectory, QByteArray applicationBinding,
                                                 QObject *parent, QString pairDirectory)
    : QObject(parent), m_directory(QDir::cleanPath(std::move(storeDirectory))),
      m_pairDirectory(pairDirectory.isEmpty() ? m_directory : QDir::cleanPath(std::move(pairDirectory))),
      m_sharedStore(m_directory.compare(m_pairDirectory, Qt::CaseInsensitive) != 0),
      m_store(m_pairDirectory, std::move(applicationBinding))
{
    connect(&m_listener, &LocalPipeListener::handshakeReceived, this, &AutomationSessionServer::onHello);
    connect(&m_listener, &LocalPipeListener::messageReceived, this, &AutomationSessionServer::onMessage);
    connect(&m_listener, &LocalPipeListener::clientClosed, this, [this]() { clearSession(); });
    connect(&m_listener, &LocalPipeListener::failed, this, [this]() {
        disable();
        emit failed(QStringLiteral("transport_failure"));
    });
}

AutomationSessionServer::~AutomationSessionServer()
{
    blockSignals(true);
    disable();
}

bool AutomationSessionServer::enable()
{
    if (m_enabled) return true;
    if (configurationOnlyDemo() && m_demoConfiguration.isEmpty()) {
        m_discoveryError = DiscoveryError::InvalidData;
        return false;
    }
    const auto owner = queryProcessIdentity(GetCurrentProcessId());
    m_storeError = PairStoreError::InvalidContext;
    if (!owner.ok()) return false;
    if (!m_storeLease.acquire(m_directory, owner.identity.userSid, true)) {
        m_storeError = leaseError(m_storeLease.lastError());
        return false;
    }
    if (!reloadCredentials(true)) {
        eraseCredentials(m_credentials);
        m_offlinePairings.clear();
        m_storeLease.release();
        return false;
    }
    if (!m_listener.start()) {
        disable();
        return false;
    }
    if (!publishInstanceDiscovery(m_directory, m_listener.instanceId(), m_listener.pipeName(), m_discoveryError)) {
        disable();
        return false;
    }
    m_discoveryInstance = m_listener.instanceId();
    const auto own = queryProcessIdentity(GetCurrentProcessId());
    m_discoveryLease = own.ok() ? Storage::privateFile(discoveryPath(), own.identity.userSid) : INVALID_HANDLE_VALUE;
    InstanceDescriptor published;
    if (m_discoveryLease == INVALID_HANDLE_VALUE
        || !readInstanceDiscovery(m_directory, queryProcessExecutable(own.identity), published, m_discoveryError)
        || published.instanceId != m_discoveryInstance || published.processId != GetCurrentProcessId()) {
        disable();
        m_discoveryError = DiscoveryError::IdentityRejected;
        return false;
    }
    if (configurationOnlyDemo()) {
        if (!publishDemoCreationRecord(m_directory, m_discoveryInstance, m_demoConfiguration, m_demoRecord, m_discoveryError)) {
            const auto error = m_discoveryError;
            disable();
            m_discoveryError = error;
            return false;
        }
        m_demoRecordLease = Storage::privateFile(demoRecordPath(), own.identity.userSid);
        if (m_demoRecordLease == INVALID_HANDLE_VALUE) {
            disable();
            m_discoveryError = DiscoveryError::UnsafeStorage;
            return false;
        }
    }
    m_enabled = true;
    emit enabledChanged(true);
    return true;
}

void AutomationSessionServer::disable()
{
    const bool wasEnabled = m_enabled;
    m_enabled = false;
    m_listener.stop();
    clearSession();
    if (wasEnabled || !m_credentials.isEmpty()) {
        m_offlinePairings.clear();
        for (const PairCredential &credential : std::as_const(m_credentials)) m_offlinePairings.append(info(credential));
    }
    eraseCredentials(m_credentials);
    if (m_discoveryLease != INVALID_HANDLE_VALUE) {
        CloseHandle(m_discoveryLease);
        m_discoveryLease = INVALID_HANDLE_VALUE;
    }
    if (m_demoRecordLease != INVALID_HANDLE_VALUE) {
        CloseHandle(m_demoRecordLease);
        m_demoRecordLease = INVALID_HANDLE_VALUE;
    }
    const QByteArray demoRecord = std::exchange(m_demoRecord, {});
    const QString discoveryInstance = std::exchange(m_discoveryInstance, {});
    DiscoveryError demoError = DiscoveryError::None;
    const bool demoRemoved = demoRecord.isEmpty()
        || removeDemoCreationRecord(m_directory, discoveryInstance, demoRecord, demoError);
    const bool removed = discoveryInstance.isEmpty()
        || removeInstanceDiscovery(m_directory, discoveryInstance, m_discoveryError);
    m_storeLease.release();
    if (wasEnabled) emit enabledChanged(false);
    if (!demoRemoved) m_discoveryError = demoError;
    if (!removed || !demoRemoved) emit failed(QStringLiteral("discovery_cleanup_failed"));
}

bool AutomationSessionServer::setDemoConfiguration(const QString &configuration)
{
    if (!configurationOnlyDemo() || m_enabled || !m_demoConfiguration.isEmpty() || configuration.isEmpty()
        || configuration.size() > 1024 || configuration.contains(QChar::Null)) return false;
    m_demoConfiguration = configuration;
    return true;
}

QList<PairingInfo> AutomationSessionServer::pairings() const
{
    if (!m_enabled) return m_offlinePairings;
    QList<PairingInfo> result;
    for (const PairCredential &pair : m_credentials) result.append(info(pair));
    return result;
}

bool AutomationSessionServer::refreshPairings()
{
    if (m_enabled) return !m_sharedStore || reloadCredentials();
    QList<PairCredential> credentials;
    const auto erase = qScopeGuard([&]() { eraseCredentials(credentials); });
    m_offlinePairings.clear();
    if (!readCredentials(credentials, m_storeError)) return false;
    for (const PairCredential &credential : std::as_const(credentials)) m_offlinePairings.append(info(credential));
    return true;
}

bool AutomationSessionServer::readCredentials(QList<PairCredential> &credentials, PairStoreError &error, bool create) const
{
    Storage::DirectoryLease lease;
    if (m_sharedStore) {
        if (!create) {
            const QString native = QDir::toNativeSeparators(m_pairDirectory);
            const DWORD attributes = GetFileAttributesW(reinterpret_cast<LPCWSTR>(native.utf16()));
            if (attributes == INVALID_FILE_ATTRIBUTES
                && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND))
                return m_store.load(credentials, error);
        }
        const auto own = queryProcessIdentity(GetCurrentProcessId());
        error = PairStoreError::InvalidContext;
        if (!own.ok()) return false;
        if (!lease.acquire(m_pairDirectory, own.identity.userSid, create)) {
            error = leaseError(lease.lastError());
            return false;
        }
    }
    return m_store.load(credentials, error);
}

bool AutomationSessionServer::reloadCredentials(bool create)
{
    QList<PairCredential> credentials;
    const auto erase = qScopeGuard([&]() { eraseCredentials(credentials); });
    if (!readCredentials(credentials, m_storeError, create)) {
        eraseCredentials(m_credentials);
        return false;
    }
    eraseCredentials(m_credentials);
    m_credentials = std::move(credentials);
    return true;
}

bool AutomationSessionServer::refreshAuthentication()
{
    if (!m_sharedStore) return true;
    if (reloadCredentials()) {
        const int index = findPair(m_pair.pairId);
        if (index >= 0) {
            const auto &stored = m_credentials.at(index);
            if (stored.permissionEpoch == m_pair.permissionEpoch
                && (stored.scopes & startupAllowedScopes()) == m_pair.scopes
                && equalAuthenticationProof(stored.secret, m_pair.secret)) return true;
        }
    }
    closeSession();
    return false;
}

bool AutomationSessionServer::updateCredentials(const std::function<bool(QList<PairCredential> &)> &change)
{
    Storage::DirectoryLease lease;
    QList<PairCredential> updated;
    const auto erase = qScopeGuard([&]() { eraseCredentials(updated); });
    if (m_sharedStore || !m_enabled) {
        const auto own = queryProcessIdentity(GetCurrentProcessId());
        m_storeError = PairStoreError::InvalidContext;
        if (!own.ok()) return false;
        if (!lease.acquire(m_pairDirectory, own.identity.userSid, false)) {
            m_storeError = leaseError(lease.lastError());
            return false;
        }
        if (!m_store.load(updated, m_storeError)) return false;
    } else updated = m_credentials;
    // The caller's snapshot cannot overwrite another runtime's accepted change.
    m_storeError = PairStoreError::Conflict;
    if (!change(updated) || !m_store.save(updated, m_storeError)) return false;
    if (m_enabled) {
        eraseCredentials(m_credentials);
        m_credentials = updated;
    } else {
        m_offlinePairings.clear();
        for (const auto &credential : std::as_const(updated)) m_offlinePairings.append(info(credential));
    }
    return true;
}

int AutomationSessionServer::findPair(const QString &pairId) const
{
    for (int i = 0; i < m_credentials.size(); ++i) {
        if (m_credentials.at(i).pairId == pairId) return i;
    }
    return -1;
}

void AutomationSessionServer::clearSession()
{
    const bool hadSession = m_stage == Stage::Ready || !m_connection.isEmpty();
    const QString request = std::exchange(m_pairingRequest, {});
    m_stage = Stage::Idle;
    m_connection.clear();
    m_request.clear();
    m_challenge.cancel();
    eraseSecret(m_pair.secret);
    m_pair = {};
    m_binding = {};
    if (hadSession) emit sessionClosed();
    if (!request.isEmpty()) {
        QTimer::singleShot(0, this, [this, request]() {
            emit pairingFinished(request, false, QStringLiteral("connection_closed"));
        });
    }
}

void AutomationSessionServer::closeSession()
{
    m_listener.closeClient();
    clearSession();
}

void AutomationSessionServer::onHello(const QJsonObject &message, const ProcessIdentity &peer)
{
    clearSession();
    if (m_sharedStore && !reloadCredentials()) { closeSession(); return; }
    m_connection = m_listener.connectionId();
    m_binding.instanceId = m_listener.instanceId();
    m_binding.client = peer;
    m_binding.server = queryProcessIdentity(GetCurrentProcessId()).identity;
    m_binding.clientNonce = QByteArray::fromHex(message.value(QStringLiteral("client_nonce")).toString().toLatin1());
    if (message.value(QStringLiteral("type")) == QJsonValue(QStringLiteral("pair.request"))) {
        if (m_credentials.size() >= MaxPairCredentials
            || (m_lastPairingRequest.isValid() && m_lastPairingRequest.elapsed() < 1000)) {
            closeSession();
            return;
        }
        m_pair.clientName = message.value(QStringLiteral("client_name")).toString();
        m_pairingRequest = QUuid::createUuid().toString(QUuid::Id128);
        m_stage = Stage::Approval;
        if (!m_listener.prepareMessage(m_connection, false, m_pairingApprovalTimeoutMs, false)) {
            closeSession();
            return;
        }
        m_lastPairingRequest.start();
        const PairingRequest request{m_pairingRequest, m_connection, m_pair.clientName, peer};
        emit pairingRequested(request);
        return;
    }
    const int index = findPair(message.value(QStringLiteral("pair_id")).toString());
    if (index < 0) {
        closeSession();
        return;
    }
    m_pair = m_credentials.at(index);
    m_pair.scopes &= startupAllowedScopes();
    if (!beginChallenge(false)) closeSession();
}

bool AutomationSessionServer::isPairingApprovalActive(const QString &requestId) const
{
    return pairingApprovalRemainingMs(requestId) > 0;
}

qint64 AutomationSessionServer::pairingApprovalRemainingMs(const QString &requestId) const
{
    if (!m_enabled || m_stage != Stage::Approval || m_pairingRequest.isEmpty()) return 0;
    if (!requestId.isEmpty() && requestId != m_pairingRequest) return 0;
    return m_listener.remainingTimeoutMs(m_connection);
}

bool AutomationSessionServer::approvePairing(const QString &requestId, quint32 scopes)
{
    if (requestId.isEmpty() || !isPairingApprovalActive(requestId)
        || !(scopes & Read) || (scopes & ~startupAllowedScopes()) || !m_listener.matchesConnection(m_connection))
        return false;
    m_pair.pairId = QUuid::createUuid().toString(QUuid::Id128);
    m_pair.permissionEpoch = 1;
    m_pair.scopes = scopes;
    m_pair.secret = secureRandomSecret();
    if (!validPairCredential(m_pair) || !beginChallenge(true)) {
        closeSession();
        return false;
    }
    return true;
}

bool AutomationSessionServer::rejectPairing(const QString &requestId)
{
    if (requestId.isEmpty() || requestId != m_pairingRequest) return false;
    closeSession();
    return true;
}

bool AutomationSessionServer::beginChallenge(bool pairing)
{
    m_binding.pairId = m_pair.pairId;
    m_binding.permissionEpoch = m_pair.permissionEpoch;
    const ProofRole role = pairing ? ProofRole::PairingConfirmation : ProofRole::Client;
    if (!m_challenge.begin(m_binding, m_pair.secret, role)) return false;
    m_stage = pairing ? Stage::PairConfirmation : Stage::Proof;
    return m_listener.prepareMessage(m_connection, false, PreauthTimeoutMs, true)
        && m_listener.sendMessage(m_connection, challengeMessage(pairing));
}

QJsonObject AutomationSessionServer::challengeMessage(bool pairing) const
{
    QJsonObject message{{QStringLiteral("type"), pairing ? QStringLiteral("pair.grant") : QStringLiteral("challenge")},
        {QStringLiteral("version"), HandshakeVersion}, {QStringLiteral("instance"), m_binding.instanceId},
        {QStringLiteral("pair_id"), m_pair.pairId}, {QStringLiteral("epoch"), QString::number(m_pair.permissionEpoch)},
        {QStringLiteral("server_nonce"), QString::fromLatin1(m_challenge.serverNonce().toHex())},
        {QStringLiteral("server_proof"), QString::fromLatin1(m_challenge.serverProof().toHex())},
        {QStringLiteral("client_pid"), QString::number(m_binding.client.processId)},
        {QStringLiteral("client_created"), QString::number(m_binding.client.creationTime)},
        {QStringLiteral("server_pid"), QString::number(m_binding.server.processId)},
        {QStringLiteral("server_created"), QString::number(m_binding.server.creationTime)}};
    if (pairing) {
        message.insert(QStringLiteral("secret"), QString::fromLatin1(m_pair.secret.toHex()));
        message.insert(QStringLiteral("scopes"), int(m_pair.scopes));
    }
    return message;
}

void AutomationSessionServer::onMessage(const QString &connectionId, const QJsonObject &message)
{
    if (connectionId != m_connection || !m_listener.matchesConnection(connectionId)) return;
    if (m_stage == Stage::Proof || m_stage == Stage::PairConfirmation) {
        const bool pairing = m_stage == Stage::PairConfirmation;
        const QString type = pairing ? QStringLiteral("pair.confirm") : QStringLiteral("proof");
        const QJsonValue proof = message.value(QStringLiteral("proof"));
        if (message.size() != 2 || message.value(QStringLiteral("type")) != QJsonValue(type)
            || !proof.isString() || !isLowerHex(proof.toString(), 64)
            || !m_challenge.acceptClient(QByteArray::fromHex(proof.toString().toLatin1()))
            || !becomeReady(pairing)) closeSession();
        return;
    }
    const QString requestId = message.value(QStringLiteral("id")).toString();
    const QJsonValue method = message.value(QStringLiteral("method"));
    if (m_stage != Stage::Ready || !m_request.isEmpty() || message.size() != 3
        || !isLowerHex(requestId, 32) || !method.isString() || method.toString().size() > 64
        || !message.value(QStringLiteral("arguments")).isObject()) {
        closeSession();
        return;
    }
    if (!refreshAuthentication()) return;
    const int index = findPair(m_pair.pairId);
    if (index < 0 || m_credentials.at(index).permissionEpoch != m_pair.permissionEpoch) {
        closeSession();
        return;
    }
    m_request = requestId;
    const quint32 required = minimumScopes(method.toString());
    if (!required) {
        replyError(connectionId, requestId, QStringLiteral("unsupported_method"), QStringLiteral("Method is not supported."));
        return;
    }
    if ((m_pair.scopes & required) != required) {
        emit permissionDenied(method.toString(), m_pair.pairId, m_pair.permissionEpoch);
        replyError(connectionId, requestId, QStringLiteral("permission_denied"), QStringLiteral("Required permission was not granted."));
        return;
    }
    if (!m_handler) {
        if (method.toString() == QStringLiteral("qkm_get_capabilities")) {
            if (!message.value(QStringLiteral("arguments")).toObject().isEmpty()) {
                replyError(connectionId, requestId, QStringLiteral("invalid_arguments"), QStringLiteral("No arguments are accepted."));
                return;
            }
            replyCapabilities(connectionId, requestId, {});
            return;
        }
        replyError(connectionId, requestId, QStringLiteral("unsupported_capability"), QStringLiteral("Business capability is not connected."));
        return;
    }
    const auto handler = m_handler;
    handler({connectionId, requestId, method.toString(), message.value(QStringLiteral("arguments")).toObject(),
               m_pair.pairId, m_pair.permissionEpoch, m_pair.scopes});
}

bool AutomationSessionServer::becomeReady(bool pairing)
{
    if (pairing) {
        if (!updateCredentials([this](QList<PairCredential> &updated) {
            if (updated.size() >= MaxPairCredentials) return false;
            for (const auto &pair : std::as_const(updated)) if (pair.pairId == m_pair.pairId) return false;
            updated.append(m_pair);
            return true;
        })) {
            QTimer::singleShot(0, this, [this]() { emit failed(QStringLiteral("pair_store_failure")); });
            return false;
        }
    } else if (!refreshAuthentication()) return false;
    m_stage = Stage::Ready;
    if (!m_listener.prepareMessage(m_connection, true, 0, true)
        || !m_listener.sendMessage(m_connection, {{QStringLiteral("type"), QStringLiteral("ready")},
            {QStringLiteral("version"), HandshakeVersion}, {QStringLiteral("instance"), m_binding.instanceId},
            {QStringLiteral("pair_id"), m_pair.pairId}, {QStringLiteral("epoch"), QString::number(m_pair.permissionEpoch)},
            {QStringLiteral("scopes"), int(m_pair.scopes)}})) return false;
    const QString guiRequest = std::exchange(m_pairingRequest, {});
    const QString connection = m_connection;
    const PairingInfo pair = info(m_pair);
    if (!guiRequest.isEmpty()) {
        QTimer::singleShot(0, this, [this, guiRequest]() { emit pairingFinished(guiRequest, true, {}); });
    }
    emit authenticated(connection, pair);
    return true;
}

void AutomationSessionServer::setRequestHandler(std::function<void(AutomationRequest)> handler)
{
    m_handler = std::move(handler);
}

bool AutomationSessionServer::isRequestCurrent(const AutomationRequest &request)
{
    if (!m_enabled || m_stage != Stage::Ready || request.requestId.isEmpty()
        || request.connectionId != m_connection || request.requestId != m_request
        || request.pairId != m_pair.pairId || request.permissionEpoch != m_pair.permissionEpoch
        || request.scopes != m_pair.scopes) return false;
    if (!refreshAuthentication()) return false;
    const int index = findPair(request.pairId);
    const quint32 required = minimumScopes(request.method);
    return required != 0 && (m_pair.scopes & required) == required
        && index >= 0 && m_credentials.at(index).permissionEpoch == request.permissionEpoch
        && (m_credentials.at(index).scopes & startupAllowedScopes()) == request.scopes && m_listener.matchesConnection(request.connectionId);
}

bool AutomationSessionServer::sendReply(const QString &connectionId, const QString &requestId, QJsonObject response)
{
    if (m_stage != Stage::Ready || connectionId != m_connection || requestId.isEmpty()
        || requestId != m_request) return false;
    if (!refreshAuthentication()) return false;
    response.insert(QStringLiteral("id"), requestId);
    if (!m_listener.prepareMessage(connectionId, true, 0, true)
        || !m_listener.sendMessage(connectionId, response)) return false;
    m_request.clear();
    return true;
}

bool AutomationSessionServer::reply(const QString &connectionId, const QString &requestId, const QJsonObject &result)
{
    return sendReply(connectionId, requestId, {{QStringLiteral("ok"), true}, {QStringLiteral("result"), result}});
}

bool AutomationSessionServer::replyCapabilities(const QString &connectionId, const QString &requestId,
                                               const QJsonArray &businessCapabilities)
{
    QJsonObject result{{QStringLiteral("interface_version"), HandshakeVersion},
        {QStringLiteral("instance"), m_listener.instanceId()}, {QStringLiteral("scopes"), int(m_pair.scopes)},
        {QStringLiteral("stage"), businessCapabilities.isEmpty() ? QStringLiteral("transport_only") : QStringLiteral("business")},
        {QStringLiteral("business_capabilities"), businessCapabilities},
        {QStringLiteral("max_frame_bytes"), MaxFramePayload}};
    if (configurationOnlyDemo()) {
        result.insert(QStringLiteral("execution_policy"), configurationOnlyPolicy());
        result.insert(QStringLiteral("demo_record"), demoRecordPath());
    }
    return reply(connectionId, requestId, result);
}

bool AutomationSessionServer::replyError(const QString &connectionId, const QString &requestId,
                                        const QString &code, const QString &message)
{
    return sendReply(connectionId, requestId, {{QStringLiteral("ok"), false},
        {QStringLiteral("error"), QJsonObject{{QStringLiteral("code"), code}, {QStringLiteral("message"), message}}}});
}

bool AutomationSessionServer::revoke(const QString &pairId)
{
    if (!updateCredentials([&](QList<PairCredential> &updated) {
        for (int i = 0; i < updated.size(); ++i) {
            if (updated.at(i).pairId == pairId) { updated.removeAt(i); return true; }
        }
        return false;
    })) {
        if (m_storeError != PairStoreError::Conflict && m_storeError != PairStoreError::Busy) {
            if (m_enabled) disable();
            emit failed(QStringLiteral("revocation_not_saved"));
        }
        return false;
    }
    if (m_pair.pairId == pairId) closeSession();
    return true;
}

bool AutomationSessionServer::updatePermissions(const QString &pairId, quint32 scopes)
{
    const int index = findPair(pairId);
    if (index < 0 || !(scopes & Read) || (scopes & ~KnownScopes)
        || ((scopes & ~m_credentials.at(index).scopes) & ~startupAllowedScopes())
        || m_credentials.at(index).permissionEpoch == (std::numeric_limits<quint64>::max)()) return false;
    const quint64 expectedEpoch = m_credentials.at(index).permissionEpoch;
    const quint32 expectedScopes = m_credentials.at(index).scopes;
    if (!updateCredentials([&](QList<PairCredential> &updated) {
        for (auto &pair : updated) {
            if (pair.pairId != pairId) continue;
            if (pair.permissionEpoch != expectedEpoch || pair.scopes != expectedScopes) return false;
            pair.scopes = scopes;
            ++pair.permissionEpoch;
            return true;
        }
        return false;
    })) {
        if (m_storeError != PairStoreError::Conflict && m_storeError != PairStoreError::Busy) {
            disable();
            emit failed(QStringLiteral("permission_change_not_saved"));
        }
        return false;
    }
    if (m_pair.pairId == pairId) closeSession();
    return true;
}

} // namespace QkmAutomation
