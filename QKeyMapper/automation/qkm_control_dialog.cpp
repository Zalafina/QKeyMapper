#include "qkm_control_dialog.h"
#include "qkm_demo_mode.h"
#include "qkm_ipc_frame.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QCoreApplication>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHelpEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSignalBlocker>
#include <QShowEvent>
#include <QStandardPaths>
#include <QToolTip>
#include <QVBoxLayout>
#include <QtEndian>
#include <utility>

namespace QkmAutomation {
namespace {

PersistentTarget defaultTarget()
{
    const auto own = queryProcessIdentity(GetCurrentProcessId());
    return own.ok() ? persistentTarget(QCoreApplication::applicationFilePath(), own.identity.sessionId) : PersistentTarget{};
}

bool prepareConnectionDirectories(const QString &runtime, const QString &pairs)
{
    if (runtime.isEmpty()) return false;
    const QString parent = QFileInfo(runtime).absolutePath();
    if (pairs.isEmpty()) return QDir().mkpath(parent);
    if (parent.compare(QDir(pairs).filePath(QStringLiteral("sessions")), Qt::CaseInsensitive) != 0) return false;
    const auto own = queryProcessIdentity(GetCurrentProcessId());
    if (!own.ok() || !QDir().mkpath(QFileInfo(pairs).absolutePath())) return false;
    HANDLE root = Storage::privateDirectory(pairs, own.identity.userSid, true);
    if (root == INVALID_HANDLE_VALUE) return false;
    const auto closeRoot = qScopeGuard([root]() { CloseHandle(root); });
    HANDLE sessions = Storage::privateDirectory(parent, own.identity.userSid, true);
    if (sessions == INVALID_HANDLE_VALUE) return false;
    CloseHandle(sessions);
    return true;
}

QByteArray startupBinding()
{
    const QString executable = QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath();
    if (executable.isEmpty()) return {};
    QByteArray binding("QKeyMapper-MCP-Startup/v1");
    binding.append('\0').append(executable.toUtf8()).append('\0');
    binding.append(configurationOnlyDemo() ? "demo" : "normal");
    return QCryptographicHash::hash(binding, QCryptographicHash::Sha256);
}

QString defaultStartupDirectory()
{
    // The product's applicationName is an EXE path, unsuitable as a directory component.
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QByteArray binding = startupBinding();
    if (base.isEmpty() || binding.isEmpty()) return {};
    return QDir(base).filePath(QStringLiteral("QKeyMapper/MCP/startup-v1/") + QString::fromLatin1(binding.toHex()));
}

bool readStartupChoice(const QString &directory, const QByteArray &binding,
                       std::optional<bool> &choice, QString &error)
{
    choice.reset();
    error = QStringLiteral("invalid_context");
    if (!QDir::isAbsolutePath(directory) || directory.contains(QChar::Null) || binding.size() != 32) return false;
    const auto own = queryProcessIdentity(GetCurrentProcessId());
    if (!own.ok()) return false;
    const QString native = QDir::toNativeSeparators(directory);
    const DWORD attributes = GetFileAttributesW(reinterpret_cast<LPCWSTR>(native.utf16()));
    if (attributes == INVALID_FILE_ATTRIBUTES
        && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)) {
        error.clear();
        return true;
    }
    error = QStringLiteral("unsafe_storage");
    HANDLE root = Storage::privateDirectory(directory, own.identity.userSid, false);
    if (root == INVALID_HANDLE_VALUE) return false;
    const auto closeRoot = qScopeGuard([root]() { CloseHandle(root); });
    HANDLE file = Storage::privateFile(QDir(directory).filePath(QStringLiteral("startup.json")), own.identity.userSid);
    if (file == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        error.clear();
        return true;
    }
    const auto closeFile = qScopeGuard([file]() { CloseHandle(file); });
    error = QStringLiteral("invalid_data");
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 4096) return false;
    QByteArray bytes(static_cast<int>(size.QuadPart) + 4, '\0');
    qToBigEndian<quint32>(static_cast<quint32>(size.QuadPart), bytes.data());
    DWORD read = 0;
    error = QStringLiteral("io_error");
    if (!ReadFile(file, bytes.data() + 4, static_cast<DWORD>(size.QuadPart), &read, nullptr)
        || read != static_cast<DWORD>(size.QuadPart)) return false;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::ReadOnly)) return false;
    FrameReader reader(4096);
    QJsonObject value;
    error = QStringLiteral("invalid_data");
    if (reader.read(buffer, value) != FrameReadResult::Message || !reader.finish() || !buffer.atEnd()
        || value.size() != 3 || value.value(QStringLiteral("version")) != QJsonValue(1)
        || value.value(QStringLiteral("context")) != QString::fromLatin1(binding.toHex())
        || !value.value(QStringLiteral("enabled")).isBool()) return false;
    choice = value.value(QStringLiteral("enabled")).toBool();
    error.clear();
    return true;
}

