#include "mainwindow.h"
#include "qtcpsocket.h"
#include "ui_mainwindow.h"
#include "databasemanger.h"
#include <qdebug.h>
#include <QProgressBar>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    dbManager = new DataBaseManager(this);
    connect(dbManager, &DataBaseManager::databaseError, this, &MainWindow::onDatabaseError);
    connect(dbManager, &DataBaseManager::messageSaved, this, &MainWindow::onMessageSaved);
        connect(this, &MainWindow::transferProgress, this, &MainWindow::onTransferProgress);
    if (!dbManager->initializeDataBase()){
        qDebug() << "Failed to initialize database";
    }
    TCPServer = new QTcpServer();

    if(TCPServer->listen(QHostAddress::Any,8080)){
        connect(this, &MainWindow::newMessage, this, &MainWindow::displayMessage);
        connect(TCPServer, &QTcpServer::newConnection, this, &::MainWindow::newconnection);// In your MainWindow constructor or setup function

        ui->statusbar->showMessage("Server is listening ...");
    }else{
        QMessageBox::critical(this,"TcpServer",QString("Unable to start the server : %1").arg(TCPServer->errorString()));
        exit(EXIT_FAILURE);
    }
}

MainWindow::~MainWindow()
{
    foreach (QTcpSocket* socket, ListSocket)
    {
        socket->close();
        socket->deleteLater();
    }

    TCPServer->close();
    TCPServer->deleteLater();

    delete ui;
}


void MainWindow::sendClientListToSocket(QTcpSocket *sock)
{
    QJsonArray clientid;
    foreach (QTcpSocket *socket, ListSocket) {
        if (socket && socket->state() == QAbstractSocket::ConnectedState) {
            clientid.append(socket->socketDescriptor());
        }
    }

    QDataStream StreamListOFClientID(sock);
    StreamListOFClientID.setVersion(QDataStream::Qt_6_9);

    StreamListOFClientID << QJsonDocument(clientid);
}

void MainWindow::onClientListChanged()
{
    for (QTcpSocket *client : std::as_const(ListSocket)) {
        if (client && client->state() == QAbstractSocket::ConnectedState) {
            sendClientListToSocket(client);
        }
    }
}

void MainWindow::onTransferProgress(qint64 bytesSent, qint64 totalBytes)
{
    if (totalBytes > 0) {
        int percentage = (bytesSent * 100) / totalBytes;

        // Update progress bar if you have one
        // ui->progressBar->setValue(percentage);

        // Or show in status bar
        QString progressText = QString("Sending: %1% (%2/%3 bytes)")
                                   .arg(percentage)
                                   .arg(bytesSent)
                                   .arg(totalBytes);

        statusBar()->showMessage(progressText);

        // Also emit as message if you want
        emit newMessage(progressText);
    }
}

void MainWindow::newconnection()
{
    while (TCPServer->hasPendingConnections()){
        QTcpSocket *socket = TCPServer->nextPendingConnection();
        appendToSocketList(socket);

        // sendMessage(socket,"ID",QString("MyClientID : %1").arg(socket->socketDescriptor()));
    }
}

void MainWindow::appendToSocketList(QTcpSocket *socket)
{
    ListSocket.insert(socket);
    connect(socket, &QTcpSocket::readyRead, this, &MainWindow::readSocket);
    connect(socket, &QTcpSocket::disconnected, this, &MainWindow::discardsocket);
    connect(socket, &QAbstractSocket::errorOccurred, this, &MainWindow::displayError);
    connect( socket , &QTcpSocket::connected , this , &MainWindow::sendImmediateClientList);


    ui->comboBox->addItem(QString::number(socket->socketDescriptor()));
    displayMessage(QString("INFO :: socket connected : %1 has join to room").arg(socket->socketDescriptor()));


    sendImmediateClientList();
}

void MainWindow::displayMessage(const QString &message)
{
    ui->textEdit->append(message);
}

// Send Message to specific Client
//(send message from "LineEdit" or Client to Client)
void MainWindow::sendMessage(QTcpSocket *sock, QString MessageType = NULL, QString Message=NULL ,QString sender = NULL)
{
    if (sock){
        if(sock->isOpen()){

            QDataStream socketStream(sock);
            socketStream.setVersion(QDataStream::Qt_6_9);

            QByteArray header;
            header.append(QString("fileType:%1,fileName:null,fileSize:%2,sourcefile:%3;").arg(MessageType).arg(Message.size()).arg(sender).toUtf8());
            header.resize(128);


            QByteArray bytearray = Message.toUtf8();
            bytearray.prepend(header);

            sock->write(bytearray);
            sock->flush();
        }else{
            QMessageBox::critical(this,"QTCPServer","Socket doesn't seem to be opened");
        }
    }else{
        QMessageBox::critical(this,"QTCPServer","Not connected");
    }
}



