#include "cheat.h"

#include "emuthread.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace {
QSettings settings() { return QSettings(QStringLiteral("nieche"), QStringLiteral("emu")); }

QString address(const QJsonValue &v)
{
    return QStringLiteral("0x")
           + QStringLiteral("%1").arg(v.toInteger(), 8, 16, QLatin1Char('0')).toUpper();
}
}

QStringList rememberedCheats()
{
    QSettings s = settings();
    s.beginGroup(QStringLiteral("mods"));
    QStringList out;
    for (const QString &id : s.childKeys())
        if (s.value(id).toBool())
            out << QStringLiteral("set %1 1").arg(id);
    return out;
}

CheatDialog::CheatDialog(EmuThread *e, QWidget *parent) : QDialog(parent), emu(e)
{
    setWindowTitle(QStringLiteral("修改器（游戏已暂停）"));
    auto *box = new QVBoxLayout(this);
    modRow = new QHBoxLayout;
    box->addLayout(modRow);

    auto *top = new QHBoxLayout;
    query = new QLineEdit;
    query->setPlaceholderText(QStringLiteral("游戏里看到的数值"));
    connect(query, &QLineEdit::returnPressed, this, &CheatDialog::search);
    top->addWidget(query, 1);
    width = new QComboBox;
    for (int w : {4, 2, 1})
        width->addItem(QStringLiteral("%1 字节").arg(w), w);
    top->addWidget(width);
    searchBtn = new QPushButton(QStringLiteral("搜索"));
    connect(searchBtn, &QPushButton::clicked, this, &CheatDialog::search);
    top->addWidget(searchBtn);
    auto *restart = new QPushButton(QStringLiteral("重新开始"));
    connect(restart, &QPushButton::clicked, this, [this] { run(QStringLiteral("reset")); });
    top->addWidget(restart);
    box->addLayout(top);

    info = new QLabel;
    info->setWordWrap(true);
    info->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    info->setMinimumHeight(2 * fontMetrics().lineSpacing());
    box->addWidget(info);

    editRow = new QWidget;
    auto *line = new QHBoxLayout(editRow);
    line->setContentsMargins(0, 0, 0, 0);
    editTitle = new QLabel;
    line->addWidget(editTitle);
    editBox = new QLineEdit;
    line->addWidget(editBox, 1);
    for (int i = 0; i < 2; i++) {
        editBtn[i] = new QPushButton;
        connect(editBtn[i], &QPushButton::clicked, this,
                [this, i] { run(commands.at(i) + QLatin1Char(' ') + editBox->text()); });
        line->addWidget(editBtn[i]);
    }
    connect(editBox, &QLineEdit::textChanged, this, [this](const QString &t) {
        bool ok = false;
        t.trimmed().toLongLong(&ok);
        for (QPushButton *b : editBtn)
            b->setEnabled(ok);
    });
    connect(editBox, &QLineEdit::returnPressed, editBtn[0], &QPushButton::click);
    auto *cancel = new QPushButton(QStringLiteral("取消"));
    connect(cancel, &QPushButton::clicked, editRow, &QWidget::hide);
    line->addWidget(cancel);
    editRow->hide();
    box->addWidget(editRow);

    const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    rows = new QListWidget;
    rows->setFont(fixed);
    connect(rows, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *it) { choose(rows->row(it)); });
    box->addWidget(rows, 1);
    box->addWidget(new QLabel(QStringLiteral("已锁定（点一下解锁）")));
    locks = new QListWidget;
    locks->setFont(fixed);
    locks->setFixedHeight(90);
    connect(locks, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        run(QStringLiteral("unlock %1").arg(it->data(Qt::UserRole).toLongLong()));
    });
    box->addWidget(locks);

    auto *foot = new QHBoxLayout;
    foot->addStretch(1);
    auto *close = new QPushButton(QStringLiteral("关闭"));
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    foot->addWidget(close);
    box->addLayout(foot);
    for (QPushButton *b : findChildren<QPushButton *>())
        b->setAutoDefault(false);

    resize(480, 540);
    connect(emu, &EmuThread::cheatReady, this, &CheatDialog::receive);
    emu->cheat(QStringLiteral("list"));
}

void CheatDialog::receive(const QString &json)
{
    const bool first = state.isEmpty();
    state = QJsonDocument::fromJson(json.toUtf8()).object();
    if (first) {
        const int i = width->findData(state.value(QStringLiteral("width")).toInt());
        if (i >= 0)
            width->setCurrentIndex(i);
    }
    refresh();
}