bool writeStartupChoice(const QString &directory, const QByteArray &binding, bool enabled, QString &error)
{
    error = QStringLiteral("invalid_context");
    if (!QDir::isAbsolutePath(directory) || directory.contains(QChar::Null) || binding.size() != 32) return false;
    const auto own = queryProcessIdentity(GetCurrentProcessId());
    if (!own.ok()) return false;
    error = QStringLiteral("io_error");
    if (!QDir().mkpath(QFileInfo(directory).absolutePath())) return false;
    Storage::DirectoryLease lease;
    if (!lease.acquire(directory, own.identity.userSid, true)) {
        error = lease.lastError() == ERROR_SHARING_VIOLATION ? QStringLiteral("busy") : QStringLiteral("unsafe_storage");
        return false;
    }
    std::optional<bool> previous;
    if (!readStartupChoice(directory, binding, previous, error)) return false;
    FrameError frameError;
    const QByteArray frame = encodeFrame({{QStringLiteral("version"), 1},
        {QStringLiteral("context"), QString::fromLatin1(binding.toHex())}, {QStringLiteral("enabled"), enabled}}, 4096, frameError);
    error = QStringLiteral("invalid_data");
    if (frame.isEmpty()) return false;
    QSaveFile file(QDir(directory).filePath(QStringLiteral("startup.json")));
    file.setDirectWriteFallback(false);
    error = QStringLiteral("io_error");
    if (!file.open(QIODevice::WriteOnly)) return false;
    error = QStringLiteral("unsafe_storage");
    if (!Storage::secureTemporaryFile(file, own.identity.userSid)) return false;
    error = QStringLiteral("io_error");
    if (file.write(frame.constData() + 4, frame.size() - 4) != frame.size() - 4 || !file.commit()) return false;
    error.clear();
    return true;
}

QLabel *plainLabel(QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setFocusPolicy(Qt::ClickFocus);
    return label;
}

QString formatFileTimeLocal(quint64 fileTime100ns)
{
    // Windows FILETIME counts 100ns ticks since 1601-01-01T00:00:00Z.
    // Convert valid modern timestamps (2000..2100) to readable local time;
    // fall back to the raw value for synthetic or out-of-range timestamps.
    constexpr quint64 kWindowsToUnixEpoch100ns = Q_UINT64_C(116444736000000000);
    constexpr quint64 kMinUnixMs = Q_UINT64_C(946684800000);   // 2000-01-01T00:00:00Z
    constexpr quint64 kMaxUnixMs = Q_UINT64_C(4102444800000);  // 2100-01-01T00:00:00Z
    if (fileTime100ns < kWindowsToUnixEpoch100ns) {
        return QString::number(fileTime100ns);
    }
    const quint64 unixMs = (fileTime100ns - kWindowsToUnixEpoch100ns) / Q_UINT64_C(10000);
    if (unixMs < kMinUnixMs || unixMs > kMaxUnixMs) {
        return QString::number(fileTime100ns);
    }
    const QDateTime dt = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(unixMs));
    if (!dt.isValid()) {
        return QString::number(fileTime100ns);
    }
    return dt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

class PairingsListWidget final : public QListWidget {
public:
    explicit PairingsListWidget(QWidget *parent = nullptr)
        : QListWidget(parent)
    {
    }

    void setEmptyPlaceholder(QString text)
    {
        m_emptyPlaceholder = std::move(text);
        if (viewport()) viewport()->update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QListWidget::paintEvent(event);
        if (count() != 0 || m_emptyPlaceholder.isEmpty() || !viewport()) return;
        QPainter painter(viewport());
        QColor hintColor = palette().color(QPalette::PlaceholderText);
        if (!hintColor.isValid() || hintColor == palette().color(QPalette::Base)) {
            hintColor = palette().color(QPalette::Disabled, QPalette::Text);
        }
        painter.setPen(hintColor);
        const QRect area = viewport()->rect().adjusted(16, 12, -16, -12);
        painter.drawText(area, Qt::AlignCenter | Qt::TextWordWrap, m_emptyPlaceholder);
    }

private:
    QString m_emptyPlaceholder;
};

} // namespace

ControlDialog::ControlDialog(QWidget *parent)
    : ControlDialog(defaultTarget(), parent)
{
}

ControlDialog::ControlDialog(PersistentTarget target, QWidget *parent)
    : ControlDialog(std::move(target.runtimeDirectory), std::move(target.applicationBinding), parent,
                    defaultStartupDirectory(), std::move(target.pairDirectory))
{
}

