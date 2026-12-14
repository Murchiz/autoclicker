#include "autoclickercontroller.h"
#include <QDebug>
#include <QPoint>
#include <QSettings>

AutoClickerController::AutoClickerController(QObject* parent)
    : QAbstractListModel(parent)
    , m_clicker(new Clicker(this))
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

    // Persist edits from the model used by QML, not a shutdown snapshot that
    // can overwrite newer settings or be skipped when the process exits.
    connect(this, &AutoClickerController::profileCountChanged, this, &AutoClickerController::saveProfiles);
    connect(this, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
        for (int role : roles) {
            if (role != IsActiveRole && role != DeliveryStatusRole) {
                saveProfiles();
                break;
            }
        }
    });
}

AutoClickerController::~AutoClickerController()
{
    qDeleteAll(m_profiles);
    qDeleteAll(m_timers);
}

int AutoClickerController::rowCount(const QModelIndex& parent) const
{
    Q_UNUSED(parent)
    return m_profiles.size();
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
    case FrequencyRole:
        return profile->frequency();
    case RandomFrequencyEnabledRole:
        return profile->randomFrequencyEnabled();
    case MaxFrequencyRole:
        return profile->maxFrequency();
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
    roles[FrequencyRole] = "frequency";
    roles[RandomFrequencyEnabledRole] = "randomFrequencyEnabled";
    roles[MaxFrequencyRole] = "maxFrequency";
    roles[ModeRole] = "mode";
    roles[IsActiveRole] = "isActive";
    roles[ClickMethodRole] = "clickMethod";
    roles[TargetWindowTitleRole] = "targetWindowTitle";
    roles[DeliveryStatusRole] = "deliveryStatus";
    return roles;
}

void AutoClickerController::addProfile()
{
    beginInsertRows(QModelIndex(), m_profiles.size(), m_profiles.size());
    
    ClickProfile* profile = new ClickProfile(m_nextProfileId++, this);
    m_profiles.append(profile);
    createClickTimer(profile);
    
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

    // Stop and remove timer
    if (m_timers.contains(profileId)) {
        m_timers[profileId]->stop();
        delete m_timers.take(profileId);
    }
    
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

    stopProfile(profile);
    startListening(profileId, KeyBinder::ListeningMode::Window);
}

void AutoClickerController::startListening(int profileId, KeyBinder::ListeningMode mode)
{
    if (!findProfile(profileId)) return;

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

void AutoClickerController::setFrequency(int profileId, double frequency)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;
    
    profile->setFrequency(frequency);
    if (profile->maxFrequency() < frequency) {
        profile->setMaxFrequency(frequency);
    }
    
    // Update timer interval if active
    if (m_timers.contains(profileId) && profile->isActive()) {
        scheduleNextClick(profile);
    }
    
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {FrequencyRole, MaxFrequencyRole});
}

void AutoClickerController::setRandomFrequencyEnabled(int profileId, bool enabled)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;

    profile->setRandomFrequencyEnabled(enabled);

    if (m_timers.contains(profileId) && profile->isActive()) {
        scheduleNextClick(profile);
    }

    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {RandomFrequencyEnabledRole});
}

void AutoClickerController::setMaxFrequency(int profileId, double frequency)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile) return;

    const double normalized = frequency < profile->frequency()
        ? profile->frequency()
        : frequency;
    profile->setMaxFrequency(normalized);

    if (m_timers.contains(profileId) && profile->isActive()) {
        scheduleNextClick(profile);
    }

    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {MaxFrequencyRole});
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
    } else if (prepareStart(profile)) {
        profile->setIsActive(true);
        profile->deliveryStatus = ClickProfile::Ready;
        scheduleNextClick(profile);
        QModelIndex idx = index(m_profiles.indexOf(profile));
        emit dataChanged(idx, idx, {IsActiveRole, DeliveryStatusRole});
    }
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
    
    // Unregister old hotkey if exists
    m_keyBinder->unregisterHotkey(profileId);
    
    profile->setKeybind(keyName);
    profile->setKeybindCode(keyCode);
    
    // Register new hotkey
    m_keyBinder->registerHotkey(profileId, keyCode);
    
    QModelIndex idx = index(m_profiles.indexOf(profile));
    emit dataChanged(idx, idx, {KeybindRole, KeybindCodeRole});
    
    stopListening();
}

