#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QUrl>

// Server HTTP minimale per le prove: risponde con corpi e intestazioni
// configurabili, senza uscire su Internet e senza dipendenze esterne.
class FakeHttpServer : public QObject {
    Q_OBJECT

public:
    struct Response {
        int status = 404;
        QByteArray body;
        QHash<QByteArray, QByteArray> headers;
    };

    explicit FakeHttpServer(QObject* parent = nullptr);

    bool listen();
    void close() { m_server.close(); }
    quint16 port() const { return m_server.serverPort(); }
    QUrl url(const QString& path) const;

    void setResponse(const QString& path, const Response& response);
    void setDefaultResponse(const Response& response) { m_default = response; }
    int requestCount(const QString& path) const { return m_counts.value(path); }

private:
    void onNewConnection();

    QTcpServer m_server;
    QHash<QString, Response> m_responses;
    QHash<QString, int> m_counts;
    Response m_default;
};
