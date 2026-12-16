#include "autoclickercontroller.h"
#include <QDebug>
#include <QPoint>
#include <QSettings>

AutoClickerController::AutoClickerController(QObject* parent)
    : QAbstractListModel(parent)
    , m_keyBinder(new KeyBinder(this))
{
    connect(m_keyBinder, &KeyBinder::targetButtonDetected,
            this, &AutoClickerController::onTargetButtonDetected);
    connect(m_keyBinder, &KeyBinder::keybindDetected,
            this, &AutoClickerController::onKeybindDetected);
    connect(m_keyBinder, &KeyBinder::windowPickRequested,
            this, &AutoClickerController::onWindowPickRequested);
    connect(m_keyBinder, &KeyBinder::windowPickCanceled,
            this, &AutoClickerController::stopListening);
    connect(m_keyBinder, &KeyBinder::hotkeyPressed,
            this, &AutoClickerController::onHotkeyPressed);
    connect(m_keyBinder, &KeyBinder::hotkeyReleased,
            this, &AutoClickerController::onHotkeyReleased);

    loadProfiles();

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(250);
    connect(&m_saveTimer, &QTimer::timeout, this, &AutoClickerController::saveProfiles);
    connect(this, &AutoClickerController::profileCountChanged, this, [this] { m_saveTimer.start(); });
    connect(this, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
        for (int role : roles) {
            if (role != IsActiveRole && role != DeliveryStatusRole) {
                m_saveTimer.start();
                break;
            }
        }
    });
}

AutoClickerController::~AutoClickerController()
{
    if (m_saveTimer.isActive()) saveProfiles();
}

int AutoClickerController::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : profileCount();
}

QVariant AutoClickerController::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_profiles.size()) {
        return QVariant();
    }

    ClickProfile* profile = m_profiles[index.row()];

    switch (role) {
    case IdRole:
        return profile->id();
    case TargetButtonRole:
        return profile->targetButton();
    case TargetButtonCodeRole:
        return profile->targetButtonCode();
    case KeybindRole:
        return profile->keybind();
    case KeybindCodeRole:
        return profile->keybindCode();
    case IntervalSecondsRole:
        return profile->intervalSeconds();
    case RandomIntervalEnabledRole:
        return profile->randomIntervalEnabled();
    case MaxIntervalSecondsRole:
        return profile->maxIntervalSeconds();
    case ModeRole:
        return profile->mode();
    case IsActiveRole:
        return profile->isActive();
    case ClickMethodRole:
        return profile->clickMethod;
    case TargetWindowTitleRole:
        return profile->targetWindow.title;
    case DeliveryStatusRole:
        return profile->deliveryStatus;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> AutoClickerController::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[IdRole] = "profileId";
    roles[TargetButtonRole] = "targetButton";
    roles[TargetButtonCodeRole] = "targetButtonCode";
    roles[KeybindRole] = "keybind";
    roles[KeybindCodeRole] = "keybindCode";
    roles[IntervalSecondsRole] = "intervalSeconds";
    roles[RandomIntervalEnabledRole] = "randomIntervalEnabled";
    roles[MaxIntervalSecondsRole] = "maxIntervalSeconds";
    roles[ModeRole] = "mode";
    roles[IsActiveRole] = "isActive";
    roles[ClickMethodRole] = "clickMethod";
    roles[TargetWindowTitleRole] = "targetWindowTitle";
    roles[DeliveryStatusRole] = "deliveryStatus";
    return roles;
}

void AutoClickerController::addProfile()
{
    duplicateProfile(-1);
}

void AutoClickerController::duplicateProfile(int profileId)
{
    auto* source = findProfile(profileId);
    if (profileId != -1 && !source) return;
    beginInsertRows(QModelIndex(), m_profiles.size(), m_profiles.size());
    auto* profile = appendProfile();
    if (source) {
        profile->setTargetButton(source->targetButton());
        profile->setTargetButtonCode(source->targetButtonCode());
        profile->setIntervalSeconds(source->intervalSeconds());
        profile->setMaxIntervalSeconds(source->maxIntervalSeconds());
        profile->setRandomIntervalEnabled(source->randomIntervalEnabled());
        profile->setMode(source->mode());
        profile->clickMethod = source->clickMethod;
        profile->targetWindow = source->targetWindow;
    }
    
    endInsertRows();
    emit profileCountChanged();
}