ControlDialog::ControlDialog(QString storeDirectory, QByteArray binding, QWidget *parent, QString startupDirectory,
                             QString pairDirectory)
    : QDialog(parent), m_storeDirectory(std::move(storeDirectory)), m_pairDirectory(std::move(pairDirectory)),
      m_startupDirectory(std::move(startupDirectory)), m_startupBinding(startupBinding()),
      m_server(m_storeDirectory, std::move(binding), nullptr, m_pairDirectory)
{
    setObjectName(QStringLiteral("mcpControlDialog"));
    setMinimumWidth(540);
    resize(600, 440);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    m_interfaceGroup = new QGroupBox(this);
    auto *interfaceLayout = new QVBoxLayout(m_interfaceGroup);
    interfaceLayout->setSpacing(6);
    m_enabled = new QCheckBox(m_interfaceGroup);
    m_enabled->setObjectName(QStringLiteral("mcpEnabled"));
    m_status = plainLabel(m_interfaceGroup);
    m_status->setObjectName(QStringLiteral("mcpStatus"));
    interfaceLayout->addWidget(m_enabled);
    interfaceLayout->addWidget(m_status);
    auto *startupRow = new QHBoxLayout;
    startupRow->setSpacing(8);
    m_startupStatus = plainLabel(m_interfaceGroup);
    m_startupStatus->setObjectName(QStringLiteral("mcpStartupStatus"));
    m_saveStartup = new QPushButton(m_interfaceGroup);
    m_saveStartup->setObjectName(QStringLiteral("mcpSaveStartup"));
    m_saveStartup->setEnabled(!m_startupDirectory.isEmpty());
    startupRow->addWidget(m_startupStatus, 1);
    startupRow->addWidget(m_saveStartup);
    interfaceLayout->addLayout(startupRow);
    m_notice = plainLabel(m_interfaceGroup);
    interfaceLayout->addWidget(m_notice);
    auto *connectionRow = new QHBoxLayout;
    connectionRow->setSpacing(6);
    m_connectionLabel = plainLabel(m_interfaceGroup);
    m_connectionLabel->setWordWrap(false);
    m_connection = new QLineEdit(m_interfaceGroup);
    m_connection->setObjectName(QStringLiteral("mcpConnection"));
    m_connection->setReadOnly(true);
    m_copyConnection = new QPushButton(m_interfaceGroup);
    m_copyConnection->setObjectName(QStringLiteral("mcpCopyConnection"));
    m_copyConnection->setEnabled(false);
    connectionRow->addWidget(m_connectionLabel);
    connectionRow->addWidget(m_connection, 1);
    connectionRow->addWidget(m_copyConnection);
    interfaceLayout->addLayout(connectionRow);
    layout->addWidget(m_interfaceGroup);

    m_pairingsGroup = new QGroupBox(this);
    auto *pairingsLayout = new QVBoxLayout(m_pairingsGroup);
    pairingsLayout->setSpacing(8);
    m_pairings = new PairingsListWidget(m_pairingsGroup);
    m_pairings->setObjectName(QStringLiteral("mcpPairings"));
    m_pairings->setWordWrap(true);
    m_pairings->setMinimumHeight(110);
    m_pairings->setSpacing(2);
    pairingsLayout->addWidget(m_pairings, 1);
    auto *pairActions = new QHBoxLayout;
    pairActions->setSpacing(8);
    m_windowPermissions = new QPushButton(m_pairingsGroup);
    m_windowPermissions->setObjectName(QStringLiteral("mcpWindowPermissions"));
    m_revoke = new QPushButton(m_pairingsGroup);
    m_revoke->setObjectName(QStringLiteral("mcpRevoke"));
    pairActions->addWidget(m_windowPermissions);
    pairActions->addWidget(m_revoke);
    pairActions->addStretch();
    pairingsLayout->addLayout(pairActions);
    layout->addWidget(m_pairingsGroup, 1);

    m_windowApproval = new QDialog(this);
    m_windowApproval->setObjectName(QStringLiteral("mcpWindowApproval"));
    m_windowApproval->setMinimumWidth(500);
    auto *windowLayout = new QVBoxLayout(m_windowApproval);
    m_windowPair = plainLabel(m_windowApproval);
    m_windowPair->setObjectName(QStringLiteral("mcpWindowPair"));
    m_windowNotice = plainLabel(m_windowApproval);
    m_windowShow = new QCheckBox(m_windowApproval);
    m_windowShow->setObjectName(QStringLiteral("mcpWindowShow"));
    m_windowCapture = new QCheckBox(m_windowApproval);
    m_windowCapture->setObjectName(QStringLiteral("mcpWindowCapture"));
    windowLayout->addWidget(m_windowPair);
    windowLayout->addWidget(m_windowNotice);
    windowLayout->addWidget(m_windowShow);
    windowLayout->addWidget(m_windowCapture);
    auto *windowButtons = new QHBoxLayout;
    m_windowApprove = new QPushButton(m_windowApproval);
    m_windowApprove->setObjectName(QStringLiteral("mcpWindowApprove"));
    m_windowClose = new QPushButton(m_windowApproval);
    m_windowClose->setObjectName(QStringLiteral("mcpWindowClose"));
    windowButtons->addStretch();
    windowButtons->addWidget(m_windowApprove);
    windowButtons->addWidget(m_windowClose);
    windowLayout->addLayout(windowButtons);
    connect(m_windowClose, &QPushButton::clicked, m_windowApproval, &QDialog::reject);

    m_approval = new QGroupBox(this);
    auto *approvalLayout = new QVBoxLayout(m_approval);
    approvalLayout->setSpacing(6);
    m_request = plainLabel(m_approval);
    m_request->setObjectName(QStringLiteral("mcpPairRequest"));
    approvalLayout->addWidget(m_request);
    m_executable = new QLineEdit(m_approval);
    m_executable->setObjectName(QStringLiteral("mcpClientExecutable"));
    m_executable->setReadOnly(true);
    approvalLayout->addWidget(m_executable);
    m_read = new QCheckBox(m_approval);
    m_read->setObjectName(QStringLiteral("mcpRead"));
    m_read->setChecked(true);
    m_read->setEnabled(false);
    // Disabled child checkboxes do not receive QEvent::ToolTip directly; forward hover tips via m_approval.
    m_approval->installEventFilter(this);
    m_configure = new QCheckBox(m_approval);
    m_configure->setObjectName(QStringLiteral("mcpConfigure"));
    m_run = new QCheckBox(m_approval);
    m_run->setObjectName(QStringLiteral("mcpRunMapping"));
    m_showWindows = new QCheckBox(m_approval);
    m_showWindows->setObjectName(QStringLiteral("mcpShowWindows"));
    m_captureWindows = new QCheckBox(m_approval);
    m_captureWindows->setObjectName(QStringLiteral("mcpCaptureWindows"));
    approvalLayout->addWidget(m_read);
    auto *permGrid = new QGridLayout;
    permGrid->setContentsMargins(0, 0, 0, 0);
    permGrid->setHorizontalSpacing(16);
    permGrid->setVerticalSpacing(4);
    permGrid->addWidget(m_configure, 0, 0);
    permGrid->addWidget(m_run, 0, 1);
    permGrid->addWidget(m_showWindows, 1, 0);
    permGrid->addWidget(m_captureWindows, 1, 1);
    approvalLayout->addLayout(permGrid);
    auto *buttons = new QHBoxLayout;
    m_approve = new QPushButton(m_approval);
    m_approve->setObjectName(QStringLiteral("mcpApprove"));
    m_reject = new QPushButton(m_approval);
    m_reject->setObjectName(QStringLiteral("mcpReject"));
    buttons->addStretch();
    buttons->addWidget(m_approve);
    buttons->addWidget(m_reject);
    approvalLayout->addLayout(buttons);
    layout->addWidget(m_approval);
    m_close = new QPushButton(this);
    m_close->setObjectName(QStringLiteral("mcpClose"));
    layout->addWidget(m_close, 0, Qt::AlignRight);
    // Use mouse-driven actions; keep selection and copying available by click.
    for (QPushButton *button : {m_approve, m_reject, m_revoke, m_close, m_saveStartup, m_copyConnection, m_windowPermissions, m_windowApprove, m_windowClose}) {
        button->setAutoDefault(false);
        button->setFocusPolicy(Qt::NoFocus);
    }
    for (QCheckBox *check : {m_enabled, m_read, m_configure, m_run, m_showWindows, m_captureWindows, m_windowShow, m_windowCapture})
        check->setFocusPolicy(Qt::NoFocus);
    for (QLineEdit *edit : {m_connection, m_executable}) edit->setFocusPolicy(Qt::ClickFocus);
    m_pairings->setFocusPolicy(Qt::ClickFocus);

    m_pairingCountdownTimer.setInterval(250);
    connect(&m_pairingCountdownTimer, &QTimer::timeout, this, &ControlDialog::updateApprovalTitle);
    m_copyFeedbackTimer.setSingleShot(true);
    m_copyFeedbackTimer.setInterval(1500);
    connect(&m_copyFeedbackTimer, &QTimer::timeout, this, [this]() {
        m_copyFeedbackActive = false;
        m_copyConnection->setText(tr("Copy path"));
    });

    connect(m_enabled, &QCheckBox::toggled, this, &ControlDialog::setEnabledByUser);
    connect(m_saveStartup, &QPushButton::clicked, this, &ControlDialog::saveStartupChoice);
    connect(m_copyConnection, &QPushButton::clicked, this, &ControlDialog::copyConnectionPath);
    connect(m_close, &QPushButton::clicked, this, &QDialog::close);
    connect(m_pairings, &QListWidget::itemSelectionChanged, this, [this]() {
        m_revoke->setEnabled(m_pairings->selectedItems().size() == 1);
        m_windowPermissions->setEnabled(m_server.isEnabled() && m_pending.requestId.isEmpty()
            && m_pairings->selectedItems().size() == 1);
    });
    connect(m_windowPermissions, &QPushButton::clicked, this, &ControlDialog::approveWindowPermissions);
    connect(m_revoke, &QPushButton::clicked, this, [this]() {
        // Accessibility selection can differ from the current keyboard-navigation row.
        const auto selected = m_pairings->selectedItems();
        if (selected.size() == 1) {
            const auto *item = selected.first();
            m_windowFailed = false;
            m_failed = !m_server.revoke(item->data(Qt::UserRole).toString());
            refresh();
        }
    });
    connect(m_approve, &QPushButton::clicked, this, [this]() {
        quint32 scopes = Read;
        if (m_configure->isChecked()) scopes |= Configure;
        if (m_run->isChecked() && !configurationOnlyDemo()) scopes |= RunMapping;
        if (m_showWindows->isChecked()) scopes |= ShowWindows;
        if (m_captureWindows->isChecked()) scopes |= CaptureWindows;
        if (!m_server.approvePairing(m_pending.requestId, scopes)) {
            m_failed = true;
            m_server.rejectPairing(m_pending.requestId);
            finishPending();
        } else {
            // Stop the 60-second approval countdown once entering the proof/handshake stage.
            stopPairingCountdown();
            updateApprovalTitle();
            m_approve->setEnabled(false);
            m_configure->setEnabled(false);
            m_run->setEnabled(false);
            m_showWindows->setEnabled(false);
            m_captureWindows->setEnabled(false);
        }
        refresh();
    });
    connect(m_reject, &QPushButton::clicked, this, [this]() {
        m_server.rejectPairing(m_pending.requestId);
        finishPending();
    });
    connect(&m_server, &AutomationSessionServer::pairingRequested, this, [this](const PairingRequest &request) {
        if (request.requestId.isEmpty() || !m_server.isPairingApprovalActive(request.requestId)) return;
        m_peerExecutable = queryProcessExecutable(request.peer);
        if (m_peerExecutable.isEmpty()) { m_server.rejectPairing(request.requestId); return; }
        if (!m_server.isPairingApprovalActive(request.requestId)) { m_peerExecutable.clear(); return; }
        m_pending = request;
        m_configure->setChecked(false);
        m_run->setChecked(false);
        m_showWindows->setChecked(false);
        m_captureWindows->setChecked(false);
        m_configure->setEnabled(true);
        m_run->setEnabled(!configurationOnlyDemo());
        m_showWindows->setEnabled(true);
        m_captureWindows->setEnabled(true);
        m_approve->setEnabled(true);
        m_pairingCountdownTimer.start();
        showPending();
        m_windowPermissions->setEnabled(false);
        emit pairingPromptReady();
    });
    connect(&m_server, &AutomationSessionServer::pairingFinished, this,
        [this](const QString &id, bool, const QString &) {
            if (id == m_pending.requestId) finishPending();
            refresh();
        });
    connect(&m_server, &AutomationSessionServer::authenticated, this,
        [this](const QString &, const PairingInfo &pair) {
            m_activePairId = pair.pairId;
            m_activeClientName = pair.clientName;
            refresh();
        });
    connect(&m_server, &AutomationSessionServer::sessionClosed, this, [this]() {
        if (!m_activePairId.isEmpty() || !m_activeClientName.isEmpty()) {
            m_activePairId.clear();
            m_activeClientName.clear();
            refresh();
        }
    });
    connect(&m_server, &AutomationSessionServer::enabledChanged, this, [this](bool enabled) {
        if (!enabled) {
            m_activePairId.clear();
            m_activeClientName.clear();
            stopPairingCountdown();
        }
        refresh();
    });
    connect(&m_server, &AutomationSessionServer::failed, this, [this](const QString &code) {
        m_failureCode = code; m_failed = true; refresh();
    });
    retranslateUi();
    finishPending();
}

