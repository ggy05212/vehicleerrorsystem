#include "mainwindow.h"
#include "ui_mainwindow.h"

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    this->setWindowTitle("故障库管理系统");

    // 初始化数据库连接
    if (!DBHelper::getInstance()->openConnection()) {
        QMessageBox::critical(this, "错误", "数据库连接失败！");
        close();
        return;
    }

    // 初始化故障列表表格
    initFaultTable();

    // 加载故障数据
    loadFaultData();
    //加载combocheck
    loadVehicleModelCombo();
    loadFaultStatusCombo();
    loadFaultTypeCombo();

    // 绑定按钮点击事件
    connect(ui->btnAddFault, &QPushButton::clicked, this, &MainWindow::onAddFault);
    connect(ui->btnQueryFault, &QPushButton::clicked, this, &MainWindow::onQueryFault);
    connect(ui->btnDeleteFault, &QPushButton::clicked, this, &MainWindow::onDeleteFault);
    //双击显示详细信息
    connect(ui->tableFault, &QTableWidget::cellDoubleClicked, this, &MainWindow::onTableFaultCellDoubleClicked);
}


void MainWindow::onTableFaultCellDoubleClicked(int row, int column)
{
    Q_UNUSED(column);
    int faultId = -1; // 无效默认值

    // 1. 检查行索引是否有效
    if (row < 0 || row >= ui->tableFault->rowCount()) {
        qWarning() << "行索引越界：" << row;
        return;
    }

    // 2. 获取第0列单元格（存储了fault.id的自定义数据）
    QTableWidgetItem* item = ui->tableFault->item(row, 0);
    if (item == nullptr) {
        qWarning() << "第" << row << "行第0列单元格为空";
        return;
    }

    // 3. 读取自定义数据中的fault.id（无需文本转换）
    QVariant var = item->data(Qt::UserRole);
    if (var.isValid() && var.canConvert<int>()) {
        faultId = var.toInt();
    } else {
        qWarning() << "第" << row << "行第0列未存储有效fault.id";
    }
    FaultInfo fault;
    QSqlQuery query(DBHelper::getInstance()->getDatabase());
    query.prepare(R"(
        SELECT fi.*, vm.brand || '-' || vm.series || '-' || vm.model_year AS vehicle_model_name
        FROM fault_info fi
        LEFT JOIN vehicle_model vm ON fi.vehicle_model_id = vm.id
        WHERE fi.id = :id
    )");
    query.bindValue(":id", faultId);
    if(query.exec()&&query.next()){
     fault.vehicleModelName = query.value("vehicle_model_name").toString(); 
    }
    //详细窗口
    FaultDetailDialog faultdetaildialog(this);
    faultdetaildialog.setFaultInfo(fault);
    faultdetaildialog.exec();

}

MainWindow::~MainWindow()
{
    DBHelper::getInstance()->closeConnection();
    delete ui;
}


//初始化表格
void MainWindow::initFaultTable()
{
    QStringList headers = {
        "故障编号", "车型", "故障类型", "故障状态",
        "故障描述", "发生里程", "发生时间", "处理人"
    };
    ui->tableFault->setColumnCount(headers.size());
    ui->tableFault->setHorizontalHeaderLabels(headers);
    // 设置表格属性
    ui->tableFault->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableFault->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableFault->horizontalHeader()->setStretchLastSection(true);
}


//调用loadFaultData
void MainWindow::loadFaultData()
{
    loadFaultData("", "", "");
}


//添加故障
void MainWindow::onAddFault()
{
    // 弹出新增故障表单窗口
    FaultAddDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        FaultInfo fault = dialog.getFaultInfo();
        fault.faultNo = FaultDao::generateFaultNo(); // 生成故障编号
        if (FaultDao::addFault(fault)) {
            QMessageBox::information(this, "成功", "故障新增成功！");
            loadFaultData(); // 刷新列表
        } else {
            QMessageBox::critical(this, "失败", "故障新增失败！");
        }
    }
}


//查询故障
void MainWindow::onQueryFault()
{
    // 获取筛选条件
    QString modelCode = ui->comboModel->currentData().toString();
    QString statusCode = ui->comboStatus->currentData().toString();
    QString typeCode = ui->comboType->currentData().toString();

    // 调用带参的loadFaultData，传入筛选参数
    loadFaultData(modelCode, statusCode, typeCode);
}


//删除故障
void MainWindow::onDeleteFault()
{
    // 获取选中行
    int row = ui->tableFault->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请选择要删除的故障！");
        return;
    }
    // 获取故障ID
    // 读取选中行第0列单元格绑定的故障ID
    QTableWidgetItem *item = ui->tableFault->item(row, 0);
    if (!item) { // 防空判断
        QMessageBox::warning(this, "提示", "选中行无数据！");
        return;
    }
    qint64 faultId = item->data(Qt::UserRole).toLongLong();

    // 确认删除
    if (QMessageBox::question(this, "确认", "是否删除选中的故障？") != QMessageBox::Yes) {
        return;
    }

    if (FaultDao::deleteFault(faultId)) {
        QMessageBox::information(this, "成功", "故障删除成功！");
        loadFaultData(); // 刷新列表
    } else {
        QMessageBox::critical(this, "失败", "故障删除失败！");
    }
}


