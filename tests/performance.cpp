#include "autoclickercontroller.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSettings>
#include <QTemporaryDir>
#include <cstdio>

static double cpuMs()
{
    FILETIME creation, exit, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user))
        qFatal("GetProcessTimes failed");
    auto ticks = [](FILETIME t) { return (quint64(t.dwHighDateTime) << 32) + t.dwLowDateTime; };
    return (ticks(kernel) + ticks(user)) / 10000.0;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    if (!tmp.isValid()) return 1;
    app.setOrganizationName("Bench");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, tmp.path());
    auto wait = [](int ms) {
        QEventLoop loop;
        QTimer::singleShot(ms, Qt::PreciseTimer, &loop, &QEventLoop::quit);
        loop.exec();
    };
    QElapsedTimer clock;
    int polls = 0;
    puts("scenario,wall_ms,cpu_ms,core_pct,polls,clicks,mean_interval_ms");
    auto measure = [&](const char* name, auto work) {
        polls = fake::calls = 0;
        fake::times.clear();
        const double start = cpuMs();
        clock.start();
        work();
        const double wall = clock.nsecsElapsed() / 1e6;
        const double cpu = cpuMs() - start;
        const auto& times = fake::times;
        const double mean = times.size() > 1
            ? std::chrono::duration<double, std::milli>(times.back() - times.front()).count() / (times.size() - 1) : 0;
        printf("%s,%.3f,%.3f,%.4f,%d,%zu,%.3f\n", name, wall, cpu, cpu * 100 / wall, polls, times.size(), mean);
    };
    {
        AutoClickerController c;
        auto* timer = c.findChild<KeyBinder*>()->findChild<QTimer*>();
        QObject::connect(timer, &QTimer::timeout, [&] { ++polls; });
        wait(300);
        measure("idle", [&] { wait(10000); });
        for (int i = 0; i < 10; ++i) c.addProfile();
        wait(350);
        auto* p = c.findChild<ClickProfile*>();
        p->setTargetButtonCode(VK_F6);
        auto set = [&](double seconds) {
#ifdef BASELINE
            c.setFrequency(p->id(), seconds);
#else
            c.setIntervalSeconds(p->id(), seconds);
#endif
        };
        set(0.01);
        wait(350);
        c.toggleProfile(p->id());
        measure("active_10ms", [&] { wait(5000); });
        c.toggleProfile(p->id());
        if (!fake::calls) return 2;
        p->setTargetButtonCode(VK_LBUTTON);
        c.toggleProfile(p->id());
        measure("mouse_10ms", [&] { wait(5000); });
        c.toggleProfile(p->id());
        if (fake::times.empty()) return 2;
#ifndef BASELINE
        if (fake::calls != 2 * fake::times.size()) qFatal("Unbalanced mouse input");
#endif
        c.removeProfile(p->id());
        c.addProfile();
    }
    // Include the final synchronous flush in both revisions.
    measure("200_edits", [&] {
        AutoClickerController c;
        if (c.rowCount() != 10) qFatal("Profile setup failed");
        for (int i = 0; i < 200; ++i)
#ifdef BASELINE
            c.setRandomFrequencyEnabled(1, i % 2 == 0);
#else
            c.setRandomIntervalEnabled(1, i % 2 == 0);
#endif
    });
    return 0;
}
