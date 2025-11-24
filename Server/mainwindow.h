#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "ui_mainwindow.h"
#include "databasemanger.h"

#include <QMainWindow>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
#include <QMessageBox>
#include <QSet>
#include <QDebug>
#include <QFile>
#include <QFileDialog>
#include <QMetaType>
#include <QStandardPaths>
#include <QComboBox>
#include <QMessageBox>
#include <QJsonArray>
#include <QJsonObject>
#include <QThread>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void sendClientListToSocket(QTcpSocket *sock);
    void reciveattachment(QString &header, QByteArray &buffer, QTcpSocket *socket);
    void onClientListChanged();


signals:
    void Readyread();
    void newMessage(QString);
    void clientlistChanged();
    void transferProgress(qint64 bytesSent, qint64 totalBytes);

private slots:

    void onTransferProgress(qint64 bytesSent, qint64 totalBytes);

    void newconnection();
    void discardsocket();
    void readSocket();

    void appendToSocketList(QTcpSocket *socket);

    void sendImmediateClientList();
    // void sendID();


    void sendMessage(QTcpSocket *sock ,QString MessageType ,QString message ,QString sender);
    void sendattachment(QTcpSocket *socket , QString filePath);

    void refreshComboBox();

    void displayMessage(const QString &message);
    void displayError(QAbstractSocket::SocketError socketError);

    void on_pushButton_clicked();
    void on_pushButton_2_clicked();


    //
    void onDatabaseError(const QString &error);
    void onMessageSaved(const QString &sender, const QString &message);
    void on_pushButton_History_clicked();

private:
    Ui::MainWindow *ui;
    QTcpServer *TCPServer;
    QSet<QTcpSocket*> ListSocket;
    QString ListOfClient;

    DataBaseManager *dbManager;
    void showMessageHistory();
};
#endif // MAINWINDOW_H
