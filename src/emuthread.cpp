#include "emuthread.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include "mainwindow.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#endif

EmuThread::EmuThread(QObject *parent) : QThread(parent) {}

EmuThread::~EmuThread()
{
    requestQuit();
    if (!wait(3000)) {
        terminate();
        wait();
    }
}

void EmuThread::requestStart(const QString &path)
{
    QMutexLocker g(&m);
    pendingPath = path;
}
void EmuThread::requestStop()
{
    QMutexLocker g(&m);
    wantStop = true;
}
void EmuThread::requestQuit()
{
    QMutexLocker g(&m);
    quitting = true;
}
void EmuThread::setKeys(unsigned mask)
{
    QMutexLocker g(&m);
    keys = mask;
    keyLatch |= mask;
}
void EmuThread::pushTouch(int x, int y, int state)
{
    QMutexLocker g(&m);

    if (state == 1 || touches.size() < 64)
        touches.append({x, y, state});
}
void EmuThread::setFps(int v)
{
    QMutexLocker g(&m);
    fps = qBound(1, v, 240);
}

void EmuThread::replyInput(int id, bool ok, const QString &text)
{
    QMutexLocker g(&m);
    if (id != session)
        return;
    hasReply = true;
    replyOk = ok;
    replyText = text;
}

void EmuThread::setPaused(bool on)
{
    QMutexLocker g(&m);
    paused = on;
}

void EmuThread::cheat(const QString &command)
{
    QMutexLocker g(&m);
    cheats.append(command);
}

void EmuThread::run()
{
    core.setTracer(&MainWindow::trace);
    MainWindow::trace(QStringLiteral("[emu] 线程启动"));
    if (!core.load()) {
        emit logLine(core.errorString());
        return;
    }
    emit logLine(QStringLiteral("核心已加载（ABI %1）").arg(core.abiVersion()));

#ifdef Q_OS_WIN
    timeBeginPeriod(1);
#endif
    QElapsedTimer clock;
    clock.start();
    double nextAt = 0;
    int frames = 0;
    qint64 mark = clock.elapsed();
    QString title;

    forever {
        QString toStart;
        bool doStop = false, doQuit = false;
        int curFps;
        unsigned curKeys;
        QVector<std::array<int, 3>> ts;
        bool reply = false, ok = false;
        QString text;
        int id;
        bool hold;
        QStringList commands;
        {
            QMutexLocker g(&m);
            toStart = pendingPath;
            pendingPath.clear();
            doStop = wantStop;
            wantStop = false;
            doQuit = quitting;
            curFps = fps;
            if (doStop || !toStart.isEmpty()) {
                ++session;
                hasReply = false;
                keyLatch = 0;
                touches.clear();
                cheats.clear();
                paused = false;
            }
            id = session;
            hold = paused;
            commands.swap(cheats);
        }
        if (doQuit)
            break;
        if (doStop) {
            core.close();
            emit audioEvent(QStringLiteral("{\"kind\":\"audio\",\"op\":\"stop\"}"));
            emit statusChanged(QStringLiteral("已停止"), 0, 0);
        }
        if (!toStart.isEmpty()) {
            MainWindow::trace(QStringLiteral("[emu] 准备打开 %1").arg(toStart));
            emit audioEvent(QStringLiteral("{\"kind\":\"audio\",\"op\":\"reset\"}"));
            if (core.open(toStart)) {
                title = QFileInfo(toStart).fileName();
                const QSize s = core.size();
                emit statusChanged(title, s.width(), s.height());
                frames = 0;
                mark = clock.elapsed();
                nextAt = clock.elapsed();
            } else {
                emit logLine(core.errorString());
                emit statusChanged(core.errorString(), 0, 0);
            }
        }

        if (!core.booted()) {
            msleep(20);
            continue;
        }
        for (const QString &c : std::as_const(commands))
            emit cheatReady(core.cheat(c));
        if (hold) {
            msleep(5);
            nextAt = clock.elapsed();
            mark = clock.elapsed();
            frames = 0;
            continue;
        }

        const double now = clock.nsecsElapsed() / 1e6;
        if (now < nextAt) {
            msleep(qBound(1, int(nextAt - now), 5));
            continue;
        }
        nextAt += 1000.0 / curFps;
        if (now - nextAt > 2000.0 / curFps)
            nextAt = now;

        {
            QMutexLocker g(&m);
            ts.swap(touches);
            curKeys = keys | keyLatch;
            keyLatch = 0;
            reply = hasReply;
            ok = replyOk;
            text = replyText;
            hasReply = false;
        }
        if (reply)
            core.inputReply(ok, text);
        core.setKeys(curKeys);
        for (const auto &t : ts) {

            if (t[2] >= 10)
                core.softKey(t[2] - 10);
            else
                core.setTouch(t[0], t[1], t[2]);
        }

        const QByteArray px = core.step();
        const QSize s = core.size();
        if (s.width() > 0 && px.size() == qsizetype(s.width()) * s.height() * 2) {

            QImage img((const uchar *)px.constData(), s.width(), s.height(),
                       s.width() * 2, QImage::Format_RGB16);
            emit frameReady(img.copy());
        }

        bool bye = false;
        for (const QString &e : core.takeEvents()) {

            if (e.contains(QStringLiteral("\"kind\":\"exit\"")))
                bye = true;
            else if (e.startsWith(QStringLiteral("{\"kind\":\"input\"")))
                emit inputRequested(id, e);
            else if (e.contains(QStringLiteral("\"kind\":\"log\"")))
                emit logLine(QJsonDocument::fromJson(e.toUtf8())
                                 .object()
                                 .value(QStringLiteral("text"))
                                 .toString());
            else if (e.contains(QStringLiteral("\"kind\":\"audio\"")))
                emit audioEvent(e);
        }
        if (bye) {
            core.close();
            emit moduleExited();
            continue;
        }

        ++frames;
        const qint64 el = clock.elapsed() - mark;
        if (el >= 1000) {
            emit fpsMeasured(frames * 1000.0 / el);
            frames = 0;
            mark = clock.elapsed();
        }
    }
    core.close();
#ifdef Q_OS_WIN
    timeEndPeriod(1);
#endif
}