//Recive the signal that arrived from client (1. recive message  2. recive file)
void MainWindow::readSocket()
{
    //We have multisocket in project and we want know witch socket have a socket.
    QTcpSocket * socket = reinterpret_cast<QTcpSocket*>(sender());

    QString sender = QString::number(socket->socketDescriptor());

    QByteArray buffer;

    QDataStream socketstream(socket);
    socketstream.setVersion(QDataStream::Qt_6_9);
    socketstream.startTransaction();
    socketstream >> buffer;


    if(!socketstream.commitTransaction()){
        QString message = QString("%1 :: Waiting for header data...").arg(socket->socketDescriptor());
        emit newMessage(message);
        return;
    }

    //header style -> fileType:message,fileName:null,fileSize:%1,Destination:clientid/server/broadcast;
    QString header = buffer.mid(0,128); // strart char from 0 to 128 char after that

    QString fileType = header.split(",")[0].split(":")[1];

    QString target = header.split(",")[3].split(":")[1].split(";")[0];


    if (target == "server"){
        if(fileType == "attachment"){
            reciveattachment(header , buffer , socket);
        }
        if(fileType == "message"){
            QString message = QString("%1 : %2 ").arg(socket->socketDescriptor()).arg(buffer.mid(128).toStdString());
            emit newMessage(message);

            dbManager->savemessage(QString::number(socket->socketDescriptor()),buffer.mid(128),"server");
        }
    }if (target == "broadcast") {
        for (QTcpSocket *TargetClient : std::as_const(ListSocket)) {
            if(fileType == "attachment"){
                reciveattachment(header , buffer , TargetClient);

            }else if(fileType == "message"){
                sendMessage(TargetClient ,  "message"  ,buffer.mid(128),sender);
                dbManager->savemessage(QString::number(socket->socketDescriptor()),buffer.mid(128),"server");
            }
        }
    }else{
        for (QTcpSocket *TargetClient : std::as_const(ListSocket)) {
            if (QString::number(TargetClient->socketDescriptor()) == target) {
                if(fileType == "attachment"){
                    reciveattachment(header , buffer , TargetClient);

                }else if(fileType == "message"){
                    sendMessage(TargetClient , "message" , buffer.mid(128),sender);
                    dbManager->savemessage(QString::number(socket->socketDescriptor()),buffer.mid(128),target);
                }
            }
        }
    }
}

// is a function for recive file from client
void MainWindow::reciveattachment(QString &header , QByteArray &buffer , QTcpSocket *socket){
    QString fileName = header.split(",")[1].split(":")[1];
    QString ext = fileName.split(".")[1];
    QString filesize = header.split(",")[2].split(":")[1];
    QString Target = header.split(",")[3].split(":")[1].split(";")[0];

    if (Target == "server"){
        if (QMessageBox:: Yes == QMessageBox::question(this ,"Downlaod File",QString("You are reciving from socket:%1 \n size : %2 \n called : %3 Do you want accept it ?").arg(socket->socketDescriptor()).arg(filesize, fileName))){
            QString filePath = QFileDialog::getSaveFileName(this , tr("Savefile"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+"/"+fileName,QString("File(*.%1)").arg(ext));

            QFile file(filePath);

            if(file.open(QIODevice::WriteOnly)){
                QByteArray main_buffer = buffer.mid(128);
                file.write(main_buffer);
                QString message = QString("INFO :: attachment from sd: %1 successfully stored on disk uder the path %2").arg(socket->socketDescriptor()).arg(filePath);
                emit newMessage(message);
            }else
                QMessageBox::critical(this,"QTCPServer", "An error occurred while trying to write the attachment.");
        }
        else{
            QString message = QString("INFO :: Attachment from sd:%1 discarded").arg(socket->socketDescriptor());
            emit newMessage(message);
        }
    }else {
        for (QTcpSocket *sock : std::as_const(ListSocket)) {
            if( sock->socketDescriptor() == Target.toLongLong() ){
                QDataStream data(sock);
                data.setVersion(QDataStream::Qt_6_9);

                data << buffer;
            }
        }
    }
}

void MainWindow::sendImmediateClientList()
{

    QStringList clientList;
    for (QTcpSocket *client : std::as_const(ListSocket)) {
        clientList << QString::number(client->socketDescriptor());
    }

    ListOfClient = "CLIENT_LIST:" + clientList.join(",");

    for (QTcpSocket *client : std::as_const(ListSocket)) {

        sendMessage(client , "ListOfIDs" , ListOfClient, "server");

    }
}


void MainWindow::on_pushButton_clicked()
{
    QString reciver = ui->comboBox->currentText();

    if (reciver == "Broadcast"){
        foreach (QTcpSocket *sock, ListSocket) {
            sendMessage(sock , "message" , ui->lineEdit->text(),"Server");
            dbManager->savemessage("server" , ui->lineEdit->text() , QString::number(sock->socketDescriptor()));
        }
    }else{
        foreach (QTcpSocket *sock, ListSocket) {
            if(sock->socketDescriptor() == reciver.toLongLong()){
                sendMessage(sock , "message" , ui->lineEdit->text(),"server");
                dbManager->savemessage("server" , ui->lineEdit->text() , QString::number(sock->socketDescriptor()));
                break;
            }
        }
    }
    ui->lineEdit->clear();
}


void MainWindow::on_pushButton_2_clicked()
{

    QString Reciver = ui->comboBox->currentText();

    QString Fileattachment = QFileDialog::getOpenFileName(this , " Select attachment file" , QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) , ("File (*.mp3 *.rar *.json *.txt *.png *.jpg *.jpeg)"));

    if (Fileattachment.isEmpty()) {
        QMessageBox::critical(this , "ERORR FILE" ," file is empty");
        return;
    }

    if (Reciver == "broadcast") {
        for (auto *socket : std::as_const(ListSocket)) {
            sendattachment(socket , Fileattachment);
        }
    }else{
        foreach (QTcpSocket *socket, ListSocket) {
            if(socket->socketDescriptor() == Reciver.toLongLong()){
                sendattachment(socket , Fileattachment);
                return;
            }
        }
    }
    ui->lineEdit->clear();
}

