#include <QtTest>
#include <QQmlApplicationEngine>
#include "translationmanager.h"
#include "autoclickercontroller.h"

class ControllerTests : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    static void key(int code, bool down, ULONG_PTR tag = 0)
    {
        KBDLLHOOKSTRUCT info{};
        info.vkCode = code;
        info.dwExtraInfo = tag;
        info.flags = tag ? LLKHF_INJECTED : 0;
        fake::keyboard(HC_ACTION, down ? WM_KEYDOWN : WM_KEYUP, reinterpret_cast<LPARAM>(&info));
    }

    static void bind(AutoClickerController& c, int profile, int code)
    {
        c.startListeningForKeybind(profile);
        key(code, true);
        QCoreApplication::processEvents();
        key(code, false);
        QCoreApplication::processEvents();
    }
private slots:
    void initTestCase()
    {
        QVERIFY(tmp.isValid());
        QCoreApplication::setOrganizationName("ControllerTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, tmp.path());
    }
    void init()
    {
        QSettings().clear();
        fake::calls = fake::posts = 0;
        fake::accepted = 2;
    }

    void conflictsAndRemoval()
    {
        AutoClickerController c;
        QAbstractItemModelTester tester(&c, QAbstractItemModelTester::FailureReportingMode::QtTest);
        c.addProfile();
        c.addProfile();
        bind(c, 1, VK_F6);
        bind(c, 2, VK_F7);
        QSignalSpy conflicts(&c, &AutoClickerController::keybindConflict);
        bind(c, 2, VK_F6);
        QCOMPARE(conflicts.size(), 1);
        QCOMPARE(conflicts.first().first().toInt(), 1);
        auto* binder = c.findChild<KeyBinder*>();
        QCOMPARE(binder->owner(VK_F7), 2);
        c.removeProfile(2);
        QCOMPARE(binder->owner(VK_F6), 1);
        QCOMPARE(binder->owner(VK_F7), -1);
        QVERIFY(!binder->findChild<QTimer*>()->isActive());
    }

    void captureAndCancel()
    {
        AutoClickerController c;
        c.addProfile();
        auto* p = c.findChild<ClickProfile*>();
        c.startListeningForTarget(1);
        key(VK_F6, true, Clicker::inputTag);
        MSLLHOOKSTRUCT mouse{};
        mouse.flags = LLMHF_INJECTED;
        mouse.dwExtraInfo = Clicker::inputTag;
        fake::mouse(HC_ACTION, WM_LBUTTONDOWN, reinterpret_cast<LPARAM>(&mouse));
        QCoreApplication::processEvents();
        QVERIFY(c.isListeningForTarget());
        key(VK_F7, true);
        c.stopListening();
        c.startListeningForTarget(1);
        key(VK_F8, true);
        key(VK_F9, true);
        QCoreApplication::processEvents();
        QCOMPARE(p->targetButtonCode(), VK_F8);
    }

    void holdReleaseAndRebind()
    {
        AutoClickerController c;
        c.addProfile();
        auto* p = c.findChild<ClickProfile*>();
        p->setTargetButtonCode(VK_LBUTTON);
        c.setMode(1, ClickProfile::Hold);
        bind(c, 1, VK_F6);
        key(VK_F6, true);
        key(VK_F6, true);
        key(VK_F6, false);
        QCOMPARE(fake::calls, 0);
        QCoreApplication::processEvents();
        QCOMPARE(fake::calls, 1);
        QVERIFY(!p->isActive());
        key(VK_F6, true);
        QCoreApplication::processEvents();
        QVERIFY(p->isActive());
        c.startListeningForKeybind(1);
        QVERIFY(!p->isActive());
        QVERIFY(!p->clickTimer.isActive());
        key(VK_F6, false);
        c.stopListening();
        key(VK_F6, true);
        c.stopAll();
        QCoreApplication::processEvents();
        QVERIFY(!p->isActive());
    }

    void intervalsAndLifecycle()
    {
        AutoClickerController c;
        c.addProfile();
        auto* p = c.findChild<ClickProfile*>();
        p->setTargetButtonCode(VK_F7);
        c.setIntervalSeconds(1, -1);
        QCOMPARE(p->intervalSeconds(), 0.01);
        c.setIntervalSeconds(1, qQNaN());
        QCOMPARE(p->intervalSeconds(), 0.01);
        c.setIntervalSeconds(1, 150);
        QCOMPARE(p->maxIntervalSeconds(), 100.0);
        c.setMaxIntervalSeconds(1, 0.1);
        QCOMPARE(p->maxIntervalSeconds(), 100.0);
        c.setIntervalSeconds(1, 1.0019);
        c.toggleProfile(1);
        QCOMPARE(p->clickTimer.interval(), 1002);
        QCOMPARE(p->clickTimer.timerType(), Qt::PreciseTimer);
        c.setRandomIntervalEnabled(1, true);
        for (int i = 0; i < 50; ++i) {
            c.setMaxIntervalSeconds(1, 1.5);
            QVERIFY(p->clickTimer.interval() >= 1002 && p->clickTimer.interval() <= 1500);
        }
        c.duplicateProfile(1);
        c.toggleProfile(2);
        c.stopAll();
        for (auto* profile : c.findChildren<ClickProfile*>()) QVERIFY(!profile->clickTimer.isActive());
        c.toggleProfile(1);
        QPointer<ClickProfile> removed(p);
        c.removeProfile(1);
        QVERIFY(removed.isNull());
    }

    void persistence()
    {
        {
            AutoClickerController c;
            c.addProfile();
            bind(c, 1, VK_F6);
            c.setIntervalSeconds(1, 2.5);
            c.duplicateProfile(1);
            QVERIFY(!QSettings().contains("Profiles/size"));
            QTRY_COMPARE(QSettings().value("Profiles/size").toInt(), 2);
            c.setIntervalSeconds(1, 3.5);
        }
        QCOMPARE(QSettings().value("Profiles/1/frequency").toDouble(), 3.5);
        QCOMPARE(QSettings().value("Profiles/2/keybindCode").toInt(), 0);
        QSettings().setValue("Profiles/2/keybindCode", VK_F6);
        AutoClickerController restored;
        QCOMPARE(restored.rowCount(), 2);
        QCOMPARE(restored.data(restored.index(1), AutoClickerController::KeybindCodeRole).toInt(), 0);
        QCOMPARE(restored.findChild<ClickProfile*>()->intervalSeconds(), 3.5);
    }

    void lostWindow()
    {
        AutoClickerController c;
        c.addProfile();
        auto* p = c.findChild<ClickProfile*>();
        p->setTargetButtonCode(VK_F6);
        p->clickMethod = ClickProfile::SendInputWindow;
        p->targetWindow.title = "gone";
        c.toggleProfile(1);
        QCOMPARE(p->deliveryStatus, ClickProfile::WindowUnavailable);
        QVERIFY(!p->isActive());
        QCOMPARE(fake::calls, 0);
    }

    void partialDelivery()
    {
        Clicker clicker;
        fake::accepted = 1;
        QCOMPARE(clicker.performClick(VK_F6), Clicker::ClickResult::Failed);
        QCOMPARE(fake::calls, 2);
        QVERIFY(fake::last.ki.dwFlags & KEYEVENTF_KEYUP);
        QCOMPARE(fake::last.ki.dwExtraInfo, Clicker::inputTag);
        QCOMPARE(clicker.performClick(VK_LBUTTON), Clicker::ClickResult::Failed);
        QVERIFY(fake::last.mi.dwFlags & MOUSEEVENTF_LEFTUP);
        QCOMPARE(fake::last.mi.dwExtraInfo, Clicker::inputTag);
        Clicker::WindowTarget target;
        target.receiver = target.window = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 32, 32,
                                                        nullptr, nullptr, nullptr, nullptr);
        QVERIFY(target.window);
        target.receiverThread = target.windowThread = GetCurrentThreadId();
        target.receiverProcess = target.windowProcess = GetCurrentProcessId();
        const auto result = clicker.postClick(VK_F6, target);
        DestroyWindow(target.window);
        QCOMPARE(result, Clicker::ClickResult::Failed);
        QCOMPARE(fake::posts, 3);
    }

    void profileUi()
    {
        AutoClickerController c;
        TranslationManager translations;
        c.addProfile();
        c.setRandomIntervalEnabled(1, true);
        qmlRegisterSingletonInstance("AutoClicker", 1, 0, "AutoClickerController", &c);
        qmlRegisterSingletonInstance("AutoClicker", 1, 0, "TranslationManager", &translations);
        qmlRegisterUncreatableType<ClickProfile>("AutoClicker", 1, 0, "ClickProfile", "Model only");
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/main.qml")));
        QCOMPARE(engine.rootObjects().size(), 1);
        QCoreApplication::processEvents();
        c.setIntervalSeconds(1, 4.0);
        QCoreApplication::processEvents();
        QCOMPARE(warnings.size(), 0);
    }
};

QTEST_MAIN(ControllerTests)
#include "controller_tests.moc"