ControlDialog::~ControlDialog()
{
    m_pairingCountdownTimer.stop();
    m_copyFeedbackTimer.stop();
}

QString ControlDialog::title()
{
    return tr("Agent / MCP Control");
}

QString ControlDialog::pairingNotificationText()
{
    return tr("A new MCP client is requesting pairing approval. Open Agent / MCP Control within 60 seconds.");
}

void ControlDialog::retranslateUi()
{
    setWindowTitle(title());
    m_interfaceGroup->setTitle(tr("MCP Interface and Startup"));
    m_enabled->setText(tr("Enable MCP interface"));
    m_notice->setText(tr("Use the switch for this run. Save its current state for this user and executable.\nNormal and demo mode have separate startup choices.\nClosing this window does not disable MCP or change pairing permissions."));
    m_saveStartup->setText(tr("Save startup choice"));
    m_saveStartup->setToolTip(tr("Enable MCP before saving an enabled startup choice."));
    m_connectionLabel->setText(tr("Connection info file:"));
    m_connection->setPlaceholderText(tr("MCP is disabled"));
    m_connection->setAccessibleName(tr("Connection information file"));
    m_connection->setToolTip(tr("Copy this path when configuring the MCP bridge. It contains no pairing key."));
    m_copyConnection->setText(m_copyFeedbackActive ? tr("Copied") : tr("Copy path"));
    m_pairingsGroup->setTitle(tr("Paired clients and permissions"));
    m_pairings->setAccessibleName(tr("Paired clients and permissions"));
    static_cast<PairingsListWidget *>(m_pairings)->setEmptyPlaceholder(
        tr("No paired clients yet.\nEnable MCP, then connect from your AI / Agent tool to approve pairing here."));
    m_revoke->setText(tr("Revoke selected pairing"));
    updateApprovalTitle();
    m_executable->setAccessibleName(tr("Verified client executable path"));
    m_read->setText(tr("Read state and configuration (required)"));
    m_read->setToolTip(tr("Required base permission. Reads state, profiles, mappings, macros, diagnostics, and backups.\nDoes not change settings or send input."));
    m_configure->setText(tr("Change mappings and settings"));
    m_configure->setToolTip(tr("Previews and applies mapping, macro, and setting edits (including global mapping when idle) to memory draft.\nSaves only when explicitly requested; blocks Run(...) and start/stop triggers."));
    m_run->setText(tr("Start and stop mapping (may send input)"));
    m_run->setToolTip(tr("Starts eligible non-global profiles and runs bounded IbInput probes (blocks Run(...), triggers, FakerInput, auto-switch, FilterKeys).\nStops idle monitoring or MCP-started matches only; will not stop manually started global or matched mapping."));
    const auto windowText = [this](QCheckBox *show, QCheckBox *capture) {
        show->setText(tr("Show windows"));
        show->setToolTip(tr("May restore or focus this instance's windows. Does not grant mapping execution or system input."));
        capture->setText(tr("Capture windows"));
        capture->setToolTip(tr("Captures only supported windows in this instance. Images may contain configuration and paths."));
    };
    windowText(m_showWindows, m_captureWindows);
    windowText(m_windowShow, m_windowCapture);
    m_windowPermissions->setText(tr("Approve window permissions"));
    m_windowApproval->setWindowTitle(tr("Approve window permissions"));
    m_windowNotice->setText(tr("Keep existing permissions and approve additional window access. Reconnect the bridge after approval."));
    m_windowApprove->setText(tr("Approve selected permissions"));
    m_windowClose->setText(tr("Close"));
    if (m_windowApproval->isVisible()) {
        const auto pairs = m_server.pairings();
        for (const PairingInfo &pair : pairs) {
            if (pair.pairId == m_windowPairId)
                m_windowPair->setText(tr("Selected pairing: %1\nPair ID: %2").arg(pair.clientName, pair.pairId));
        }
    }
    m_approve->setText(tr("Approve selected permissions"));
    m_reject->setText(tr("Reject"));
    m_close->setText(tr("Close"));
    showPending();
    refresh();
}

