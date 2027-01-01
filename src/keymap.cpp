#include "keymap.h"

#include <QApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QVBoxLayout>
#include <algorithm>

namespace {
constexpr unsigned bit(int n) { return 1u << n; }

QSettings settings() { return QSettings(QStringLiteral("nieche"), QStringLiteral("emu")); }

QString slot(const PhoneKey &k) { return QStringLiteral("keys/%1").arg(QLatin1String(k.id)); }

QString keyName(int key)
{
    switch (key) {
    case Qt::Key_Up: return QStringLiteral("↑");
    case Qt::Key_Down: return QStringLiteral("↓");
    case Qt::Key_Left: return QStringLiteral("←");
    case Qt::Key_Right: return QStringLiteral("→");
    case Qt::Key_Space: return QStringLiteral("空格");
    case Qt::Key_Return: return QStringLiteral("回车");
    case Qt::Key_Enter: return QStringLiteral("小键盘回车");
    case Qt::Key_Shift: return QStringLiteral("Shift");
    case Qt::Key_CapsLock: return QStringLiteral("Caps Lock");
    }
    return QKeySequence(key).toString(QKeySequence::NativeText);
}
}

const QList<PhoneKey> &phoneKeys()
{
    static const QList<PhoneKey> all = {
        {"up", "▲", bit(17) | bit(2), -1, {Qt::Key_W, Qt::Key_Up}},
        {"down", "▼", bit(18) | bit(8), -1, {Qt::Key_S, Qt::Key_Down}},
        {"left", "◀", bit(15) | bit(4), -1, {Qt::Key_A, Qt::Key_Left}},
        {"right", "▶", bit(16) | bit(6), -1, {Qt::Key_D, Qt::Key_Right}},
        {"ok", "OK", bit(14) | bit(5), -1, {Qt::Key_J, Qt::Key_Space, Qt::Key_Return, Qt::Key_Enter}},
        {"lsk", "左软键", bit(12), -1, {Qt::Key_K}},
        {"rsk", "右软键", 0, 1, {Qt::Key_L}},
        {"call", "呼叫", bit(31), -1, {Qt::Key_U}},
        {"end", "挂断", bit(13), -1, {Qt::Key_Escape}},
        {"k1", "1", bit(1), -1, {Qt::Key_1}},
        {"k2", "2", bit(2), -1, {Qt::Key_2}},
        {"k3", "3", bit(3), -1, {Qt::Key_3}},
        {"k4", "4", bit(4), -1, {Qt::Key_4}},
        {"k5", "5", bit(5), -1, {Qt::Key_5}},
        {"k6", "6", bit(6), -1, {Qt::Key_6}},
        {"k7", "7", bit(7), -1, {Qt::Key_7}},
        {"k8", "8", bit(8), -1, {Qt::Key_8}},
        {"k9", "9", bit(9), -1, {Qt::Key_9}},
        {"star", "✱", bit(11), -1, {Qt::Key_Minus}},
        {"k0", "0", bit(0), -1, {Qt::Key_0}},
        {"pound", "#", bit(10), -1, {Qt::Key_Equal}},
    };
    return all;
}

const PhoneKey &phoneKey(const char *id)
{
    for (const PhoneKey &k : phoneKeys())
        if (!qstrcmp(k.id, id))
            return k;
    return phoneKeys().first();
}

KeyMap::KeyMap()
{
    const QSettings s = settings();
    const auto &all = phoneKeys();
    for (bool saved : {false, true}) {
        for (int i = 0; i < all.size(); i++) {
            if (s.contains(slot(all[i])) != saved)
                continue;
            if (!saved) {
                for (int key : all[i].keys)
                    map.insert(key, i);
                continue;
            }
            for (const QString &t : s.value(slot(all[i])).toString().split(u',', Qt::SkipEmptyParts))
                if (const int key = t.toInt())
                    map.insert(key, i);
        }
    }
}

const PhoneKey *KeyMap::find(int key) const
{
    const auto it = map.constFind(key);
    return it == map.cend() ? nullptr : &phoneKeys()[*it];
}

QList<int> KeyMap::keysOf(int index) const { return map.keys(index); }