void AutoClickerController::removeProfile(int profileId)
{
    int index = -1;
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles[i]->id() == profileId) {
            index = i;
            break;
        }
    }

    if (index < 0) return;

    // Unregister hotkey
    m_keyBinder->unregisterHotkey(profileId);
    
    if (listeningProfileId() == profileId) {
        stopListening();
    }

    beginRemoveRows(QModelIndex(), index, index);
    delete m_profiles.takeAt(index);
    endRemoveRows();
    emit profileCountChanged();
}

void AutoClickerController::startListeningForTarget(int profileId)
{
    startListening(profileId, KeyBinder::ListeningMode::TargetButton);
}

void AutoClickerController::startListeningForKeybind(int profileId)
{
    startListening(profileId, KeyBinder::ListeningMode::Keybind);
}

void AutoClickerController::startPickingWindow(int profileId)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile || profile->clickMethod == ClickProfile::AnyWindow) return;

    startListening(profileId, KeyBinder::ListeningMode::Window);
}

void AutoClickerController::startListening(int profileId, KeyBinder::ListeningMode mode)
{
    auto* profile = findProfile(profileId);
    if (!profile) return;
    stopProfile(profile);

    m_keyBinder->startListening(profileId, mode);
    emit listeningProfileIdChanged();
    emit isListeningChanged();
}

void AutoClickerController::stopListening()
{
    m_keyBinder->stopListening();
    emit listeningProfileIdChanged();
    emit isListeningChanged();
}

void AutoClickerController::setIntervalSeconds(int profileId, double intervalSeconds)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;
    
    profile->setIntervalSeconds(intervalSeconds);
    scheduleNextClick(profile);
    
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {IntervalSecondsRole, MaxIntervalSecondsRole});
}

void AutoClickerController::setRandomIntervalEnabled(int profileId, bool enabled)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;

    profile->setRandomIntervalEnabled(enabled);
    scheduleNextClick(profile);

    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {RandomIntervalEnabledRole});
}

void AutoClickerController::setMaxIntervalSeconds(int profileId, double intervalSeconds)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;

    profile->setMaxIntervalSeconds(intervalSeconds);
    scheduleNextClick(profile);

    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {MaxIntervalSecondsRole});
}

void AutoClickerController::setMode(int profileId, int mode)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;

    stopProfile(profile);
    profile->setMode(mode);
    
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {ModeRole});
}

void AutoClickerController::setClickMethod(int profileId, int method)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile || method < ClickProfile::AnyWindow || method > ClickProfile::PostMessageWindow
        || method == profile->clickMethod) return;

    stopProfile(profile);
    profile->clickMethod = static_cast<ClickProfile::ClickMethod>(method);
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {ClickMethodRole});
}

void AutoClickerController::toggleProfile(int profileId) {
    ClickProfile* profile = findProfile(profileId);
    if (!profile || profile->mode() == ClickProfile::Hold) return;

    if (profile->isActive()) {
        stopProfile(profile);
    } else {
        startProfile(profile);
    }
}

void AutoClickerController::stopAll()
{
    m_keyBinder->cancelPendingPresses();
    for (auto* profile : std::as_const(m_profiles))
        if (profile->isActive()) stopProfile(profile);
}

void AutoClickerController::onTargetButtonDetected(int profileId, int keyCode, const QString& keyName)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;
    
    profile->setTargetButton(keyName);
    profile->setTargetButtonCode(keyCode);
    
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {TargetButtonRole, TargetButtonCodeRole});
    
    stopListening();
}

void AutoClickerController::onKeybindDetected(int profileId, int keyCode, const QString& keyName)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;
    
    if (!m_keyBinder->registerHotkey(profileId, keyCode)) {
        stopListening();
        emit keybindConflict(m_profiles.indexOf(findProfile(m_keyBinder->owner(keyCode))) + 1);
        return;
    }
    
    profile->setKeybind(keyName);
    profile->setKeybindCode(keyCode);
    
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {KeybindRole, KeybindCodeRole});
    
    stopListening();
}

void AutoClickerController::onWindowPickRequested(int profileId)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile || !isPickingWindow()) return;

    const auto target = Clicker::windowTargetAtCursor();
    if (!target.window) {
        stopListening();
        emit windowPickFailed();
        return;
    }

    profile->targetWindow = target;
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {TargetWindowTitleRole});
    stopListening();
}

