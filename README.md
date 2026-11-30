项目名称：基于 Qt/C++ 的工业级 Modbus 实时监控系统

技术栈：Qt5、C++、QModbusTcpClient、MySQL、QCustomPlot、QSqlDatabase

核心亮点：

采用异步非阻塞机制读取 Modbus 寄存器，配合 is_busy 状态锁防止高并发下的请求堆积。

基于 QCustomPlot 实现高频数据的实时动态滚动渲染，并通过 removeBefore 优化数据点，防止内存溢出。

引入 MySQL 事务（Transaction） 批量持久化采集数据，保证数据一致性，防止脏数据写入。

集成 QSS 动态样式，实现异常数据（>400）的实时高亮报警，支持历史数据回放与 CSV 报表导出。
