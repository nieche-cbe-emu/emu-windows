
#pragma once
#include <QObject>
#include <QSet>
#include <QString>

class QTimer;

class AudioOut : public QObject {
    Q_OBJECT
public:
    explicit AudioOut(QObject *parent = nullptr);
    ~AudioOut() override;

    void handle(const QString &json);
    void setEnabled(bool on);

    void setVolume(int percent);

    void stop();

    void setHeld(bool on);

    bool isEnabled() const { return on; }

signals:
    void logLine(const QString &line);

private:
    void play(const QString &path, bool loop);
    void silence();
    void pause();
    void resume();
    void poll();
    void halt();

    bool on = true;
    int vol = 70;
    bool looping = false;
    bool opened = false;
    bool paused = false;
    QString curPath;
    QString bgm;
    bool bgmPaused = false;
    bool held = false;

    QSet<QString> logged;
    QTimer *timer = nullptr;
};