void AutoClickerController::onHotkeyPressed(int profileId) {
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;
    
    if (profile->mode() == ClickProfile::Toggle) {
        // Toggle mode: press once to start, press again to stop
        toggleProfile(profileId);
    } else {
        startProfile(profile);
    }
}

void AutoClickerController::startProfile(ClickProfile* profile)
{
    if (profile->isActive() || !prepareStart(profile)) return;
    profile->setIsActive(true);
    profile->deliveryStatus = ClickProfile::Ready;
    const auto idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {IsActiveRole, DeliveryStatusRole});
    if (profile->mode() == ClickProfile::Hold) runClick(profile);
    else scheduleNextClick(profile);
}

void AutoClickerController::onHotkeyReleased(int profileId)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;
    
    if (profile->mode() == ClickProfile::Hold && profile->isActive()) {
        stopProfile(profile);
    }
}

ClickProfile* AutoClickerController::findProfile(int profileId)
{
    for (ClickProfile* profile : m_profiles) {
        if (profile->id() == profileId) {
            return profile;
        }
    }
    return nullptr;
}

ClickProfile* AutoClickerController::appendProfile()
{
    auto* profile = new ClickProfile(m_nextProfileId++, this);
    m_profiles.append(profile);
    connect(&profile->clicker, &Clicker::releaseFailed, this, [this, profile] {
        stopProfile(profile, ClickProfile::InputFailed);
    });
    connect(&profile->clickTimer, &QTimer::timeout, this, [this, profile] { runClick(profile); });
    return profile;
}

bool AutoClickerController::prepareStart(ClickProfile* profile)
{
    if (profile->targetButtonCode() <= 0) return false;
    if (profile->clickMethod == ClickProfile::AnyWindow) return true;
    if (profile->targetWindow.title.isEmpty()) return false;

    // Resolve on activation so the target app can start after AutoClicker.
    const auto previousTitle = profile->targetWindow.title;
    if (Clicker::resolveWindow(profile->targetWindow, profile->clickMethod == ClickProfile::PostMessageWindow)) {
        if (profile->targetWindow.title != previousTitle) {
            const auto idx = index(m_profiles.indexOf(profile));
            emit dataChanged(idx, idx, {TargetWindowTitleRole});
        }
        return true;
    }
    stopProfile(profile, ClickProfile::WindowUnavailable);
    return false;
}

void AutoClickerController::stopProfile(ClickProfile* profile, ClickProfile::DeliveryStatus status)
{
    profile->clickTimer.stop();
    if (!profile->clicker.releaseMouse()) status = ClickProfile::InputFailed;
    if (profile->isActive() || profile->deliveryStatus != status) {
        profile->setIsActive(false);
        profile->deliveryStatus = status;
        QModelIndex idx = index(m_profiles.indexOf(profile));
        emit dataChanged(idx, idx, {IsActiveRole, DeliveryStatusRole});
    }
}

void AutoClickerController::runClick(ClickProfile* profile)
{
    if (!profile->isActive()) return;

    const auto result = profile->clickMethod == ClickProfile::PostMessageWindow
        ? profile->clicker.postClick(profile->targetButtonCode(), profile->targetWindow)
        : profile->clicker.performClick(profile->targetButtonCode(),
            profile->clickMethod == ClickProfile::SendInputWindow ? &profile->targetWindow : nullptr);

    switch (result) {
    case Clicker::ClickResult::TargetUnavailable:
        stopProfile(profile, ClickProfile::WindowUnavailable);
        return;
    case Clicker::ClickResult::Failed:
        stopProfile(profile, ClickProfile::InputFailed);
        return;
    case Clicker::ClickResult::WaitingForWindow:
    case Clicker::ClickResult::Sent:
        const auto status = result == Clicker::ClickResult::Sent
            ? ClickProfile::Ready : ClickProfile::WaitingForWindow;
        if (profile->deliveryStatus != status) {
            profile->deliveryStatus = status;
            QModelIndex idx = index(m_profiles.indexOf(profile));
            emit dataChanged(idx, idx, {DeliveryStatusRole});
        }
        break;
    }
    scheduleNextClick(profile);
}

int AutoClickerController::intervalForProfile(const ClickProfile* profile) const
{
    double seconds = profile->intervalSeconds();
    if (profile->randomIntervalEnabled())
        seconds += QRandomGenerator::global()->generateDouble() * (profile->maxIntervalSeconds() - seconds);
    return qRound(seconds * 1000.0);
}

