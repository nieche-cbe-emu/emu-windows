
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <QtTest>

#include "cheat.h"
#include "mainwindow.h"

namespace {
constexpr unsigned OK_MASK = (1u << 5) | (1u << 14);
constexpr unsigned UP_MASK = (1u << 2) | (1u << 17);
constexpr unsigned LSK_MASK = 1u << 12;
constexpr unsigned K0_MASK = 1u << 0;
constexpr unsigned K1_MASK = 1u << 1;
constexpr unsigned K9_MASK = 1u << 9;
constexpr unsigned END_MASK = 1u << 13;
constexpr unsigned STAR_MASK = 1u << 11;
constexpr unsigned POUND_MASK = 1u << 10;
constexpr unsigned CALL_MASK = 1u << 31;

class SavedKeys {
public:
    SavedKeys()
    {
        s.beginGroup(QStringLiteral("keys"));
        for (const QString &k : s.childKeys())
            old.insert(k, s.value(k));
        s.remove(QString());
    }
    ~SavedKeys()
    {
        s.remove(QString());
        for (auto it = old.cbegin(); it != old.cend(); ++it)
            s.setValue(it.key(), it.value());
    }

private:
    QSettings s{QStringLiteral("nieche"), QStringLiteral("emu")};
    QVariantMap old;
};

int indexOf(const char *id) { return int(&phoneKey(id) - phoneKeys().constData()); }
}

class KeysTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void gameKeysReachEmulator_data();
    void gameKeysReachEmulator();
    void arrowsDoNotMoveLibrary();
    void enterDoesNotActivateLibraryItem();
    void rightSoftKeyHasNoBit();
    void modalDialogStillGetsTyping();
    void shortcutsWithModifiersPassThrough();
    void remappedKeysAreSavedAndUsed();
    void dialogRecordsNextKey();
    void cheatDialogFollowsState();

private:

    QTemporaryDir home;
    SavedKeys saved;
};

void KeysTest::initTestCase()
{
    QVERIFY(home.isValid());
    QDir d(home.path());
    QVERIFY(d.mkpath(QStringLiteral("games")));
    for (const char *n : {"aaa.cbe", "bbb.cbe"}) {
        QFile f(d.filePath(QStringLiteral("games/%1").arg(QLatin1String(n))));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("not a real module");
    }
    qputenv("NIECHE_HOME", QDir::toNativeSeparators(home.path()).toLocal8Bit());
}

void KeysTest::gameKeysReachEmulator_data()
{
    QTest::addColumn<int>("key");
    QTest::addColumn<unsigned>("mask");
    QTest::newRow("J") << int(Qt::Key_J) << OK_MASK;
    QTest::newRow("空格") << int(Qt::Key_Space) << OK_MASK;
    QTest::newRow("回车") << int(Qt::Key_Return) << OK_MASK;
    QTest::newRow("小键盘回车") << int(Qt::Key_Enter) << OK_MASK;
    QTest::newRow("W") << int(Qt::Key_W) << UP_MASK;
    QTest::newRow("↑") << int(Qt::Key_Up) << UP_MASK;
    QTest::newRow("K") << int(Qt::Key_K) << LSK_MASK;
    QTest::newRow("0") << int(Qt::Key_0) << K0_MASK;
    QTest::newRow("1") << int(Qt::Key_1) << K1_MASK;
    QTest::newRow("9") << int(Qt::Key_9) << K9_MASK;
    QTest::newRow("U") << int(Qt::Key_U) << CALL_MASK;
    QTest::newRow("Esc") << int(Qt::Key_Escape) << END_MASK;
    QTest::newRow("-") << int(Qt::Key_Minus) << STAR_MASK;
    QTest::newRow("=") << int(Qt::Key_Equal) << POUND_MASK;
}

void KeysTest::gameKeysReachEmulator()
{
    QFETCH(int, key);
    QFETCH(unsigned, mask);

    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto *lib = w.findChild<QListWidget *>();
    QVERIFY(lib);
    QCOMPARE(lib->count(), 2);

    lib->setFocus();
    QCOMPARE(w.keyboardMask(), 0u);

    QTest::keyPress(lib, Qt::Key(key));
    QCOMPARE(w.keyboardMask(), mask);
    QTest::keyRelease(lib, Qt::Key(key));
    QCOMPARE(w.keyboardMask(), 0u);
}

void KeysTest::arrowsDoNotMoveLibrary()
{
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto *lib = w.findChild<QListWidget *>();
    QVERIFY(lib);
    lib->setCurrentRow(0);
    lib->setFocus();

    QTest::keyClick(lib, Qt::Key_Down);
    QCOMPARE(lib->currentRow(), 0);
}

void KeysTest::enterDoesNotActivateLibraryItem()
{
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto *lib = w.findChild<QListWidget *>();
    QVERIFY(lib);
    lib->setCurrentRow(0);
    lib->setFocus();
    QSignalSpy activated(lib, &QListWidget::itemActivated);

    QTest::keyClick(lib, Qt::Key_Return);
    QCOMPARE(activated.count(), 0);
}

void KeysTest::rightSoftKeyHasNoBit()
{
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto *lib = w.findChild<QListWidget *>();
    QVERIFY(lib);
    lib->setFocus();

    QTest::keyPress(lib, Qt::Key_L);
    QCOMPARE(w.keyboardMask(), 0u);
    QTest::keyRelease(lib, Qt::Key_L);
    QCOMPARE(w.keyboardMask(), 0u);
}