void ControlDialog::setEnabledByUser(bool enabled)
{
    m_failed = false;
    m_failureCode.clear();
    m_windowFailed = false;
    if (enabled) {
        if (!prepareConnectionDirectories(m_storeDirectory, m_pairDirectory)
            || !m_server.enable()) m_failed = true;
    } else {
        m_server.disable();
        finishPending();
    }
    if (m_failed && m_failureCode.isEmpty()) {
        const auto store = m_server.lastStoreError();
        const auto discovery = m_server.lastDiscoveryError();
        if (store == PairStoreError::Busy) m_failureCode = QStringLiteral("pair_store_busy");
        else if (store != PairStoreError::None) m_failureCode = QStringLiteral("pair_store_error_%1").arg(static_cast<int>(store));
        else if (discovery != DiscoveryError::None) m_failureCode = QStringLiteral("discovery_error_%1").arg(static_cast<int>(discovery));
        else m_failureCode = QStringLiteral("enable_failed");
    }
    refresh();
}

void ControlDialog::restoreStartupChoice()
{
    // The product calls once after the business handler, initial load and demo policy are ready.
    if (m_startupAttempted) return;
    m_startupAttempted = true;
    if (!m_startupDirectory.isEmpty()
        && readStartupChoice(m_startupDirectory, m_startupBinding, m_savedStartup, m_startupError)
        && m_savedStartup.value_or(false)) {
        setEnabledByUser(true);
        m_startupRestoreFailed = !m_server.isEnabled();
    }
    refresh();
}

