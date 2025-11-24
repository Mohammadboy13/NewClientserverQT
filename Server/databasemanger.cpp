#include "databasemanger.h"


DataBaseManager::DataBaseManager(QObject *parent): QObject(parent){}

DataBaseManager::~DataBaseManager()
{
    if(m_db.isOpen()){
        m_db.close();
    }
}

bool DataBaseManager::initializeDataBase(const QString &databaseName)
{
    if (QSqlDatabase::contains("qt_sql_default_connection")) {
        m_db = QSqlDatabase::database("qt_sql_default_connection");
    } else {
        m_db = QSqlDatabase::addDatabase("QSQLITE");
    }
    // m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(databaseName);

    if (!m_db.open()) {
        QString error = "Couldn't Open database: " + m_db.lastError().text();
        qDebug() << error;
        emit databaseError(error);
        return false;
    }

    qDebug() << "Database opened successfully:" << databaseName;
    return createTables();
}

bool DataBaseManager::createTables()
{
    QSqlQuery query;

    QString createTable = "CREATE TABLE IF NOT EXISTS messages ("
                          "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                          "sender_id TEXT NOT NULL, "
                          "message_text TEXT NOT NULL, "
                          "target TEXT NOT NULL, "
                          "timestamp DATETIME DEFAULT CURRENT_TIMESTAMP"
                          ")";
    if (!query.exec(createTable)) {
        QString error = "Couldn't create table: " + query.lastError().text();
        qDebug() << error;
        emit databaseError(error);
        return false;
    }

    query.exec("CREATE INDEX IF NOT EXISTS idx_sender_id ON messages(sender_id)");
    query.exec("CREATE INDEX IF NOT EXISTS idx_timestamp ON messages(timestamp)");

    qDebug() << "Database table created successfully";
    return true;
}

bool DataBaseManager::savemessage(const QString &senderid, const QString &messagetext, const QString &target)
{
    QSqlQuery query;
    query.prepare(R"(
        INSERT INTO messages
        (sender_id, message_text, target)
        VALUES(?,?,?)
)");

    query.addBindValue(senderid);
    query.addBindValue(messagetext);
    query.addBindValue(target);

    if (!query.exec()) {
        QString error = "Couldn't save data: " + query.lastError().text();
        qDebug() << error;
        emit databaseError(error);
        return false;
    }

    qDebug() << "Message saved successfully - Sender:" << senderid << "Target:" << target;
    emit messageSaved(senderid, messagetext);
    return true;
}

QVector<QString> DataBaseManager::getRecentMessages(int limit)
{
    QVector<QString> messages;

    QSqlQuery query;
    query.prepare("SELECT sender_id, message_text, timestamp FROM messages "
                  "ORDER BY timestamp DESC LIMIT ?");
    query.addBindValue(limit);

    if (query.exec()) {
        while (query.next()) {
            QString senderid = query.value(0).toString();
            QString text = query.value(1).toString();
            QString timestamp = query.value(2).toString();

            QString formattedMessage = QString("[%1] %2: %3").arg(timestamp, senderid, text);
            messages.append(formattedMessage);
        }
    } else {
        emit databaseError("Failed to retrieve messages: " + query.lastError().text());
    }

    return messages;
}

QVector<QString> DataBaseManager::getMessagesBySender(const QString &senderId)
{
    QVector<QString> messages;

    QSqlQuery query;
    query.prepare("SELECT message_text, timestamp FROM messages "
                  "WHERE sender_id = ? ORDER BY timestamp");
    query.addBindValue(senderId);

    if (query.exec()) {
        while (query.next()) {
            QString sender = query.value(0).toString();
            QString text = query.value(1).toString();
            QString timestamp = query.value(2).toString();

            QString formattedMessage = QString("[%1] %2: %3")
                                           .arg(timestamp)
                                           .arg(sender)
                                           .arg(text);
            messages.append(formattedMessage);
        }
        qDebug() << "Retrieved" << messages.size() << "recent messages";
    } else {
        QString error = "Failed to retrieve messages: " + query.lastError().text();
        qDebug() << error;
        emit databaseError(error);
    }

    return messages;
}

bool DataBaseManager::clearMessages()
{
    QSqlQuery query;

    if (!query.exec("DELETE FROM messages")) {
        QString error = "Failed to clear messages: " + query.lastError().text();
        qDebug() << error;
        emit databaseError(error);
        return false;
    }

    qDebug() << "All messages cleared from database";
    return true;
}




