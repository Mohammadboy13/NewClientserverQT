#ifndef DATABASEMANGER_H
#define DATABASEMANGER_H


#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QMessageBox>

class DataBaseManager : public QObject
{
    Q_OBJECT

signals:
    void databaseError(const QString &error);
    void messageSaved(const QString &sender, const QString &message);

public:
    explicit DataBaseManager(QObject *parent = nullptr);
    ~DataBaseManager();

    bool initializeDataBase(const QString &databaseName = "ChatDataBase.db");
    bool savemessage(const QString &senderid, const QString &messagetext, const QString &target);

    QVector<QString> getRecentMessages(int limit = 100);
    QVector<QString> getMessagesBySender(const QString &senderId);
    bool clearMessages();
private:
    QSqlDatabase m_db;
    bool createTables();
};

#endif // DATABASEMANGER_H
