#include "stationwizard.h"
#include "ui_stationwizard.h"
#include "configuration.h"
#include "sql.h"
#include "webviewbridge.h"
#include <qpushbutton.h>

StationWizard::StationWizard(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::StationWizard)
{
    ui->setupUi(this);
    setModal(false);
    webViewBridge = WebViewBridge::instance();
    sql = SQL::instance();
    config = Configuration::instance();

    _currMode = webViewBridge->currAddMode();
    if( _currMode > 0)
    {
        setHelp(tr("Cannot add stations at this time."),"color:#ff8000;");
    }
    setHelp(tr("Enter the station name and date."), "color:blue;");

    connect(ui->txtStationName, &QLineEdit::editingFinished,this, [=]{
        stationNameEdited();
    });

    //connect(webViewBridge, SIGNAL(addPointSignal(int,double,double)), this, SLOT(addPoint(int,double,double)));
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Discard)->setEnabled(false);


    connect(ui->buttonBox->button(QDialogButtonBox::StandardButton::Close), &QPushButton::clicked, [=]{
        webViewBridge->setAddMode(0);
        close();
    });

    connect(ui->buttonBox->button(QDialogButtonBox::StandardButton::Save), &QPushButton::clicked, [=]{
        on_Save_clicked();
    });
    connect(ui->buttonBox->button(QDialogButtonBox::StandardButton::Discard), &QPushButton::clicked, [=]{
        on_Discard_clicked();
    });

    connect(webViewBridge, &WebViewBridge::bPClickedSignal,this,[=](int stationKey, int pt){
        boardingPointClicked(stationKey, pt);
    });
    connect(webViewBridge, &WebViewBridge::addModeChanged, this, [=]{
        _currMode = webViewBridge->currAddMode();
        if(_currMode < 1)
        {
            ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
            setHelp(tr("add mode not possible"), "color:red;");
        } else {
            if(_currMode == 2)
                setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
            else
                setHelp(tr("Click on the map to toggle a boarding point boarding point."), "color:blue;");
        }
    });
    connect(webViewBridge, &WebViewBridge::moveBPointSignal, this,[=](qint32 stationId, qint32 i, double lat, double lng)
    {
        addPoint(i, lat, lng);
        // if(_currMode == 2)
        //     webViewBridge->setAddMode(3); // now additional boarding points will be added
    });
    connect(webViewBridge, &WebViewBridge::segmentSelected, this, [=](int pt, int segmentId){
        segmentSelected(pt, segmentId);
    });
    QPushButton* btnAdd = new QPushButton(tr("Add points"));
    btnAdd->setToolTip(tr("Click to enter add point mode."));
    ui->buttonBox->addButton(btnAdd, QDialogButtonBox::ActionRole);
    connect(btnAdd,&QPushButton::clicked, this, [=](){
        if(_currMode !=1)
        {
            setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
            QVariantList objArray;
            objArray << -1 << ui->txtStationName->text();
            webViewBridge->processScript("addStation", objArray);
        }
    });
}

StationWizard::~StationWizard()
{
    delete ui;
}

void StationWizard::setHelp(QString text, QString color)
{
    ui->lblHelp->setStyleSheet(color);
    ui->lblHelp->setText(text);
}

void StationWizard::addPoint(int pt ,double lat,double lng)
{
    LatLng latLng = LatLng(lat, lng);
    if(_sti == nullptr)
    {
        _sti = new StationInfo();
        _sti->stationName = ui->txtStationName->text();
        _sti->latitude = lat;
        _sti->longitude = lng;
        _sti->infoKey = 0;
        _sti->routeType = (RouteType)0;
        _sti->startDate = ui->startDate->date();
        _sti->endDate = ui->endDate->date();
        _sti->markerType = "BP";
    }
    //LatLng old = _sti->boardingPoints()->at(pt);
    //qDebug() << old.toString() << " replaced by " << latLng.toString();
    if(pt < _sti->boardingPoints()->count())
        _sti->updateBoardingPoint(pt, latLng);
    else
        _sti->addBoardingPoint(latLng);
    ui->txtBoardingPoints->setText(QString::number(_sti->boardingPoints()->count()));
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(true);
}