void ControlDialog::saveStartupChoice()
{
    const bool enabled = m_server.isEnabled();
    if (writeStartupChoice(m_startupDirectory, m_startupBinding, enabled, m_startupError)) {
        m_savedStartup = enabled;
        m_startupRestoreFailed = false;
    }
    refresh();
}

void ControlDialog::copyConnectionPath()
{
    const QString path = m_connection->text();
    if (path.isEmpty()) return;
    if (QClipboard *clipboard = QApplication::clipboard()) {
        clipboard->setText(path);
    }
    m_copyFeedbackActive = true;
    m_copyConnection->setText(tr("Copied"));
    m_copyFeedbackTimer.start();
}

bool ControlDialog::hasPendingPairing() const
{
    return !m_pending.requestId.isEmpty()
        && m_server.isPairingApprovalActive(m_pending.requestId);
}

bool ControlDialog::hasPendingPairingFor(const QString &requestId) const
{
    return !requestId.isEmpty()
        && requestId == m_pending.requestId
        && m_server.isPairingApprovalActive(requestId);
}

QString ControlDialog::pendingPairingRequestId() const
{
    return hasPendingPairing() ? m_pending.requestId : QString();
}

void ControlDialog::updateApprovalTitle()
{
    if (!m_pending.requestId.isEmpty() && m_pairingCountdownTimer.isActive()) {
        const qint64 remainingMs = m_server.pairingApprovalRemainingMs(m_pending.requestId);
        if (remainingMs <= 0) {
            m_pairingCountdownTimer.stop();
            m_approve->setEnabled(false);
            m_approval->setTitle(tr("Approve a new client (%1 s remaining)").arg(0));
            return;
        }
        const qint64 remainingSecs = (remainingMs + 999) / 1000;
        m_approval->setTitle(tr("Approve a new client (%1 s remaining)").arg(remainingSecs));
    } else {
        m_approval->setTitle(tr("Approve a new client (within 60 seconds)"));
    }
}

