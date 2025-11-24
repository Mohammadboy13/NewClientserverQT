#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QAbstractSocket>
#include <QDebug>
#include <QFile>
#include <QFileDialog>
#include <QHostAddress>
#include <QMessageBox>
#include <QMetaType>
#include <QString>
#include <QStandardPaths>
#include <QTcpSocket>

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
    
    void displayMessage(const QString &str);
    void displayError(QAbstractSocket::SocketError socketError);
    void discardSocket();
    void readMessage();
    void sendmessage();

    void onSocketDisconnected();
    void completeFileTransfer(qintptr socketDescriptor);

    QString getternameid(){return MyClientID;}
    void saveFile(QByteArray fileBuffer , QString fileName);
signals:
    void newMessage(QString);
    void clientlistChanged();
private:
    Ui::MainWindow *ui;
    QTcpSocket *Socket;
    int totalBytesSent;
    QString MyClientID;
    QByteArray buffer;

    struct FileTransfer {
        bool readingFile = false;
        qint64 expectedFileSize = 0;
        qint64 bytesReceived = 0;
        QString fileName;
        QByteArray fileData;
    };

    QMap<qintptr, FileTransfer> transferStates; // Track state per socket

private slots:
    void on_pushButton_senddata_clicked();

    void on_pushButton_clicked();

private:
    QFile* currentFile = nullptr;
    qint64 expectedFileSize = 0;
    qint64 receivedFileSize = 0;
};
#endif // MAINWINDOW_H
