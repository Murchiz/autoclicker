#pragma once

#include <QObject>
#include <QTimer>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include "clicker.h"

class ClickProfile : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Cannot create ClickProfile in QML")
    Q_PROPERTY(int id READ id CONSTANT)
    Q_PROPERTY(QString targetButton READ targetButton WRITE setTargetButton NOTIFY targetButtonChanged)
    Q_PROPERTY(int targetButtonCode READ targetButtonCode WRITE setTargetButtonCode NOTIFY targetButtonChanged)
    Q_PROPERTY(QString keybind READ keybind WRITE setKeybind NOTIFY keybindChanged)
    Q_PROPERTY(int keybindCode READ keybindCode WRITE setKeybindCode NOTIFY keybindChanged)
    Q_PROPERTY(double intervalSeconds READ intervalSeconds WRITE setIntervalSeconds NOTIFY intervalSecondsChanged)
    Q_PROPERTY(bool randomIntervalEnabled READ randomIntervalEnabled WRITE setRandomIntervalEnabled NOTIFY randomIntervalEnabledChanged)
    Q_PROPERTY(double maxIntervalSeconds READ maxIntervalSeconds WRITE setMaxIntervalSeconds NOTIFY maxIntervalSecondsChanged)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(bool isActive READ isActive WRITE setIsActive NOTIFY isActiveChanged)

public:
    enum ClickMode {
        Toggle = 0,
        Hold = 1
    };
    Q_ENUM(ClickMode)

    enum ClickMethod { AnyWindow, SendInputWindow, PostMessageWindow };
    Q_ENUM(ClickMethod)

    enum DeliveryStatus { Ready, WaitingForWindow, InputFailed, WindowUnavailable };
    Q_ENUM(DeliveryStatus)

    explicit ClickProfile(int id, QObject* parent = nullptr);
    ~ClickProfile() override = default;

    int id() const;
    
    QString targetButton() const;
    void setTargetButton(const QString& button);
    
    int targetButtonCode() const;
    void setTargetButtonCode(int code);
    
    QString keybind() const;
    void setKeybind(const QString& key);
    
    int keybindCode() const;
    void setKeybindCode(int code);
    
    double intervalSeconds() const;
    void setIntervalSeconds(double freq);

    bool randomIntervalEnabled() const;
    void setRandomIntervalEnabled(bool enabled);

    double maxIntervalSeconds() const;
    void setMaxIntervalSeconds(double freq);
    
    int mode() const;
    void setMode(int newMode);
    
    bool isActive() const;
    void setIsActive(bool active);

    ClickMethod clickMethod = AnyWindow;
    DeliveryStatus deliveryStatus = Ready;
    Clicker::WindowTarget targetWindow;
    Clicker clicker;
    QTimer clickTimer;

signals:
    void targetButtonChanged();
    void keybindChanged();
    void intervalSecondsChanged();
    void randomIntervalEnabledChanged();
    void maxIntervalSecondsChanged();
    void modeChanged();
    void isActiveChanged();

private:
    int m_id;
    QString m_targetButton;
    int m_targetButtonCode = 0;
    QString m_keybind;
    int m_keybindCode = 0;
    double m_intervalSeconds = 1.0;
    bool m_randomIntervalEnabled = false;
    double m_maxIntervalSeconds = 1.0;
    int m_mode = Toggle;
    bool m_isActive = false;
};