void KeysTest::modalDialogStillGetsTyping()
{
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));

    QDialog dlg(&w);
    auto *edit = new QLineEdit(&dlg);
    auto *box = new QVBoxLayout(&dlg);
    box->addWidget(edit);
    dlg.setModal(true);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QCOMPARE(QApplication::activeModalWidget(), static_cast<QWidget *>(&dlg));

    edit->setFocus();
    QTest::keyClicks(edit, QStringLiteral("25w"));
    QCOMPARE(edit->text(), QStringLiteral("25w"));
    QCOMPARE(w.keyboardMask(), 0u);
    dlg.close();
}

void KeysTest::shortcutsWithModifiersPassThrough()
{
    MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto *lib = w.findChild<QListWidget *>();
    QVERIFY(lib);
    lib->setFocus();

    QTest::keyPress(lib, Qt::Key_Space, Qt::AltModifier);
    QCOMPARE(w.keyboardMask(), 0u);
    QTest::keyRelease(lib, Qt::Key_Space, Qt::AltModifier);

    QTest::keyPress(lib, Qt::Key_W, Qt::ControlModifier);
    QCOMPARE(w.keyboardMask(), 0u);
    QTest::keyRelease(lib, Qt::Key_W, Qt::ControlModifier);

    QTest::keyPress(lib, Qt::Key_W, Qt::ShiftModifier);
    QCOMPARE(w.keyboardMask(), UP_MASK);
    QTest::keyRelease(lib, Qt::Key_W, Qt::ShiftModifier);
    QCOMPARE(w.keyboardMask(), 0u);
}

void KeysTest::remappedKeysAreSavedAndUsed()
{
    KeyMap m;
    m.bind(Qt::Key_T, indexOf("up"));
    m.bind(Qt::Key_W, indexOf("lsk"));
    m.clear(indexOf("k1"));
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *lib = w.findChild<QListWidget *>();
        QVERIFY(lib);
        const QList<QPair<Qt::Key, unsigned>> want = {
            {Qt::Key_T, UP_MASK}, {Qt::Key_Up, UP_MASK}, {Qt::Key_W, LSK_MASK},
            {Qt::Key_K, LSK_MASK}, {Qt::Key_1, 0u}, {Qt::Key_9, K9_MASK},
        };
        for (const auto &[key, mask] : want) {
            QTest::keyPress(lib, key);
            QCOMPARE(w.keyboardMask(), mask);
            QTest::keyRelease(lib, key);
            QCOMPARE(w.keyboardMask(), 0u);
        }
    }
    m.reset();
    const KeyMap again;
    QVERIFY(!again.find(Qt::Key_T));
    QCOMPARE(again.find(Qt::Key_W), &phoneKey("up"));
    QCOMPARE(again.find(Qt::Key_1), &phoneKey("k1"));
}

void KeysTest::dialogRecordsNextKey()
{
    KeyMap m;
    KeyMapDialog d(m, nullptr);
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    QList<QPushButton *> record;
    for (QPushButton *b : d.findChildren<QPushButton *>())
        if (b->text() == QStringLiteral("录制"))
            record << b;
    QCOMPARE(record.size(), phoneKeys().size());

    record[0]->click();
    QTest::keyClick(&d, Qt::Key_Space);
    QCOMPARE(m.find(Qt::Key_Space), &phoneKeys()[0]);
    QVERIFY(!m.keysOf(indexOf("ok")).contains(int(Qt::Key_Space)));

    record[0]->click();
    QTest::keyClick(&d, Qt::Key_Escape);
    QVERIFY(d.isVisible());
    QCOMPARE(m.find(Qt::Key_Escape), &phoneKey("end"));
    m.reset();
}

void KeysTest::cheatDialogFollowsState()
{
    EmuThread emu;
    CheatDialog d(&emu, nullptr);
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    const auto button = [&](const char *text) -> QAbstractButton * {
        for (QAbstractButton *b : d.findChildren<QAbstractButton *>())
            if (b->isVisible() && b->text() == QString::fromUtf8(text))
                return b;
        return nullptr;
    };
    const auto lists = d.findChildren<QListWidget *>();
    const auto boxes = d.findChildren<QLineEdit *>();
    QCOMPARE(int(lists.size()), 2);
    QCOMPARE(int(boxes.size()), 2);
    QVERIFY(button("搜索"));

    emit emu.cheatReady(QString::fromUtf8(
        R"({"width":2,"count":1,"info":"i","hits":[[1073741824,4294967289]],"locks":[[16,2,-7]],"mods":[)"
        R"({"id":"a","label":"甲","title":"t","ask":"q","unit":"级","kind":"pick","rows":[{"name":"n","value":3,"note":"m"}]},)"
        R"({"id":"b","label":"乙","title":"","ask":"","unit":"","kind":"switch","on":true}]})"));
    QCoreApplication::processEvents();
    QVERIFY(!button("搜索") && button("筛选"));
    QCOMPARE(lists[0]->item(0)->text(), QStringLiteral("0x40000000    当前值 4294967289"));
    QCOMPARE(lists[1]->item(0)->text(), QStringLiteral("0x00000010    锁定为 -7（2 字节）"));
    QVERIFY(button("甲") && button("乙"));
    QVERIFY(button("乙")->isChecked());

    emit lists[0]->itemClicked(lists[0]->item(0));
    QVERIFY(button("改一次") && button("锁定"));
    boxes[1]->setText(QStringLiteral("x"));
    QVERIFY(!button("锁定")->isEnabled());

    button("甲")->click();
    QVERIFY(!button("改一次"));
    QCOMPARE(lists[0]->item(0)->text(), QStringLiteral("n    3 级    m"));
    emit lists[0]->itemClicked(lists[0]->item(0));
    QCOMPARE(boxes[1]->text(), QStringLiteral("3"));
    button("确定")->click();
    QVERIFY(!button("确定") && !button("甲")->isChecked());
}

QTEST_MAIN(KeysTest)
#include "keys_test.moc"
