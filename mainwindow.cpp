#include "mainwindow.h"
#include "ui_mainwindow.h"

MainWindow::MainWindow(QWidget *parent)
: QMainWindow(parent)
, ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    m_status = new QLabel(this);
    m_status->setPixmap(QPixmap(":/disconnected").scaled(20,20));
    ui->statusbar->addWidget(new QLabel("连接状态:"));
    ui->statusbar->addWidget(m_status);
    ui->CustomPlot->addGraph();
    ui->CustomPlot->graph(0)->setPen(QPen(Qt::red));
    ui->CustomPlot->xAxis->setRange(0, 120); // X轴显示60秒
    ui->CustomPlot->yAxis->setRange(0, 500); // 假设温度是0-500
    //ui->CustomPlot->graph(0)->rescaleValueAxis(true);//自动调节大小
    ui->CustomPlot->xAxis->setLabel("时间点");
    ui->CustomPlot->yAxis->setLabel("温度");
    //ui->CustomPlot->xAxis->setGrid(true);
    //ui->CustomPlot->yAxis->setGrid(true);
    ui->plotHistory->addGraph();
    ui->plotHistory->graph(0)->setPen(QPen(Qt::blue,2));
    QSharedPointer<QCPAxisTickerDateTime> dateTicker(new QCPAxisTickerDateTime);
    dateTicker->setDateTimeFormat("MM-dd HH:mm:ss");
    ui->plotHistory->xAxis->setTicker(dateTicker);
    ui->plotHistory->xAxis->setLabel("时间");
    ui->plotHistory->yAxis->setLabel("寄存器值");
    m_timer = new QTimer(this);
    QStringList header = {"寄存器","寄存器值"};
    ui->tableWidget->setHorizontalHeaderLabels(header);
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->exportcsv->setEnabled(false);

    db = QSqlDatabase::addDatabase("QMYSQL");
    db.setHostName("127.0.0.1");
    db.setPort(3306);
    db.setUserName("root");
    db.setPassword("4561239");
    db.setDatabaseName("modbus-test");
    bool openOk = db.open();
    if(!openOk)
    {
        qDebug() <<"数据库打开失败:"<< db.lastError().text();
    }
    else
    {
        qDebug() <<"数据库打开成功";
    }

    m_modbusClient = new QModbusTcpClient(this);
    m_modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter,"127.0.0.1");
    m_modbusClient->setConnectionParameter(QModbusDevice::NetworkPortParameter,502);
    m_modbusClient->setTimeout(800);

    connect(m_modbusClient,&QModbusDevice::stateChanged,this,&MainWindow::onStateChanged);
    connect(this,&MainWindow::senddate,this,&MainWindow::drawhistory);
    connect(m_modbusClient,&QModbusDevice::errorOccurred,this,[=](){
        qDebug() << "Modbus错误:" << m_modbusClient->errorString();
    });

    bool ret =m_modbusClient->connectDevice();
    qDebug() << "发起连接调用，返回值:" << ret;


    connect(m_timer,&QTimer::timeout,this,&MainWindow::readHoldingRegisters);
    m_isbusy = false;
}

MainWindow::~MainWindow()
{
    if(m_timer)
    {
        m_timer->stop();
    }
    if(m_modbusClient)
    {
        m_modbusClient->disconnectDevice();
    }
    delete ui;
}

void MainWindow::readHoldingRegisters()
{
    if(m_isbusy){
        qDebug() << "现在有请求正在进行无法查询";
        return;
    }
    QModbusDataUnit readUnit(QModbusDataUnit::HoldingRegisters,0,10);
    QModbusReply *reply = m_modbusClient->sendReadRequest(readUnit,1);
    if(!reply){
        qDebug() << "读取请求失败，原因:" << m_modbusClient->errorString();
        return;
    }
    m_isbusy = true;
    connect(reply, &QModbusReply::finished, this, [=](){
        onReadFinished(reply);
    });
}

