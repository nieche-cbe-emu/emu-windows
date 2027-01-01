#pragma once
#include <QDialog>
#include <QHash>
#include <QJsonObject>
#include <QStringList>

class EmuThread;
class QAbstractButton;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

QStringList rememberedCheats();

class CheatDialog : public QDialog {
public:
    CheatDialog(EmuThread *emu, QWidget *parent);

private:
    void receive(const QString &json);
    void refresh();
    void search();
    void run(const QString &command);
    void choose(int row);
    void edit(const QString &title, qint64 value, const QStringList &labels, const QStringList &cmds);
    QJsonObject mod(const QString &id) const;
    QAbstractButton *addMod(const QJsonObject &m);

    EmuThread *emu;
    QJsonObject state;
    QString picking;
    QStringList commands;
    QHash<QString, QAbstractButton *> modButtons;
    QHBoxLayout *modRow;
    QLineEdit *query;
    QComboBox *width;
    QPushButton *searchBtn;
    QLabel *info;
    QWidget *editRow;
    QLabel *editTitle;
    QLineEdit *editBox;
    QPushButton *editBtn[2];
    QListWidget *rows;
    QListWidget *locks;
};
