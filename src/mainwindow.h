
#pragma once
#include <QHash>
#include <QMainWindow>

#include "audioout.h"
#include "emuthread.h"
#include "keymap.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;
class Keypad;
class ScreenView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:

    explicit MainWindow(const QString &autoStart = QString());

protected:

    bool eventFilter(QObject *obj, QEvent *ev) override;

public:

    static void trace(const QString &msg);

    unsigned keyboardMask() const { return kbMask; }

private:
    void buildUi();
    void refreshLibrary();
    void startModule(const QString &path);
    void stopModule();
    void askFps();
    void applyKeys();
    void releaseKeys();
    void askInput(int id, const QString &json);
    void openCheat();

    EmuThread *emu = nullptr;
    AudioOut *audio = nullptr;

    ScreenView *screen = nullptr;
    Keypad *pad = nullptr;
    QListWidget *library = nullptr;
    QLabel *status = nullptr;
    QLabel *fpsReal = nullptr;
    QPushButton *fpsBtn = nullptr;
    QPushButton *cheatBtn = nullptr;
    QCheckBox *fitWindow = nullptr;
    QSpinBox *scaleBox = nullptr;
    QComboBox *rotateBox = nullptr;
    QComboBox *upscaleBox = nullptr;
    QCheckBox *soundOn = nullptr;
    QSlider *volume = nullptr;
    QPlainTextEdit *log = nullptr;

    KeyMap keymap;
    QHash<quint32, unsigned> held;
    unsigned kbMask = 0;
    unsigned padMask = 0;
    int fpsTarget = 30;
};