void StationWizard::stationNameEdited()
{
    QString name = ui->txtStationName->text().trimmed();
    if(ui->txtStationName->text().isEmpty())
    {
        ui->txtBoardingPoints->clear();
        ui->listWidget->clear();
        ui->lblHelp->clear();
        ui->txtRoutes->clear();
    }
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Discard)->setEnabled(true);

    QList<StationInfo> list = sql->getStationsLikeName(name);
    if(list.isEmpty())
    {
        if(_currMode < 1)
        {
            setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
            QVariantList objArray;
            objArray << -1 << ui->txtStationName->text();
            webViewBridge->processScript("addStation", objArray);
            _sti = new StationInfo();
            _sti->stationName = ui->txtStationName->text().trimmed();
            _sti->startDate = ui->startDate->date();
            _sti->endDate = ui->endDate->date();
            _sti->infoKey = 0;
            _sti->routeType = (RouteType)0;
            _sti->markerType = "BP";
        }
    }
    foreach(StationInfo sti, list)
    {
        if(sti.startDate == ui->startDate->date())
        {
            _sti = new StationInfo(sti);
            QVariantList objArray;
            objArray << _sti->stationKey << _sti->stationName;
            webViewBridge->processScript("addStation",objArray);

            int i = 0;
            foreach(LatLng latLng, *_sti->boardingPoints()) {
                QVariantList objArray;
                objArray << _sti->stationKey << i++ << _sti->stationName << latLng.lat() << latLng.lon();
                webViewBridge->processScript("addBoardingPoint",objArray);
            }
            ui->listWidget->clear();
            sti.routes.clear();
            foreach (QString segment, _sti->segments) {
                int segmentId = segment.toInt();
                SegmentInfo si = sql->getSegmentInfo(segmentId);
                ui->listWidget->addItem(si.description());
                QList<RouteInfo*> routes = sql->getRoutes(segmentId, ui->startDate->date());
                for(RouteInfo* ri : routes)
                {
                    if(!_sti->routes.contains(ri->alphaRoute()))
                        _sti->routes.append(ri->alphaRoute());
                }
                ui->txtRoutes->setText(_sti->routes.join(" "));

            }
            ui->txtRoutes->setText(_sti->routes.join(","));

        }
    }
}

void StationWizard::on_Save_clicked()
{
    if(ui->txtStationName->text().isEmpty())
    {
        setHelp(tr("enter a station name."), "color:red;");
        return;
    }
    if(_sti->boardingPoints()->count() < 1)
    {
        setHelp(tr("need at least one boarding point."), "color:red;");
        return;
    }
    if(_sti->stationKey < 0)
    {
        if(!sql->addStation(_sti))
        {
            setHelp(tr("add failed"), "color:red;");
            return;
        }
    }
    else
    {
        if(!sql->updateStation(_sti))
        {
            setHelp(tr("update failed"), "color:red;");
            return;
        }
    }
    setHelp(tr("station %1 saved").arg(_sti->stationName), "color:green;");
    QVariantList objArray;
    objArray << _sti->stationKey;
    webViewBridge->processScript("updateStationKey", objArray); // update station on the map with the sql station key
    _sti= nullptr;
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
    ui->listWidget->clear();
    ui->txtStationName->clear();
    ui->txtBoardingPoints->clear();

}

void StationWizard::closeEvent(QCloseEvent* e)
{
    webViewBridge->setAddMode(0);
    _sti = nullptr;
    close();
}

void StationWizard::setStartDate(QDate startDate)
{
    ui->startDate->setDate(startDate);
}

void StationWizard::setEndDate(QDate endDate)
{
    ui->endDate->setDate(endDate);
}

void StationWizard::segmentSelected(int pt, int segmentId)
{
    SegmentInfo si = sql->getSegmentInfo(segmentId);
    QList<QListWidgetItem*> items = ui->listWidget->findItems(si.description(),Qt::MatchExactly);
    if(items.isEmpty())
    {
        ui->listWidget->addItem(si.description());
        _sti->segments.append(QString::number(si.segmentId())+",");
        QList<RouteInfo*> routes = sql->getRoutes(si.segmentId(), ui->startDate->date());
        for(RouteInfo* ri : routes)
        {
            if(!_sti->routes.contains(ri->alphaRoute()))
            {
                _sti->routes.append(ri->alphaRoute());
                ui->txtRoutes->setText(_sti->routes.join(" "));
            }
            ri->addStation(_sti);
        }
    }
}

void StationWizard::on_Discard_clicked()
{
    if(_sti->stationKey >0)
    {
        int rslt = QMessageBox::question(this, tr("Discard:"), tr("Do you  want to permanently delete this station?"),
                                         QMessageBox::Yes | QMessageBox::No);
        if(rslt == QMessageBox::Yes)
        {
            if(!sql->deleteStation(_sti->stationKey))
            {
                setHelp(tr("delete station failed"),"color:red;");
                return;
            }
        }
    }
    QVariantList objArray;
    objArray << _sti->stationKey;
    webViewBridge->processScript("deleteStation", objArray);
    ui->listWidget->clear();
    ui->txtStationName->clear();
    ui->txtBoardingPoints->clear();
    ui->txtRoutes->clear();
    _sti = nullptr;
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Discard)->setEnabled(false);

}

void StationWizard::boardingPointClicked(int stationKey, int pt)
{
    int  rslt =  QMessageBox::question(this, tr("Discard?"), tr("Do you want to discard this boarding point?"
                                                             "\n if not, drag it to a new place on the map"),
                                     QMessageBox::Yes | QMessageBox::No);
    if(rslt == QMessageBox::Yes)
    {
        QVariantList objArray;
        objArray << stationKey << pt;
        webViewBridge->processScript("deleteBoardingPoint", objArray);
        _sti->deleteBoardingPoint(pt);
    }
}