void ControlDialog::stopPairingCountdown()
{
    m_pairingCountdownTimer.stop();
}

void ControlDialog::refresh()
{
    const QSignalBlocker block(m_enabled);
    m_enabled->setChecked(m_server.isEnabled());
    QString status;
    if (m_server.isEnabled() && !m_failed && !m_windowFailed && !m_activeClientName.isEmpty()) {
        status = tr("MCP is enabled — Connected: %1").arg(m_activeClientName);
    } else {
        status = m_server.isEnabled() ? tr("MCP is enabled")
                                      : tr("MCP is disabled");
    }
    if (m_windowFailed) status += QStringLiteral("\n") + tr("The window permission update did not complete. MCP is disabled if saving failed.");
    else if (m_failed) status += tr("; the last operation failed. A revocation that was not saved did not succeed.");
    if (m_failed && (m_server.lastStoreError() == PairStoreError::Busy || m_failureCode == QStringLiteral("pair_store_busy")))
        status += tr(" Another instance owns this pairing store; manage it there or disable its interface first.");
    if (m_failed && !m_failureCode.isEmpty()) status += QStringLiteral(" [%1]").arg(m_failureCode);
    QString startup = !m_savedStartup.has_value() ? tr("Startup choice: not saved (default: disabled).")
        : m_savedStartup.value() ? tr("Saved startup choice: enabled.") : tr("Saved startup choice: disabled.");
    if (!m_startupError.isEmpty()) startup = tr("The startup choice could not be read or saved.\nNo stored choice was changed. Reason: %1").arg(m_startupError);
    if (m_startupRestoreFailed) startup += QStringLiteral("\n")
        + tr("MCP could not be restored at startup.\nThe saved choice remains enabled. Check the current status.");
    m_startupStatus->setText(startup);
    m_status->setText(status);
    const QString discoveryPath = m_server.isEnabled() ? m_server.discoveryPath() : QString();
    m_connection->setText(discoveryPath);
    m_connection->setCursorPosition(0);
    m_connection->setToolTip(discoveryPath.isEmpty()
        ? tr("Copy this path when configuring the MCP bridge. It contains no pairing key.")
        : discoveryPath);
    m_copyConnection->setEnabled(!discoveryPath.isEmpty());
    if (discoveryPath.isEmpty() && m_copyFeedbackActive) {
        m_copyFeedbackTimer.stop();
        m_copyFeedbackActive = false;
        m_copyConnection->setText(tr("Copy path"));
    }
    const auto selectedItems = m_pairings->selectedItems();
    const QString selected = selectedItems.size() == 1 ? selectedItems.first()->data(Qt::UserRole).toString() : QString();
    m_pairings->clear();
    const auto pairs = m_server.pairings();
    for (const PairingInfo &pair : pairs) {
        QStringList scopes{tr("Read")};
        if (pair.scopes & Configure) scopes << tr("Configure");
        if (pair.scopes & RunMapping) scopes << tr("Run mapping");
        if (pair.scopes & Observe) scopes << tr("Observe");
        if (pair.scopes & TestInput) scopes << tr("Test input");
        if (pair.scopes & ManageDevices) scopes << tr("Manage devices");
        if (pair.scopes & ExecuteCommands) scopes << tr("Execute commands");
        if (pair.scopes & ShowWindows) scopes << tr("Show windows");
        if (pair.scopes & CaptureWindows) scopes << tr("Capture windows");
        const bool isConnected = m_server.isEnabled() && !m_activePairId.isEmpty() && pair.pairId == m_activePairId;
        const QString displayName = isConnected ? tr("%1 [Connected]").arg(pair.clientName) : pair.clientName;
        auto *item = new QListWidgetItem(displayName + QStringLiteral("\n") + scopes.join(QStringLiteral(", ")), m_pairings);
        item->setData(Qt::UserRole, pair.pairId);
        item->setToolTip(tr("Pair ID: %1").arg(pair.pairId));
        if (pair.pairId == selected) m_pairings->setCurrentItem(item);
    }
    if (m_pairings->viewport()) m_pairings->viewport()->update();
    m_revoke->setEnabled(m_pairings->selectedItems().size() == 1);
    m_windowPermissions->setEnabled(m_server.isEnabled() && m_pending.requestId.isEmpty()
        && m_pairings->selectedItems().size() == 1);
}