void MainWindow::onReadFinished(QModbusReply* reply)
{
    reply->deleteLater();
    if(!reply)
    {
        m_isbusy = false;
        return;
    }
    if(reply->error() != QModbusDevice::NoError){
        qDebug() << "读取应答错误,原因:" << reply->errorString();
        m_isbusy = false;
        return;
    }

    const QModbusDataUnit unit = reply->result();
    QDateTime sampletime = QDateTime::currentDateTime();

    int total = unit.valueCount();
    int firstRegvalue = unit.value(0); // 提前拿第一个寄存器

    // 绘图
    int maxcount = 30;
    if(ui->CustomPlot->graph(0)->dataCount() >= maxcount){
        ui->CustomPlot->graph(0)->data()->removeBefore(ui->CustomPlot->graph(0)->data()->at(1)->key);
    }
    ui->CustomPlot->graph(0)->addData(m_xpoint, firstRegvalue);
    ui->CustomPlot->xAxis->setRange(m_xpoint - 29, m_xpoint);
    ui->CustomPlot->replot();
    m_xpoint ++;
    ui->tableWidget->setRowCount(total);
    for(int i = 0; i < total; i++){
        int reg_index = unit.startAddress() + i;
        int reg_value = unit.value(i);
        if(ui->tableWidget->item(i,0) == nullptr) ui->tableWidget->setItem(i,0,new QTableWidgetItem(QString::number(reg_index)));
        if(ui->tableWidget->item(i,1) == nullptr) ui->tableWidget->setItem(i,1,new QTableWidgetItem(QString::number(reg_value)));
        ui->tableWidget->item(i,0)->setText(QString::number(reg_index));
        ui->tableWidget->item(i,1)->setText(QString::number(reg_value));
    }
    if(firstRegvalue >= 400){
        ui->tableWidget->item(0,0)->setBackgroundColor(Qt::red);
        ui->tableWidget->item(0,1)->setBackgroundColor(Qt::red);
    }
    if(firstRegvalue < 400){
        ui->tableWidget->item(0,0)->setBackgroundColor(Qt::white);
        ui->tableWidget->item(0,1)->setBackgroundColor(Qt::white);
    }

    //数据库事务操作
    QSqlQuery query(db);
    bool tranok = query.exec("START TRANSACTION");
    if(!tranok){
        qDebug() << "开启事务失败:" << db.lastError().text();
        m_isbusy = false;
        return;
    }
    QString sql = QString("INSERT INTO temp_data(sample_time,reg_index,reg_value) VALUES(?,?,?)");
    query.prepare(sql);
    bool allsuccess = true;
    for(int i = 0; i < total; i++){
        query.bindValue(0,sampletime);
        query.bindValue(1,unit.startAddress() + i);
        query.bindValue(2,unit.value(i));
        if(!query.exec()){
            qDebug() << "单条插入失败:" << query.lastError().text();
            allsuccess = false;
            break;
        }
    }
    if(allsuccess == true) db.commit();
    else{
        db.rollback();
        qDebug() << "事务回滚，本轮数据全部放弃入库";
    }
    m_isbusy = false;
}

void MainWindow::onStateChanged(QModbusDevice::State state)
{
    qDebug() << "当前连接状态:" << state;
    if(state == QModbusDevice::ConnectedState){
        qDebug() << "连接成功" ;
        m_status->setPixmap(QPixmap(":/connected").scaled(20,20));
        QTimer::singleShot(300, this, [=](){
            m_timer->start(500);
        });
    }
    else{
        qDebug() << "连接断开";
        m_timer->stop();
    }
}

void MainWindow::drawhistory(QDateTime start, QDateTime end, int index)
{
    ui->plotHistory->graph(0)->data()->clear();
    QString sql = QString("SELECT sample_time,reg_value FROM temp_data WHERE reg_index = ? AND sample_time BETWEEN ? AND ? ORDER BY sample_time ASC");
    QSqlQuery query;
    query.prepare(sql);
    query.bindValue(0,index);
    query.bindValue(1,start);
    query.bindValue(2,end);
    bool ret = query.exec();
    if(!ret){
        qDebug() << "查询出错" << query.lastError().text();;
        return;
    }
    while (query.next()) {
        QDateTime t = query.value("sample_time").toDateTime();
        int value = query.value("reg_value").toInt();
        double time = t.toSecsSinceEpoch();
        ui->plotHistory->graph(0)->addData(time, value);
    }
    ui->plotHistory->graph(0)->rescaleAxes();
    ui->plotHistory->replot();
    ui->exportcsv->setEnabled(true);
}


void MainWindow::on_pushButton_clicked()
{
    QDateTime starttime = ui->dateTimeStart->dateTime();
    QDateTime endtime = ui->dateTimeEnd->dateTime();
    int index = ui->spinRegIndex->value();

    emit senddate(starttime,endtime,index);
}

void MainWindow::on_exportcsv_clicked()
{

    QString filepath = QFileDialog::getSaveFileName(this,"保存位置","D:\\2026code\\Demo\\ModbusTcpDemo\\数据存放\\新建文本.csv","csv 文件(*.csv)");
    if(filepath.isEmpty()) return;

    QDateTime starttime = ui->dateTimeStart->dateTime();
    QDateTime endtime = ui->dateTimeEnd->dateTime();
    int index = ui->spinRegIndex->value();
    QString sql = QString("SELECT sample_time,reg_value FROM temp_data WHERE reg_index = ? AND sample_time BETWEEN ? AND ? ORDER BY sample_time ASC");
    QSqlQuery query;
    query.prepare(sql);
    query.bindValue(0,index);
    query.bindValue(1,starttime);
    query.bindValue(2,endtime);

    QFile file(filepath);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text)){
        QMessageBox::critical(this,"错误","该文件无法打开");
        return;
    }
    file.write(QString("采样时间,寄存器值\n").toLocal8Bit());
    bool ret = query.exec();
    if(!ret){
        qDebug() << "查询出错" << query.lastError().text();;
        return;
    }
    while(query.next()){
          QString time = query.value("sample_time").toDateTime().toString("yyyy-MM-dd hh:mm:ss");
          int value = query.value("reg_value").toInt();
          file.write(QString("%1,%2\n").arg(time).arg(value).toLocal8Bit());
    }
    file.close();
    QMessageBox::information(this, "成功", "数据已导出到:\n" + filepath);
}
