#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QDataStream>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

// 客户端与服务器共用的协议定义。
// 帧格式：4 字节大端长度 + 紧凑 JSON 正文（解决 TCP 粘包 / 拆包问题）
namespace Protocol {

const quint32 kMaxFrameSize = 1024 * 1024;   // 单帧 1MB 上限，防止异常长度耗尽内存

namespace Type {
const QString Login      = QStringLiteral("login");        // 客户端 -> 服务器：登录
const QString LoginOk    = QStringLiteral("login_ok");     // 服务器 -> 客户端：登录成功
const QString LoginFail  = QStringLiteral("login_fail");   // 服务器 -> 客户端：登录失败
const QString Message    = QStringLiteral("message");      // 群聊广播
const QString Private    = QStringLiteral("private");      // 私聊（服务器转发）
const QString PrivateAck = QStringLiteral("private_ack");  // 私聊回执（服务器回给发送者）
const QString UserList   = QStringLiteral("userlist");     // 在线用户列表
const QString System     = QStringLiteral("system");       // 系统提示
const QString Logout     = QStringLiteral("logout");       // 客户端 -> 服务器：退出
}

inline QByteArray encode(const QJsonObject &obj)
{
    const QByteArray body = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    QByteArray frame;
    frame.reserve(body.size() + 4);
    QDataStream out(&frame, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << quint32(body.size());
    frame.append(body);
    return frame;
}

// 增量解帧器：一次 readyRead 可能只收到半条消息，也可能一次收到多条消息
class FrameReader
{
public:
    enum Result { NeedMore, Ok, Error };

    Result next(QByteArray &buffer, QJsonObject *obj, int *consumed)
    {
        if (buffer.size() < 4)
            return NeedMore;

        const uchar *p = reinterpret_cast<const uchar *>(buffer.constData());
        const quint32 len = (quint32(p[0]) << 24) | (quint32(p[1]) << 16)
                          | (quint32(p[2]) << 8)  |  quint32(p[3]);

        if (len == 0 || len > kMaxFrameSize)
            return Error;
        if (quint32(buffer.size()) < 4 + len)
            return NeedMore;

        const QByteArray body = buffer.mid(4, int(len));
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            return Error;

        *obj = doc.object();
        *consumed = int(len) + 4;
        return Ok;
    }
};

} // namespace Protocol

#endif // PROTOCOL_H