void KeyMap::bind(int key, int index)
{
    map.insert(key, index);
    save();
}

void KeyMap::clear(int index)
{
    map.removeIf([index](QMap<int, int>::iterator it) { return *it == index; });
    save();
}

void KeyMap::reset()
{
    map.clear();
    const auto &all = phoneKeys();
    for (int i = 0; i < all.size(); i++)
        for (int key : all[i].keys)
            map.insert(key, i);
    save();
}

void KeyMap::save() const
{
    QSettings s = settings();
    const auto &all = phoneKeys();
    for (int i = 0; i < all.size(); i++) {
        QList<int> now = keysOf(i), usual = all[i].keys;
        std::sort(usual.begin(), usual.end());
        if (now == usual) {
            s.remove(slot(all[i]));
            continue;
        }
        QStringList t;
        for (int key : now)
            t << QString::number(key);
        s.setValue(slot(all[i]), t.join(u','));
    }
}

KeyMapDialog::KeyMapDialog(KeyMap &m, QWidget *parent) : QDialog(parent), map(m)
{
    setWindowTitle(QStringLiteral("键位"));
    auto *box = new QVBoxLayout(this);
    auto *hint = new QLabel(QStringLiteral("点「录制」再按一下想用的键，一个手机键可以绑多个。Esc 放弃录制。"));
    hint->setWordWrap(true);
    box->addWidget(hint);

    auto *rows = new QWidget;
    auto *grid = new QGridLayout(rows);
    grid->setColumnStretch(1, 1);
    const auto &all = phoneKeys();
    for (int i = 0; i < all.size(); i++) {
        grid->addWidget(new QLabel(QString::fromUtf8(all[i].label)), i, 0);
        bound << new QLabel;
        grid->addWidget(bound[i], i, 1);
        recordButtons << new QPushButton;
        connect(recordButtons[i], &QPushButton::clicked, this,
                [this, i] { record(recording == i ? -1 : i); });
        grid->addWidget(recordButtons[i], i, 2);
        clearButtons << new QPushButton(QStringLiteral("清空"));
        connect(clearButtons[i], &QPushButton::clicked, this, [this, i] {
            map.clear(i);
            record(-1);
        });
        grid->addWidget(clearButtons[i], i, 3);
    }
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(rows);
    box->addWidget(scroll, 1);

    auto *foot = new QHBoxLayout;
    auto *reset = new QPushButton(QStringLiteral("恢复默认"));
    connect(reset, &QPushButton::clicked, this, [this] {
        map.reset();
        record(-1);
    });
    auto *done = new QPushButton(QStringLiteral("完成"));
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    foot->addWidget(reset);
    foot->addStretch(1);
    foot->addWidget(done);
    box->addLayout(foot);
    for (QPushButton *b : findChildren<QPushButton *>())
        b->setAutoDefault(false);

    resize(440, 560);
    refresh();
    qApp->installEventFilter(this);
}

void KeyMapDialog::record(int index)
{
    recording = index;
    refresh();
}

void KeyMapDialog::refresh()
{
    for (int i = 0; i < bound.size(); i++) {
        QStringList names;
        for (int key : map.keysOf(i))
            names << keyName(key);
        clearButtons[i]->setEnabled(!names.isEmpty());
        recordButtons[i]->setText(i == recording ? QStringLiteral("取消") : QStringLiteral("录制"));
        bound[i]->setText(i == recording      ? QStringLiteral("按一下要绑的键…")
                          : names.isEmpty() ? QStringLiteral("（未绑定）")
                                            : names.join(QStringLiteral(" / ")));
    }
}

bool KeyMapDialog::eventFilter(QObject *obj, QEvent *ev)
{
    if (recording < 0 || ev->type() != QEvent::KeyPress)
        return QDialog::eventFilter(obj, ev);
    const int key = static_cast<QKeyEvent *>(ev)->key();
    switch (key) {
    case 0:
    case Qt::Key_unknown:
    case Qt::Key_Control:
    case Qt::Key_Alt:
    case Qt::Key_AltGr:
    case Qt::Key_Meta:
        return true;
    case Qt::Key_Escape:
        break;
    default:
        map.bind(key, recording);
    }
    record(-1);
    return true;
}
