#include "clickprofile.h"

ClickProfile::ClickProfile(int id, QObject* parent)
    : QObject(parent)
    , m_id(id)
{
    clickTimer.setSingleShot(true);
    clickTimer.setTimerType(Qt::PreciseTimer);
}

int ClickProfile::id() const
{
    return m_id;
}

QString ClickProfile::targetButton() const
{
    return m_targetButton;
}

void ClickProfile::setTargetButton(const QString& button)
{
    if (m_targetButton != button) {
        m_targetButton = button;
        emit targetButtonChanged();
    }
}

int ClickProfile::targetButtonCode() const
{
    return m_targetButtonCode;
}

void ClickProfile::setTargetButtonCode(int code)
{
    if (m_targetButtonCode != code) {
        m_targetButtonCode = code;
        emit targetButtonChanged();
    }
}

QString ClickProfile::keybind() const
{
    return m_keybind;
}

void ClickProfile::setKeybind(const QString& key)
{
    if (m_keybind != key) {
        m_keybind = key;
        emit keybindChanged();
    }
}

int ClickProfile::keybindCode() const
{
    return m_keybindCode;
}

void ClickProfile::setKeybindCode(int code)
{
    if (m_keybindCode != code) {
        m_keybindCode = code;
        emit keybindChanged();
    }
}

double ClickProfile::intervalSeconds() const
{
    return m_intervalSeconds;
}

void ClickProfile::setIntervalSeconds(double freq)
{
    if (!qIsFinite(freq)) return;
    freq = qBound(0.01, freq, 100.0);
    if (!qFuzzyCompare(m_intervalSeconds, freq)) {
        m_intervalSeconds = freq;
        if (m_maxIntervalSeconds < freq) setMaxIntervalSeconds(freq);
        emit intervalSecondsChanged();
    }
}

bool ClickProfile::randomIntervalEnabled() const
{
    return m_randomIntervalEnabled;
}

void ClickProfile::setRandomIntervalEnabled(bool enabled)
{
    if (m_randomIntervalEnabled != enabled) {
        m_randomIntervalEnabled = enabled;
        emit randomIntervalEnabledChanged();
    }
}

double ClickProfile::maxIntervalSeconds() const
{
    return m_maxIntervalSeconds;
}

void ClickProfile::setMaxIntervalSeconds(double freq)
{
    if (!qIsFinite(freq)) return;
    freq = qBound(m_intervalSeconds, freq, 100.0);
    if (!qFuzzyCompare(m_maxIntervalSeconds, freq)) {
        m_maxIntervalSeconds = freq;
        emit maxIntervalSecondsChanged();
    }
}

int ClickProfile::mode() const
{
    return m_mode;
}

void ClickProfile::setMode(int newMode)
{
    if (newMode != Toggle && newMode != Hold) return;
    if (m_mode != newMode) {
        m_mode = newMode;
        emit modeChanged();
    }
}

bool ClickProfile::isActive() const
{
    return m_isActive;
}

void ClickProfile::setIsActive(bool active)
{
    if (m_isActive != active) {
        m_isActive = active;
        emit isActiveChanged();
    }
}
