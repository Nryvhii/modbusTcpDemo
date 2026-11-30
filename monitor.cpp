#include "monitor.h"

monitor::monitor(QObject *parent) : QObject(parent)
{

}


void monitor::readHoldingRegisters()
{
    if(m_isbusy){
        qDebug() << "现在有请求正在进行无法查询";
        return;
    }
    QModbusDataUnit readUnit = QModbusDataUnit(QModbusDataUnit::HoldingRegisters,0,10);
    emit sendmonitor(readUnit);
    m_isbusy = true;
}

void monitor::onReadFinished(QModbusReply *reply)
{
    reply->deleteLater();
    if(reply->error() != QModbusDevice::NoError){
        qDebug() << "读取应答错误,原因:" << reply->errorString();
        m_isbusy = false;
        return;
    }
    const QModbusDataUnit unit = reply->result();
    QStringList list;
    int total = unit.valueCount();
    for(int i = 0; i < total; i++){
        list[i] = unit.value(i);
    }
    emit sendunit(list,total);
    m_isbusy = false;
}
