#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QDataStream>
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    Socket = new QTcpSocket;
    connect(this, &MainWindow::newMessage, this, &MainWindow::displayMessage);
    connect(Socket, &QTcpSocket::readyRead, this, &MainWindow::readMessage);
    connect(Socket, &QTcpSocket::disconnected, this, &MainWindow::discardSocket);
    connect(Socket, &QAbstractSocket::errorOccurred, this, &MainWindow::displayError);


    Socket->connectToHost(QHostAddress::LocalHost,8080);


    QString::number(Socket->localPort());
    if(Socket->waitForConnected()){
        ui->statusbar->showMessage("Connected");
    }else{
        QMessageBox::critical(this , "Error" , QString("The following error occurred: %1.").arg(Socket->errorString()));
        exit(EXIT_FAILURE);
    }
}

MainWindow::~MainWindow()
{
    delete ui;

    if (Socket->isOpen()){
        Socket->close();
    }
}

void MainWindow::displayMessage(const QString& str)
{
    ui->textEdit_Messager_from_server->append(str);
}



void MainWindow::discardSocket()
{
    Socket->deleteLater();
    Socket=nullptr;

    ui->statusbar->showMessage("Disconnected!");
}


/*
void MainWindow::readMessage()
{
    QByteArray buffer;

    QDataStream data(Socket);
    data.setVersion(QDataStream::Qt_6_9);
    data.startTransaction();
    data >> buffer;

    if(!data.commitTransaction()){
        QString message = QString("%1 :: Waiting for more data to come..").arg(Socket->socketDescriptor());
        emit newMessage(message);
        return;
    }

//,destination:1231,Source:2341
    //header style -> fileType:message,fileName:null,fileSize:%1;
    QString header = buffer.mid(0,128);
    QString fileType = header.split(",")[0].split(":")[1];

    if (fileType == "attachment"){
        QString filesize = header.split(",")[2].split(":")[1].split(";")[0];
        QString filename = header.split(",")[1].split(":")[1];
        QString name = filename.split(".")[0];
        QString type = filename.split(".")[1];

        if (QMessageBox::Yes == QMessageBox::question(this , "Transfer file", QString("Do you want recive file from client %1 \n size file = %2 \n file name = %3 \n").arg(QString::number(Socket->socketDescriptor()),filesize,name))) {
            QString filePath = QFileDialog::getSaveFileName(this , tr("save file"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+"/"+filename, QString("File (*.%1)").arg(type));

            QFile file(filePath);

            if (file.open(QIODevice::WriteOnly)) {
                QByteArray main_buffer = buffer.mid(128);
                file.write(main_buffer);
                qint64 pendingBytes = Socket->bytesToWrite();
                QString message = QString("INFO :: Attachment from sd:%1 successfully stored on disk under the path %2 , %3").arg(QString::number(Socket->socketDescriptor()),QString(filePath)).arg(pendingBytes);
                emit newMessage(message);
            }else
                QMessageBox::critical(this,"QTCPServer", "An error occurred while trying to write the attachment.");
        }else{
            QString message = QString("INFO :: Attachment from sd:%1 discarded").arg(Socket->socketDescriptor());
            emit newMessage(message);
        }
    }else if(fileType=="message"){
        QString mainmessage = buffer.mid(128);
        QString senderID = header.split(",")[3].split(":")[1].split(";")[0];
        QString message = QString("%1 :: %2").arg(senderID, mainmessage);
        emit newMessage(message);
    }else if(fileType == "ListOfIDs"){
        QString mainmessage = buffer.mid(128);

        QString ClinetList = mainmessage.split(":")[1];

        QStringList clients= ClinetList.split(",");

        ui->comboBox->clear();
        ui->comboBox->addItems(clients);
        ui->comboBox->addItem("server");
        ui->comboBox->addItem("broadcast");
    }
    else{
        QString message = QString("%1 :: %2").arg(Socket->socketDescriptor()).arg("error");
        emit newMessage(message);
    }
}
*/
// void MainWindow::readMessage()
// {
//     QByteArray buffer;

//     QDataStream data(Socket);
//     data.setVersion(QDataStream::Qt_6_9);
//     data.startTransaction();
//     data >> buffer;

//     if(!data.commitTransaction()){
//         QString message = QString("%1 :: Waiting for more data to come..").arg(Socket->socketDescriptor());
//         emit newMessage(message);
//         return;
//     }

//     //,destination:1231,Source:2341
//     //header style -> fileType:message,fileName:null,fileSize:%1;
//     // QString header = buffer.mid(0,128);
//     // QString fileType = header.split(",")[0].split(":")[1];



//     if (QMessageBox::Yes == QMessageBox::question(this , "Transfer file", QString("Do you want recive file from client %1 \n size file = %2 \n file name = %3 \n").arg(QString::number(Socket->socketDescriptor()),"filesize","name"))) {
//         QString filePath = QFileDialog::getSaveFileName(this , tr("save file"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+"/"+"filename", QString("File (*.%1)").arg("jpg"));

//         QFile file(filePath);

