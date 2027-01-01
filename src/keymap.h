#pragma once
#include <QDialog>
#include <QList>
#include <QMap>

class QLabel;
class QPushButton;

struct PhoneKey {
    const char *id;
    const char *label;
    unsigned mask;
    int soft;
    QList<int> keys;
};

const QList<PhoneKey> &phoneKeys();
const PhoneKey &phoneKey(const char *id);

class KeyMap {
public:
    KeyMap();

    const PhoneKey *find(int key) const;
    QList<int> keysOf(int index) const;
    void bind(int key, int index);
    void clear(int index);
    void reset();

private:
    void save() const;

    QMap<int, int> map;
};

class KeyMapDialog : public QDialog {
public:
    KeyMapDialog(KeyMap &map, QWidget *parent);

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    void record(int index);
    void refresh();

    KeyMap &map;
    int recording = -1;
    QList<QLabel *> bound;
    QList<QPushButton *> recordButtons;
    QList<QPushButton *> clearButtons;
};
