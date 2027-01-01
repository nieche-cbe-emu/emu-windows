#include "core.h"

#include <QFileInfo>
#include <QLibrary>
#include <QSize>

extern "C" {
typedef uint32_t (*fn_abi)();
typedef int32_t (*fn_selftest)();
typedef void *(*fn_open)(const char *);
typedef void (*fn_close)(void *);
typedef int32_t (*fn_boot)(void *);
typedef void (*fn_stop)(void *);
typedef void (*fn_size)(void *, uint32_t *, uint32_t *);
typedef size_t (*fn_step)(void *, uint8_t *, size_t);
typedef void (*fn_keys)(void *, uint32_t);
typedef void (*fn_touch)(void *, int32_t, int32_t, int32_t);
typedef void (*fn_soft)(void *, int32_t);
typedef int32_t (*fn_input)(void *, const char *);
typedef size_t (*fn_name)(void *, uint8_t *, size_t);
typedef size_t (*fn_events)(void *, uint8_t *, size_t);
typedef size_t (*fn_cheat)(void *, const char *, uint8_t *, size_t);
}

namespace {
fn_abi p_abi = nullptr;
fn_selftest p_selftest = nullptr;
fn_open p_open = nullptr;
fn_close p_close = nullptr;
fn_boot p_boot = nullptr;
fn_stop p_stop = nullptr;
fn_size p_size = nullptr;
fn_step p_step = nullptr;
fn_keys p_keys = nullptr;
fn_touch p_touch = nullptr;
fn_soft p_soft = nullptr;
fn_input p_input = nullptr;
fn_name p_name = nullptr;
fn_events p_events = nullptr;
fn_cheat p_cheat = nullptr;
QLibrary qlib;
}

Core::~Core() { close(); }

bool Core::load()
{
    if (lib)
        return true;

    const QStringList cands = {
        QStringLiteral("nieche"),
        QStringLiteral("./nieche"),
    };
    for (const QString &c : cands) {
        qlib.setFileName(c);
        if (qlib.load())
            break;
    }
    if (!qlib.isLoaded()) {
        err = QStringLiteral("找不到 nieche.dll：%1").arg(qlib.errorString());
        return false;
    }
    auto R = [&](const char *n) { return qlib.resolve(n); };
    p_abi = (fn_abi)R("nieche_abi_version");
    p_selftest = (fn_selftest)R("nieche_selftest");
    p_open = (fn_open)R("nieche_open");
    p_close = (fn_close)R("nieche_close");
    p_boot = (fn_boot)R("nieche_boot");
    p_stop = (fn_stop)R("nieche_stop");
    p_size = (fn_size)R("nieche_size");
    p_step = (fn_step)R("nieche_step");
    p_keys = (fn_keys)R("nieche_set_keys");
    p_touch = (fn_touch)R("nieche_set_touch");
    p_soft = (fn_soft)R("nieche_soft_key");
    p_input = (fn_input)R("nieche_input_reply");
    p_name = (fn_name)R("nieche_name");
    p_events = (fn_events)R("nieche_take_events");
    p_cheat = (fn_cheat)R("nieche_cheat_cmd");
    if (!p_abi || !p_open || !p_close || !p_boot || !p_size || !p_step || !p_keys || !p_touch) {
        err = QStringLiteral("nieche.dll 里缺少必要的符号");
        return false;
    }
    if (p_abi() != 2) {
        err = QStringLiteral("核心 ABI 是 %1，本程序要求 2").arg(p_abi());
        return false;
    }
    lib = &qlib;
    return true;
}

uint32_t Core::abiVersion() const { return p_abi ? p_abi() : 0; }

bool Core::selftest() const { return p_selftest && p_selftest() == 1; }

bool Core::open(const QString &path)
{
    auto T = [this](const QString &m) { if (tracer) tracer(m); };
    close();
    const QByteArray p = path.toUtf8();
    T(QStringLiteral("core.open: 调用 nieche_open"));
    sess = p_open(p.constData());
    T(QStringLiteral("core.open: nieche_open 返回 %1").arg(sess ? 1 : 0));
    if (!sess) {
        err = QStringLiteral("打不开模块");
        return false;
    }
    T(QStringLiteral("core.open: 调用 nieche_boot"));
    const int r = p_boot(sess);
    T(QStringLiteral("core.open: nieche_boot 返回 %1").arg(r));
    if (r != 1) {
        err = QStringLiteral("引导失败");
        close();
        return false;
    }
    return true;
}

void Core::close()
{
    if (sess) {
        if (p_stop)
            p_stop(sess);
        p_close(sess);
        sess = nullptr;
    }
}

QByteArray Core::step()
{
    if (!sess)
        return {};

    uint32_t w = 0, h = 0;
    p_size(sess, &w, &h);
    const int need = int(w) * int(h) * 2;
    if (need <= 0)
        return {};
    if (buf.size() < need)
        buf.resize(need);
    const size_t n = p_step(sess, (uint8_t *)buf.data(), size_t(buf.size()));
    if (n > size_t(buf.size())) {
        buf.resize(int(n));
        return {};
    }
    return QByteArray::fromRawData(buf.constData(), int(n));
}

void Core::setKeys(uint32_t m)
{
    if (sess)
        p_keys(sess, m);
}
void Core::setTouch(int x, int y, int s)
{
    if (sess)
        p_touch(sess, x, y, s);
}
void Core::softKey(int side)
{
    if (sess && p_soft)
        p_soft(sess, side);
}

void Core::inputReply(bool ok, const QString &text)
{
    if (!sess || !p_input)
        return;
    const QByteArray t = text.toUtf8();
    p_input(sess, ok ? t.constData() : nullptr);
}

QSize Core::size() const
{
    uint32_t w = 240, h = 400;
    if (sess)
        p_size(sess, &w, &h);
    return QSize((int)w, (int)h);
}

QString Core::name() const
{
    if (!sess || !p_name)
        return {};
    const size_t n = p_name(sess, nullptr, 0);
    QByteArray b((int)n, 0);
    p_name(sess, (uint8_t *)b.data(), b.size());
    return QString::fromUtf8(b);
}

QStringList Core::takeEvents()
{
    if (!sess || !p_events)
        return {};
    const size_t n = p_events(sess, nullptr, 0);
    if (!n)
        return {};
    QByteArray b((int)n, 0);
    p_events(sess, (uint8_t *)b.data(), b.size());
    return QString::fromUtf8(b).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

QString Core::cheat(const QString &command)
{
    if (!sess || !p_cheat)
        return {};
    const size_t n = p_cheat(sess, command.toUtf8().constData(), nullptr, 0);
    QByteArray b((int)n, 0);
    p_cheat(sess, nullptr, (uint8_t *)b.data(), b.size());
    return QString::fromUtf8(b);
}