//         if (file.open(QIODevice::WriteOnly)) {
//             QByteArray main_buffer = buffer.mid(128);
//             file.write(main_buffer);
//             qint64 pendingBytes = Socket->bytesToWrite();
//             QString message = QString("INFO :: Attachment from sd:%1 successfully stored on disk under the path %2 , %3").arg(QString::number(Socket->socketDescriptor()),QString(filePath)).arg(pendingBytes);
//             emit newMessage(message);
//         }
//     }
// }


void MainWindow::readMessage()
{
    qintptr socketDescriptor = Socket->socketDescriptor();

    // Initialize transfer state for this socket if needed
    if (!transferStates.contains(socketDescriptor)) {
        transferStates[socketDescriptor] = FileTransfer();
    }

    FileTransfer& transfer = transferStates[socketDescriptor];
    QByteArray buffer = Socket->readAll();

    if (!transfer.readingFile) {
        // We're expecting header (first packet)
        if (buffer.size() >= 128) {
            QByteArray headerData = buffer.left(128);
            QString header = QString::fromUtf8(headerData).trimmed();

            // Parse header
            QStringList headerParts = header.split(",");
            if (headerParts.size() >= 3) {
                QString fileType = headerParts[0].split(":")[1];
                transfer.fileName = headerParts[1].split(":")[1];
                transfer.expectedFileSize = headerParts[2].split(":")[1].replace(";", "").toLongLong();

                if (fileType == "attachment") {
                    transfer.readingFile = true;
                    transfer.bytesReceived = 0;
                    transfer.fileData.clear();

                    // Add data after header to file buffer
                    if (buffer.size() > 128) {
                        QByteArray fileChunk = buffer.mid(128);
                        transfer.fileData.append(fileChunk);
                        transfer.bytesReceived += fileChunk.size();
                    }

                    QString message = QString("%1 :: Started receiving file: %2, Size: %3, First chunk: %4 bytes")
                                          .arg(socketDescriptor)
                                          .arg(transfer.fileName)
                                          .arg(transfer.expectedFileSize)
                                          .arg(transfer.bytesReceived);
                    emit newMessage(message);

                    // Check if file is already complete (small files)
                    if (transfer.bytesReceived >= transfer.expectedFileSize) {
                        completeFileTransfer(socketDescriptor);
                    }
                }else if(fileType == "message"){
                    // Handle text message
                    // fileType:attachment,fileName:%1,fileSize:%2;
                    QString sender = "";
                    if (headerParts.size() >= 4) {
                        sender = headerParts[3].split(":")[1].split(";")[0];
                    }

                    // Extract the message content (data after 128-byte header)
                    QByteArray messageData;
                    if (buffer.size() > 128) {
                        messageData = buffer.mid(128);
                    }

                    QString messageContent = QString::fromUtf8(messageData);

                    // Process the text message
                    QString displayMessage = QString("%1 :: Message from %2: %3")
                                                 .arg(socketDescriptor)
                                                 .arg(sender.isEmpty() ? "Unknown" : sender)
                                                 .arg(messageContent);
                    emit newMessage(displayMessage);

                    // Broadcast message to other clients if needed
                    // broadcastMessage(messageContent, sender, socketDescriptor);

                    // Reset transfer state for next message
                    transferStates.remove(socketDescriptor);
                }else if(fileType == "ListOfIDs"){
                    QString mainmessage = buffer.mid(128);

                    QString ClinetList = mainmessage.split(":")[1];

                    QStringList clients= ClinetList.split(",");

                    ui->comboBox->clear();
                    ui->comboBox->addItems(clients);
                    ui->comboBox->addItem("server");
                    ui->comboBox->addItem("broadcast");
                }
            }
        }
    } else {
        // We're receiving file data chunks (no headers in subsequent packets)
        transfer.fileData.append(buffer);
        transfer.bytesReceived += buffer.size();

        QString message = QString("%1 :: Received chunk: %2 bytes, Total: %3/%4")
                              .arg(socketDescriptor)
                              .arg(buffer.size())
                              .arg(transfer.bytesReceived)
                              .arg(transfer.expectedFileSize);
        emit newMessage(message);

        // Check if file transfer is complete
        if (transfer.bytesReceived >= transfer.expectedFileSize) {
            completeFileTransfer(socketDescriptor);
        }
    }
}


void MainWindow::completeFileTransfer(qintptr socketDescriptor)
{
    FileTransfer& transfer = transferStates[socketDescriptor];

    if (QMessageBox::Yes == QMessageBox::question(this, "Transfer file",
                                                  QString("Do you want to receive file from client %1\nSize: %2 bytes\nFile name: %3")
                                                      .arg(socketDescriptor)
                                                      .arg(transfer.expectedFileSize)
                                                      .arg(transfer.fileName))) {

        QString filePath = QFileDialog::getSaveFileName(this, tr("Save file"),
                                                        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + transfer.fileName);

        if (!filePath.isEmpty()) {
            QFile file(filePath);
            if (file.open(QIODevice::WriteOnly)) {
                // Write only the expected amount of data
                file.write(transfer.fileData.left(transfer.expectedFileSize));
                file.close();

                QString message = QString("INFO :: File received successfully:\nSocket: %1\nFile: %2\nPath: %3\nSize: %4 bytes")
                                      .arg(socketDescriptor)
                                      .arg(transfer.fileName)
                                      .arg(filePath)
                                      .arg(transfer.bytesReceived);
                emit newMessage(message);
            } else {
                QMessageBox::critical(this, "Error", "Could not save file!");
            }
        }
    }

    // Reset transfer state
    transfer = FileTransfer();

    // Or remove from map if you want to start fresh next time
    // transferStates.remove(socketDescriptor);
}

