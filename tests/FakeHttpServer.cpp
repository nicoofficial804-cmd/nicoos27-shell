#include "FakeHttpServer.hpp"

#include <QByteArray>
#include <QHostAddress>
#include <QList>
#include <QTcpSocket>

#include <memory>

namespace {

QByteArray reasonPhrase(int status)
{
    switch (status) {
    case 200: return "OK";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 429: return "Too Many Requests";
    default: return "Error";
    }
}

} // namespace

FakeHttpServer::FakeHttpServer(QObject* parent) : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &FakeHttpServer::onNewConnection);
}

bool FakeHttpServer::listen()
{
    return m_server.listen(QHostAddress::LocalHost, 0);
}

QUrl FakeHttpServer::url(const QString& path) const
{
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(QStringLiteral("127.0.0.1"));
    url.setPort(port());
    url.setPath(path);
    return url;
}

void FakeHttpServer::setResponse(const QString& path, const Response& response)
{
    m_responses.insert(path, response);
}

void FakeHttpServer::onNewConnection()
{
    while (QTcpSocket* socket = m_server.nextPendingConnection()) {
        auto buffer = std::make_shared<QByteArray>();
        auto handled = std::make_shared<bool>(false);

        connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer, handled] {
            if (*handled) return;
            buffer->append(socket->readAll());
            const int headerEnd = buffer->indexOf("\r\n\r\n");
            if (headerEnd < 0) return;
            *handled = true;

            const QByteArray requestLine = buffer->left(headerEnd).split('\n').value(0).trimmed();
            const QList<QByteArray> parts = requestLine.split(' ');
            QString path = QString::fromLatin1(parts.value(1));
            path = path.section(QLatin1Char('?'), 0, 0);
            m_counts[path]++;

            const Response response = m_responses.value(path, m_default);

            QByteArray output = "HTTP/1.1 " + QByteArray::number(response.status) + " " +
                                reasonPhrase(response.status) + "\r\n";
            output += "Content-Length: " + QByteArray::number(response.body.size()) + "\r\n";
            output += "Connection: close\r\n";
            for (auto it = response.headers.constBegin(); it != response.headers.constEnd(); ++it) {
                output += it.key() + ": " + it.value() + "\r\n";
            }
            output += "\r\n";
            output += response.body;

            socket->write(output);
            socket->disconnectFromHost();
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }
}