void AutoClickerController::onWindowPickRequested(int profileId)
{
    ClickProfile* profile = findProfile(profileId);
    if (!profile || !isPickingWindow()) return;

    const auto target = Clicker::windowTargetAtCursor();
    if (!target.window) return;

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
    } else if (!profile->isActive() && prepareStart(profile)) {
        profile->setIsActive(true);
        profile->deliveryStatus = ClickProfile::Ready;
        QModelIndex idx = index(m_profiles.indexOf(profile));
        emit dataChanged(idx, idx, {IsActiveRole, DeliveryStatusRole});
        runClick(profile);
    }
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

void AutoClickerController::createClickTimer(ClickProfile* profile)
{
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    m_timers[profile->id()] = timer;
    connect(timer, &QTimer::timeout, this, [this, profile] { runClick(profile); });
}

bool AutoClickerController::prepareStart(ClickProfile* profile)
{
    if (profile->targetButtonCode() <= 0) return false;
    if (profile->clickMethod == ClickProfile::AnyWindow) return true;
    if (profile->targetWindow.title.isEmpty()) return false;

    // Resolve on activation so the target app can start after AutoClicker.
    if (Clicker::resolveWindow(profile->targetWindow, profile->clickMethod == ClickProfile::PostMessageWindow)) {
        return true;
    }
    stopProfile(profile, ClickProfile::WindowUnavailable);
    return false;
}

void AutoClickerController::stopProfile(ClickProfile* profile, ClickProfile::DeliveryStatus status)
{
    m_timers[profile->id()]->stop();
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
        ? m_clicker->postClick(profile->targetButtonCode(), profile->targetWindow)
        : m_clicker->performClick(profile->targetButtonCode(),
            profile->clickMethod == ClickProfile::SendInputWindow ? &profile->targetWindow : nullptr);

    switch (result) {
    case Clicker::ClickResult::TargetUnavailable:
        profile->targetWindow.window = profile->targetWindow.receiver = nullptr;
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
    if (!profile) {
        return 10;
    }

    double minFrequency = profile->frequency();
    double maxFrequency = profile->randomFrequencyEnabled()
        ? qMax(profile->frequency(), profile->maxFrequency())
        : profile->frequency();

    double selectedFrequency = minFrequency;
    if (profile->randomFrequencyEnabled() && !qFuzzyCompare(minFrequency, maxFrequency)) {
        const double span = maxFrequency - minFrequency;
        selectedFrequency = minFrequency + (QRandomGenerator::global()->generateDouble() * span);
    }

    return qMax(10, static_cast<int>(selectedFrequency * 1000.0));
}

void AutoClickerController::scheduleNextClick(ClickProfile* profile)
{
    if (!profile || !profile->isActive() || !m_timers.contains(profile->id())) {
        return;
    }

    QTimer* timer = m_timers[profile->id()];
    // Retry a blocked click promptly, without accumulating missed clicks.
    timer->start(profile->deliveryStatus == ClickProfile::WaitingForWindow
        ? 50 : intervalForProfile(profile));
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
        settings.setValue("frequency", p->frequency());
        settings.setValue("randomFrequencyEnabled", p->randomFrequencyEnabled());
        settings.setValue("maxFrequency", p->maxFrequency());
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
            ClickProfile* p = new ClickProfile(m_nextProfileId++, this);
            p->setTargetButton(settings.value("targetButton", "").toString());
            p->setTargetButtonCode(settings.value("targetButtonCode", 0).toInt());
            p->setKeybind(settings.value("keybind", "").toString());
            p->setKeybindCode(settings.value("keybindCode", 0).toInt());
            p->setFrequency(settings.value("frequency", 1.0).toDouble());
            p->setRandomFrequencyEnabled(settings.value("randomFrequencyEnabled", false).toBool());
            p->setMaxFrequency(settings.value("maxFrequency", 1.0).toDouble());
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
            
            m_profiles.append(p);
            
            if (p->keybindCode() > 0) {
                m_keyBinder->registerHotkey(p->id(), p->keybindCode());
            }

            createClickTimer(p);
        }
        endInsertRows();
        emit profileCountChanged();
    }
    settings.endArray();
    
    if (settings.contains("nextProfileId")) {
        m_nextProfileId = qMax(m_nextProfileId, settings.value("nextProfileId").toInt());
    }
}