// Also handle socket disconnection to clean up state
void MainWindow::onSocketDisconnected()
{
    qintptr socketDescriptor = Socket->socketDescriptor();
    if (transferStates.contains(socketDescriptor)) {
        transferStates.remove(socketDescriptor);
    }
}

void MainWindow::saveFile(QByteArray fileBuffer, QString fileName)
{
    if (QMessageBox::Yes == QMessageBox::question(this, "Transfer file",
                                                  QString("Do you want to receive file from client %1\nSize: %2 bytes\nFile name: %3")
                                                      .arg(QString::number(Socket->socketDescriptor()))
                                                      .arg(expectedFileSize)
                                                      .arg(fileName))) {

        QString filePath = QFileDialog::getSaveFileName(this, tr("Save file"),
                                                        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + fileName);

        if (!filePath.isEmpty()) {
            QFile file(filePath);
            if (file.open(QIODevice::WriteOnly)) {
                // Write only the expected amount of data (in case we received more)
                file.write(fileBuffer.left(expectedFileSize));
                file.close();

                QString message = QString("INFO :: Attachment from sd:%1 successfully stored at %2")
                                      .arg(QString::number(Socket->socketDescriptor()))
                                      .arg(filePath);
                emit newMessage(message);
            }
        }
    }

    // Reset for next file
    fileBuffer.clear();
    expectedFileSize = 0;
    fileName.clear();
    // readingFile = false;
}
void MainWindow::on_pushButton_senddata_clicked()
{
    if(Socket){
        if(Socket->isOpen()){
            QDataStream stream(Socket);
            stream.setVersion(QDataStream::Qt_6_9);

            QString Message = ui->lineEdit_writeData->text();
            QString Target = ui->comboBox->currentText();


            QByteArray Header;
            Header.append(QString("fileType:message,fileName:null,fileSize:%1,Destination:%2;").arg(Message.size()).arg(Target.toUtf8()).toUtf8());
            Header.resize(128);

            QByteArray bytearray = Message.toUtf8();
            bytearray.prepend(Header);

            stream << bytearray;
        }else{
            QMessageBox::information(this,"Qt messager","Error : "+Socket->errorString());
        }
    }else{
        QMessageBox::information(this,"Qt messager","Error : "+ Socket->errorString());
    }
}

void MainWindow::displayError(QAbstractSocket::SocketError socketError)
{
    switch (socketError) {
    case QAbstractSocket::RemoteHostClosedError:
        break;
    case QAbstractSocket::HostNotFoundError:
        QMessageBox::information(this, "QTCPClient", "The host was not found. Please check the host name and port settings.");
        break;
    case QAbstractSocket::ConnectionRefusedError:
        QMessageBox::information(this, "QTCPClient", "The connection was refused by the peer. Make sure QTCPServer is running, and check that the host name and port settings are correct.");
        break;
    default:
        QMessageBox::information(this, "QTCPClient", QString("The following error occurred: %1.").arg(Socket->errorString()));
        break;
    }
}


void MainWindow::on_pushButton_clicked()
{
    if(Socket)
    {
        if(Socket->isOpen())
        {
            QString filePath = QFileDialog::getOpenFileName(this, ("Select an attachment"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), ("File (*.json *.txt *.png *.jpg *.jpeg)"));

            if(filePath.isEmpty()){
                QMessageBox::critical(this,"QTCPClient","You haven't selected any attachment!");
                return;
            }

            QFile m_file(filePath);
            if(m_file.open(QIODevice::ReadOnly)){

                QFileInfo fileInfo(m_file.fileName());
                QString fileName(fileInfo.fileName());


                QDataStream socketStream(Socket);
                socketStream.setVersion(QDataStream::Qt_6_9);

                QByteArray header;
                header.prepend(QString("fileType:attachment,fileName:%1,fileSize:%2;").arg(fileName).arg(m_file.size()).toUtf8());
                header.resize(128);

                QByteArray byteArray = m_file.readAll();
                byteArray.prepend(header);

                socketStream.setVersion(QDataStream::Qt_6_9);
                socketStream << byteArray;
            }else
                QMessageBox::critical(this,"QTCPClient","Attachment is not readable!");
        }
        else
            QMessageBox::critical(this,"QTCPClient","Socket doesn't seem to be opened");
    }
    else
        QMessageBox::critical(this,"QTCPClient","Not connected");
}