void MainWindow::refreshComboBox()
{
    ui->comboBox->clear();
    ui->comboBox->addItem("Broadcast");
    for (auto &socket : std::as_const(ListSocket)) {
        ui->comboBox->addItem(QString::number(socket->socketDescriptor()));
    }
}

void MainWindow::discardsocket()
{
    QTcpSocket *socket = reinterpret_cast<QTcpSocket*>(sender());
    QSet<QTcpSocket*>::iterator it = ListSocket.find(socket);

    if(it != ListSocket.end()){
        displayMessage(QString("INFO :: Client %1 left the room .").arg(QString::number(socket->socketDescriptor())));
        ListSocket.remove(*it);
    }
    refreshComboBox();
    socket->deleteLater();
}

void MainWindow::sendattachment(QTcpSocket *socket, QString filePath)
{
    if(socket){
        if (socket->isOpen()) {
            QFile file(filePath);
            if(file.open(QIODevice::ReadOnly)){
                QFileInfo fileInfo(file.fileName());
                QString filename = fileInfo.fileName();
                qint64 fileSize = file.size();

                // Create and send header ONLY ONCE
                QString headerStr = QString("fileType:attachment,fileName:%1,fileSize:%2;")
                                        .arg(filename).arg(fileSize);
                QByteArray header = headerStr.toUtf8();
                header.resize(128); // Pad to 128 bytes

                // Send header first
                socket->write(header);
                socket->flush(); // Ensure header is sent immediately

                // Send file data in chunks WITHOUT headers
                const qint64 CHUNK_SIZE = 4096;
                QByteArray buffer;
                qint64 bytesWritten = 0;

                while (!file.atEnd()) {
                    buffer = file.read(CHUNK_SIZE);
                    qint64 bytesSent = socket->write(buffer);

                    if (bytesSent == -1) {
                        QMessageBox::critical(this, "QTCPClient", "Error writing to socket!");
                        break;
                    }

                    bytesWritten += bytesSent;
                    socket->waitForBytesWritten(); // Ensure data is sent

                    // Optional: Emit progress
                    // emit transferProgress(bytesWritten, fileSize);
                }

                file.close();
                qDebug() << "File sent:" << bytesWritten << "bytes";

            } else {
                QMessageBox::critical(this, "QTCPClient", "Couldn't open the attachment!");
            }
        } else {
            QMessageBox::critical(this, "QTCPServer", "Socket doesn't seem to be opened");
        }
    } else {
        QMessageBox::critical(this, "QTCPServer", "Not connected");
    }
}

void MainWindow::showMessageHistory()
{
    QVector<QString> recentMessages = dbManager->getRecentMessages(50);

    QDialog *historyDialog = new QDialog(this);
    historyDialog->setWindowTitle("Message History");
    historyDialog->resize(600, 400);

    QTextEdit *textEdit = new QTextEdit(historyDialog);
    QVBoxLayout *layout = new QVBoxLayout(historyDialog);
    layout->addWidget(textEdit);

    for (const QString &message : recentMessages) {
        textEdit->append(message);
    }

    historyDialog->exec();
}


void MainWindow::on_pushButton_History_clicked()
{
    showMessageHistory();
}


void MainWindow::displayError(QAbstractSocket::SocketError socketError)
{
    switch (socketError) {
    case QAbstractSocket::RemoteHostClosedError:
        break;
    case QAbstractSocket::HostNotFoundError:
        QMessageBox::information(this, "QTCPServer", "The host was not found. Please check the host name and port settings.");
        break;
    case QAbstractSocket::ConnectionRefusedError:
        QMessageBox::information(this, "QTCPServer", "The connection was refused by the peer. Make sure QTCPServer is running, and check that the host name and port settings are correct.");
        break;
    default:
        QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
        QMessageBox::information(this, "QTCPServer", QString("The following error occurred: %1.").arg(socket->errorString()));
        break;
    }
}

void MainWindow::onDatabaseError(const QString &error)
{
    qDebug() << "Database Error:" << error;
}

void MainWindow::onMessageSaved(const QString &sender, const QString &message)
{
    qDebug() << "Message successfully saved from" << sender << ":" << message;
}

