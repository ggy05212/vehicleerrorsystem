#include "FaultDetailDialog.h"
#include "ui_FaultDetailDialog.h"

FaultDetailDialog::FaultDetailDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::FaultDetailDialog)
{
    ui->setupUi(this);
    this->setWindowTitle("详细信息");       // 窗口标题
    this->setFixedSize(550, 650);          // 固定窗口大小（防止拉伸变形）
    this->setModal(true);                  // 模态窗口（阻塞父窗口操作）
}

FaultDetailDialog::~FaultDetailDialog()
{
    delete ui;
}

void FaultDetailDialog::setFaultInfo(const FaultInfo &fault)
{
ui->vehicle_label->setText(fault.vehicleModelName);
}
