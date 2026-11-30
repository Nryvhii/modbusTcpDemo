#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QModbusTcpClient>
#include <QModbusDataUnit>
#include <QModbusReply>
#include <QDebug>
#include <QLabel>
#include <QTimer>
#include <QThread>
#include "monitor.h"
#include "qcustomplot.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();


private slots:
    // 读取寄存器的函数
    void readHoldingRegisters();
    // 读取请求完成的回调
    void onReadFinished(QModbusReply* reply);

    // 连接状态变化回调
    void onStateChanged(QModbusDevice::State state);
    void drawhistory(QDateTime start,QDateTime end,int index);



    void on_pushButton_clicked();

    void on_exportcsv_clicked();

signals:
    void sendreply(QModbusReply *reply);
    void senddate(QDateTime start,QDateTime end,int index);

private:
    Ui::MainWindow *ui;
    QModbusTcpClient* m_modbusClient;
    QLabel *m_status;
    QTimer *m_timer;
    bool m_isbusy = false;
    int m_xpoint = 0;
    QSqlDatabase db;

};
#endif // MAINWINDOW_H