void CheatDialog::refresh()
{
    for (const QJsonValue &v : state.value(QStringLiteral("mods")).toArray()) {
        const QJsonObject m = v.toObject();
        const QString id = m.value(QStringLiteral("id")).toString();
        QAbstractButton *&b = modButtons[id];
        if (!b)
            b = addMod(m);
        if (b->isCheckable())
            b->setChecked(m.value(QStringLiteral("on")).toBool() || picking == id);
    }
    const QJsonObject pick = mod(picking);
    searchBtn->setText(state.value(QStringLiteral("count")).toInt(-1) < 0 ? QStringLiteral("搜索")
                                                                       : QStringLiteral("筛选"));
    info->setText((pick.isEmpty() ? state.value(QStringLiteral("info"))
                                  : pick.value(QStringLiteral("title"))).toString());

    rows->clear();
    for (const QJsonValue &v : pick.value(QStringLiteral("rows")).toArray()) {
        const QJsonObject r = v.toObject();
        const QString note = r.value(QStringLiteral("note")).toString();
        rows->addItem(QStringLiteral("%1    %2 %3").arg(r.value(QStringLiteral("name")).toString())
                          .arg(r.value(QStringLiteral("value")).toInteger())
                          .arg(pick.value(QStringLiteral("unit")).toString())
                      + (note.isEmpty() ? QString() : QStringLiteral("    ") + note));
    }
    if (pick.isEmpty())
        for (const QJsonValue &v : state.value(QStringLiteral("hits")).toArray()) {
            const QJsonArray h = v.toArray();
            rows->addItem(QStringLiteral("%1    当前值 %2").arg(address(h.at(0))).arg(h.at(1).toInteger()));
        }

    locks->clear();
    for (const QJsonValue &v : state.value(QStringLiteral("locks")).toArray()) {
        const QJsonArray l = v.toArray();
        auto *it = new QListWidgetItem(QStringLiteral("%1    锁定为 %2（%3 字节）")
                                           .arg(address(l.at(0)))
                                           .arg(l.at(2).toInteger())
                                           .arg(l.at(1).toInteger()),
                                       locks);
        it->setData(Qt::UserRole, l.at(0).toInteger());
    }
}

void CheatDialog::search()
{
    run(QStringLiteral("search %1 %2").arg(width->currentData().toInt()).arg(query->text()));
}

void CheatDialog::run(const QString &command)
{
    editRow->hide();
    if (!picking.isEmpty()) {
        picking.clear();
        refresh();
    }
    emu->cheat(command);
}

void CheatDialog::choose(int i)
{
    const QJsonObject m = mod(picking);
    if (!m.isEmpty()) {
        const QJsonObject r = m.value(QStringLiteral("rows")).toArray().at(i).toObject();
        edit(r.value(QStringLiteral("name")).toString() + QLatin1Char(' ')
                 + m.value(QStringLiteral("ask")).toString(),
             r.value(QStringLiteral("value")).toInteger(), {QStringLiteral("确定")},
             {QStringLiteral("set %1 %2").arg(picking).arg(i)});
        return;
    }
    const QJsonArray h = state.value(QStringLiteral("hits")).toArray().at(i).toArray();
    const QString at = QStringLiteral(" %1 %2").arg(h.at(0).toInteger())
                           .arg(state.value(QStringLiteral("width")).toInt());
    edit(address(h.at(0)), h.at(1).toInteger(), {QStringLiteral("改一次"), QStringLiteral("锁定")},
         {QStringLiteral("write") + at, QStringLiteral("lock") + at});
}

void CheatDialog::edit(const QString &title, qint64 value, const QStringList &labels,
                       const QStringList &cmds)
{
    commands = cmds;
    editTitle->setText(title);
    editBox->setText(QString::number(value));
    for (int i = 0; i < 2; i++) {
        editBtn[i]->setVisible(i < labels.size());
        editBtn[i]->setText(labels.value(i));
    }
    editRow->show();
    editBox->selectAll();
    editBox->setFocus();
}

QJsonObject CheatDialog::mod(const QString &id) const
{
    for (const QJsonValue &v : state.value(QStringLiteral("mods")).toArray())
        if (!id.isEmpty() && v.toObject().value(QStringLiteral("id")).toString() == id)
            return v.toObject();
    return {};
}

QAbstractButton *CheatDialog::addMod(const QJsonObject &m)
{
    const QString id = m.value(QStringLiteral("id")).toString();
    const QString label = m.value(QStringLiteral("label")).toString();
    if (!modRow->count())
        modRow->addStretch(1);
    QAbstractButton *b;
    if (m.contains(QStringLiteral("on"))) {
        b = new QCheckBox(label);
        connect(b, &QAbstractButton::clicked, this, [this, id](bool on) {
            settings().setValue(QStringLiteral("mods/") + id, on);
            run(QStringLiteral("set %1 %2").arg(id).arg(int(on)));
        });
    } else {
        const bool list = m.contains(QStringLiteral("rows"));
        auto *p = new QPushButton(label);
        p->setAutoDefault(false);
        p->setCheckable(list);
        connect(p, &QPushButton::clicked, this, [this, id, list] {
            picking = list && picking != id ? id : QString();
            editRow->hide();
            refresh();
            if (!list)
                edit(mod(id).value(QStringLiteral("ask")).toString(),
                     mod(id).value(QStringLiteral("value")).toInteger(), {QStringLiteral("确定")},
                     {QStringLiteral("set %1").arg(id)});
        });
        b = p;
    }
    modRow->insertWidget(modRow->count() - 1, b);
    return b;
}