void ControlDialog::approveWindowPermissions()
{
    const auto selected = m_pairings->selectedItems();
    if (!m_server.isEnabled() || !m_pending.requestId.isEmpty() || selected.size() != 1) return;
    const QString pairId = selected.first()->data(Qt::UserRole).toString();
    const auto pairs = m_server.pairings();
    for (const PairingInfo &pair : pairs) {
        if (pair.pairId != pairId) continue;
        m_windowPairId = pairId;
        m_windowPair->setText(tr("Selected pairing: %1\nPair ID: %2").arg(pair.clientName, pairId));
        m_windowShow->setChecked(pair.scopes & ShowWindows);
        m_windowShow->setEnabled(!(pair.scopes & ShowWindows));
        m_windowCapture->setChecked(pair.scopes & CaptureWindows);
        m_windowCapture->setEnabled(!(pair.scopes & CaptureWindows));
        const auto approve = connect(m_windowApprove, &QPushButton::clicked, m_windowApproval, [this, pairId]() {
            bool completed = false;
            const auto current = m_server.pairings();
            for (const PairingInfo &pair : current) {
                if (pair.pairId != pairId || !m_server.isEnabled()) continue;
                quint32 scopes = pair.scopes;
                if (m_windowShow->isEnabled() && m_windowShow->isChecked()) scopes |= ShowWindows;
                if (m_windowCapture->isEnabled() && m_windowCapture->isChecked()) scopes |= CaptureWindows;
                completed = scopes == pair.scopes || m_server.updatePermissions(pairId, scopes);
                break;
            }
            m_failed = m_windowFailed = !completed;
            refresh();
            m_windowApproval->accept();
        });
        m_windowApproval->exec();
        disconnect(approve);
        m_windowPairId.clear();
        return;
    }
}

void ControlDialog::showEvent(QShowEvent *event)
{
    if (!m_server.refreshPairings()) m_failed = true;
    refresh();
    QDialog::showEvent(event);
}

void ControlDialog::showPending()
{
    const bool hasPending = !m_pending.requestId.isEmpty();
    const bool wasApprovalVisible = m_approval->isVisible();
    const int beforeHeight = height();
    m_approval->setVisible(hasPending);
    updateApprovalTitle();
    if (!hasPending) { m_request->clear(); m_executable->clear(); return; }
    m_request->setText(tr("Client name (self-reported): %1\nPID: %2; creation time: %3\nVerified executable:")
        .arg(m_pending.clientName, QString::number(m_pending.peer.processId), formatFileTimeLocal(m_pending.peer.creationTime)));
    // Keep even a long executable path selectable without pushing approval controls off screen.
    m_executable->setText(m_peerExecutable);
    m_executable->setCursorPosition(0);
    if (layout()) {
        layout()->activate();
        const int neededHeight = minimumSizeHint().height();
        if (height() < neededHeight) {
            resize(width(), neededHeight);
        }
    }
    if (!wasApprovalVisible && m_preApprovalHeight == 0 && height() > beforeHeight) {
        m_preApprovalHeight = beforeHeight;
        m_expandedApprovalHeight = height();
    }
}

void ControlDialog::finishPending()
{
    const bool hadPending = !m_pending.requestId.isEmpty();
    stopPairingCountdown();
    m_pending = {};
    m_peerExecutable.clear();
    const int restoreHeight = (m_preApprovalHeight > 0 && height() == m_expandedApprovalHeight)
        ? m_preApprovalHeight : 0;
    m_preApprovalHeight = 0;
    m_expandedApprovalHeight = 0;
    showPending();
    if (restoreHeight > 0) {
        if (layout()) layout()->activate();
        const int clamped = qMax(restoreHeight, minimumSizeHint().height());
        if (height() != clamped) {
            resize(width(), clamped);
        }
    }
    if (hadPending) emit pairingPromptCleared();
}

void ControlDialog::done(int result)
{
    if (!m_pending.requestId.isEmpty()) m_server.rejectPairing(m_pending.requestId);
    finishPending();
    QDialog::done(result);
}

void ControlDialog::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    if (event && event->type() == QEvent::ActivationChange && isActiveWindow()) {
        emit pairingPromptCleared();
    }
}

bool ControlDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_approval && event->type() == QEvent::ToolTip
        && m_read && !m_read->isEnabled() && m_read->isVisible()) {
        const auto *helpEvent = static_cast<QHelpEvent *>(event);
        if (m_read->geometry().contains(helpEvent->pos())) {
            const QString tip = m_read->toolTip();
            if (!tip.isEmpty()) {
                QToolTip::showText(helpEvent->globalPos(), tip, m_approval, m_read->geometry());
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

} // namespace QkmAutomation