void MainWindow::loadFaultData(const QString &modelCode, const QString &statusCode, const QString &typeCode)
{
    // 清空表格
    ui->tableFault->setRowCount(0);

    // 查询故障数据
    QList<FaultInfo> faultList = FaultDao::queryFault(modelCode, statusCode, typeCode);

    // 填充表格
    for (int i = 0; i < faultList.size(); ++i) {
        const FaultInfo& fault = faultList[i];
        ui->tableFault->insertRow(i);
        ui->tableFault->setItem(i, 0, new QTableWidgetItem(fault.faultNo));
        ui->tableFault->setItem(i, 1, new QTableWidgetItem(fault.vehicleModelName));
        ui->tableFault->setItem(i, 2, new QTableWidgetItem(fault.faultTypeName));
        ui->tableFault->setItem(i, 3, new QTableWidgetItem(fault.faultStatusName));
        ui->tableFault->setItem(i, 4, new QTableWidgetItem(fault.faultDesc));
        ui->tableFault->setItem(i, 5, new QTableWidgetItem(QString::number(fault.occurMileage)));
        ui->tableFault->setItem(i, 6, new QTableWidgetItem(fault.occurTime.toString("yyyy-MM-dd HH:mm")));
        ui->tableFault->setItem(i, 7, new QTableWidgetItem(fault.handler));

        // 存储故障ID到行数据
        ui->tableFault->item(i, 0)->setData(Qt::UserRole, QVariant::fromValue(fault.id));
    }
}


//车型下拉框
void MainWindow::loadVehicleModelCombo()
{
    QSqlDatabase db = DBHelper::getInstance()->getDatabase();
    if (!db.isOpen()) {
        qDebug() << "数据库未打开";
        return;
    }

    QSqlQuery query(db);
    // 使用 || 兼容 SQLite 拼接字符串
    QString sql = "SELECT id, model_code, brand || '-' || series AS model_name FROM vehicle_model";
    if (!query.exec(sql)) {
        qDebug() << "查询失败：" << query.lastError().text();
        return;
    }

    ui->comboModel->clear();
    ui->comboModel->addItem("全部", ""); // 先添加“全部”

    while (query.next()) {
        QString code = query.value("model_code").toString();
        QString name = query.value("model_name").toString();
        // 验证数据有效性
        if (name.isEmpty()) {
            qDebug() << "无效车型名称，编码：" << code;
            continue;
        }
        ui->comboModel->addItem(name, code);
        qDebug() << "添加车型：" << name << "（编码：" << code << "）";
    }

    // 确认下拉框条目数量
    qDebug() << "下拉框条目总数：" << ui->comboModel->count();
}
//void MainWindow::loadVehicleModelCombo()
//{
//    QSqlQuery query(DBHelper::getInstance()->getDatabase());
//    query.exec("SELECT id, model_code, CONCAT(brand, '-', series) AS model_name FROM vehicle_model");
//    ui->comboModel->clear();
//    ui->comboModel->addItem("全部","");
//    while (query.next()) {
//        int id = query.value("id").toInt();
//        QString code = query.value("model_code").toString();
//        qDebug() << "车型code：" << code; // 检查是否为空
//        QString name = query.value("model_name").toString();
//        qDebug() << "车型名称：" << name; // 检查是否为空
//        ui->comboModel->addItem(name, code); // 显示名称，存储编码
//    }
//}

// 加载故障状态下拉框
void MainWindow::loadFaultStatusCombo()
{
    QSqlQuery query(DBHelper::getInstance()->getDatabase());
    query.exec("SELECT id, status_code, status_name FROM fault_status WHERE is_valid=1");
    ui->comboStatus->clear();
    ui->comboStatus->addItem("全部", "");
    while (query.next()) {
        QString name = query.value("status_name").toString();
        QString code = query.value("status_code").toString();
        ui->comboStatus->addItem(name, code);
    }
}

// 加载故障类型下拉框
void MainWindow::loadFaultTypeCombo()
{
    QSqlQuery query(DBHelper::getInstance()->getDatabase());
    query.exec("SELECT id, type_code, type_name FROM fault_type WHERE is_valid=1");
    ui->comboType->clear();
    ui->comboType->addItem("全部", "");
    while (query.next()) {
        QString name = query.value("type_name").toString();
        QString code = query.value("type_code").toString();
        ui->comboType->addItem(name, code);
    }
}