void AutoClickerController::scheduleNextClick(ClickProfile* profile)
{
    if (!profile->isActive()) return;
    const bool waiting = profile->deliveryStatus == ClickProfile::WaitingForWindow;
    const int interval = waiting ? qMin(50, qRound(profile->intervalSeconds() * 1000.0))
                                 : intervalForProfile(profile);
    // Keep fixed intervals on a repeating clock instead of adding delivery time
    // to every period. Qt emits only one timeout when multiple periods elapse.
    auto& timer = profile->clickTimer;
    timer.setSingleShot(!waiting && profile->randomIntervalEnabled());
    if (!timer.isActive() || timer.interval() != interval)
        timer.start(interval);
}

void AutoClickerController::saveProfiles()
{
    QSettings settings;
    settings.beginWriteArray("Profiles");
    for (int i = 0; i < m_profiles.size(); ++i) {
        settings.setArrayIndex(i);
        ClickProfile* p = m_profiles[i];
        settings.setValue("targetButton", p->targetButton());
        settings.setValue("targetButtonCode", p->targetButtonCode());
        settings.setValue("keybind", p->keybind());
        settings.setValue("keybindCode", p->keybindCode());
        settings.setValue("frequency", p->intervalSeconds());
        settings.setValue("randomFrequencyEnabled", p->randomIntervalEnabled());
        settings.setValue("maxFrequency", p->maxIntervalSeconds());
        settings.setValue("mode", p->mode());
        settings.setValue("clickMethod", p->clickMethod);
        const auto& target = p->targetWindow;
        if (target.title.isEmpty()) {
            settings.remove("windowTarget");
        } else {
            settings.setValue("windowTarget", QVariantMap{
                {"title", target.title},
                {"executable", target.executable},
                {"windowClass", target.windowClass},
                {"receiverClass", target.receiverClass},
                {"controlId", target.controlId},
                {"point", QPoint(target.clientPoint.x, target.clientPoint.y)}
            });
        }
    }
    settings.endArray();
    settings.setValue("nextProfileId", m_nextProfileId);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        qWarning() << "Could not save click profiles:" << settings.status();
    }
}

void AutoClickerController::loadProfiles()
{
    QSettings settings;
    int size = settings.beginReadArray("Profiles");
    
    if (size > 0) {
        beginInsertRows(QModelIndex(), 0, size - 1);
        for (int i = 0; i < size; ++i) {
            settings.setArrayIndex(i);
            ClickProfile* p = appendProfile();
            p->setTargetButton(settings.value("targetButton", "").toString());
            p->setTargetButtonCode(settings.value("targetButtonCode", 0).toInt());
            p->setKeybind(settings.value("keybind", "").toString());
            p->setKeybindCode(settings.value("keybindCode", 0).toInt());
            p->setIntervalSeconds(settings.value("frequency", 1.0).toDouble());
            p->setRandomIntervalEnabled(settings.value("randomFrequencyEnabled", false).toBool());
            p->setMaxIntervalSeconds(settings.value("maxFrequency", 1.0).toDouble());
            p->setMode(settings.value("mode", ClickProfile::Toggle).toInt());
            const int method = settings.value("clickMethod", ClickProfile::AnyWindow).toInt();
            if (method >= ClickProfile::AnyWindow && method <= ClickProfile::PostMessageWindow) {
                p->clickMethod = static_cast<ClickProfile::ClickMethod>(method);
            }
            const auto saved = settings.value("windowTarget").toMap();
            if (saved.contains("receiverClass") && saved.contains("controlId")
                && saved.value("point").canConvert<QPoint>()) {
                auto& target = p->targetWindow;
                target.title = saved.value("title").toString();
                target.executable = saved.value("executable").toString();
                target.windowClass = saved.value("windowClass").toString();
                target.receiverClass = saved.value("receiverClass").toString();
                target.controlId = saved.value("controlId").toInt();
                const QPoint point = saved.value("point").toPoint();
                target.clientPoint = {point.x(), point.y()};
            }
            
            if (p->keybindCode() > 0 && !m_keyBinder->registerHotkey(p->id(), p->keybindCode())) {
                p->setKeybindCode(0);
                p->setKeybind({});
            }
        }
        endInsertRows();
        emit profileCountChanged();
    }
    settings.endArray();
    
    if (settings.contains("nextProfileId")) {
        m_nextProfileId = qMax(m_nextProfileId, settings.value("nextProfileId").toInt());
    }
}
