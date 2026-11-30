#ifndef MONITOR_H
#define MONITOR_H

#include <QObject>
#include <QModbusTcpClient>
#include <QModbusDataUnit>
#include <QModbusReply>
#include <QDebug>
class monitor : public QObject
{
    Q_OBJECT
public:
    explicit monitor(QObject *parent = nullptr);
    // 读取寄存器的函数
    void readHoldingRegisters();
    // 读取请求完成的回调
    void onReadFinished(QModbusReply* reply);

private:
    bool m_isbusy = false;


signals:
    void sendmonitor(QModbusDataUnit unit);
    void sendunit(QStringList list,int total);
};

#endif // MONITOR_H
