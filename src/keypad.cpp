#include "keypad.h"

#include "keymap.h"

#include <QGridLayout>
#include <QPushButton>

Keypad::Keypad(QWidget *parent) : QWidget(parent)
{
    auto *g = new QGridLayout(this);
    g->setSpacing(3);
    g->setContentsMargins(0, 0, 0, 0);

    struct Item { const char *id; int r, c, cs; };
    static const Item items[] = {
        {"lsk", 0, 0, 3}, {"rsk", 0, 3, 3},
        {"call", 1, 0, 2}, {"up", 1, 2, 2}, {"end", 1, 4, 2},
        {"left", 2, 0, 2}, {"ok", 2, 2, 2}, {"right", 2, 4, 2},
        {"down", 3, 2, 2},
        {"k1", 4, 0, 2}, {"k2", 4, 2, 2}, {"k3", 4, 4, 2},
        {"k4", 5, 0, 2}, {"k5", 5, 2, 2}, {"k6", 5, 4, 2},
        {"k7", 6, 0, 2}, {"k8", 6, 2, 2}, {"k9", 6, 4, 2},
        {"star", 7, 0, 2}, {"k0", 7, 2, 2}, {"pound", 7, 4, 2},
    };
    for (const Item &it : items) {
        const PhoneKey &k = phoneKey(it.id);
        auto *b = new QPushButton(QString::fromUtf8(k.label), this);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumHeight(26);
        const unsigned m = k.mask;
        const int soft = k.soft;
        connect(b, &QPushButton::pressed, this, [this, m, soft] {
            if (soft >= 0)
                emit softKey(soft);
            if (m)
                emit pressed(m);
        });
        connect(b, &QPushButton::released, this, [this, m] {
            if (m)
                emit released(m);
        });
        g->addWidget(b, it.r, it.c, 1, it.cs);
    }
}
