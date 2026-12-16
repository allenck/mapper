#include "stationwizard.h"
#include "dialogselectlist.h"
#include "stationinfo.h"
#include "ui_stationwizard.h"
#include "configuration.h"
#include "sql.h"
#include "webviewbridge.h"
#include <qcompleter.h>
#include <qmenu.h>
#include <qpushbutton.h>
#include <QtMath>

StationWizard::StationWizard(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::StationWizard)
{
    ui->setupUi(this);
    setModal(false);
    webViewBridge = WebViewBridge::instance();
    sql = SQL::instance();
    config = Configuration::instance();
    ui->listWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    _segmentList = QMap<int,SegmentInfo>();
    _currMode = webViewBridge->currAddMode();
    _stationNames = new QStringList();
    QList<StationInfo> stations = sql->getStations();
    for(StationInfo sti : stations)
    {
        if(sti.markerType == "BP")
            _stationNames->append(sti.stationName);
    }
    ui->txtStationName->setCompleter(new QCompleter(*_stationNames));
    ui->txtStationName->completer()->setModelSorting(QCompleter::CaseInsensitivelySortedModel);
    if( _currMode > 0)
    {
        setHelp(tr("Cannot add stations at this time."),"color:#ff8000;");
    }
    setHelp(tr("Enter the station name and date."), "color:blue;");

    connect(ui->txtStationName, &QLineEdit::editingFinished,this, [=]{
        stationNameEdited();
    });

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

    connect(webViewBridge, &WebViewBridge::bPClickedSignal,this,[=](int stationKey, int pt, int segmentId){
        boardingPointClicked(stationKey, pt, segmentId);
    });
    connect(webViewBridge, &WebViewBridge::addModeChanged, this, [=]{
        _currMode = webViewBridge->currAddMode();
        if(_currMode == 1)
        {
            //ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
            setHelp(tr("add mode not possible"), "color:red;");
            ui->txtStationName->setEnabled(false);
            btnAdd->setEnabled(false);
        } else {
            if(_currMode == 2)
                setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
            else
                setHelp(tr("Click on the map to toggle a boarding point."), "color:blue;");
            ui->txtStationName->setEnabled(true);
            btnAdd->setEnabled(true);
        }
    });
    connect(webViewBridge, &WebViewBridge::moveBPointSignal, this,[=](qint32 stationId, qint32 i, LatLng latLng, int segmentId)
    {
        addPoint(stationId, i, latLng, segmentId);

    });

    connect(webViewBridge, &WebViewBridge::segmentSelected, this, [=](int pt, int segmentId){
        segmentSelected(pt, segmentId);
    });
    btnAdd = new QPushButton(tr("Add points"));
    btnAdd->setToolTip(tr("Click to enter add point mode."));
    ui->buttonBox->addButton(btnAdd, QDialogButtonBox::ActionRole);
    connect(btnAdd,&QPushButton::clicked, this, [=](){
        if(_currMode !=1)
        {
            setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
            QVariantList objArray;
            objArray << -1 << ui->txtStationName->text()<< true;
            webViewBridge->processScript("addStation", objArray);
        }
    });
    btnDelete = new QPushButton(tr("Delete Station"),this);
    btnDelete->setToolTip(tr("Click to delete this station!"));
    ui->buttonBox->addButton(btnDelete, QDialogButtonBox::ActionRole);
    connect(btnDelete, &QPushButton::clicked, this, [=](){

        webViewBridge->processScript("deleteStation", QString::number(_sti->stationKey));
        sql->deleteStation(_sti->stationKey);
        _sti = nullptr;
        ui->listWidget->clear();
        ui->txtStationName->clear();
        ui->txtBoardingPoints->clear();
        ui->txtRoutes->clear();
        webViewBridge->setAddMode(0);
    });
    connect(sql, &SQL::segmentChanged, this, [=](const SegmentInfo si, SQL::CHANGETYPE t){
        switch (t) {
        case SQL::CHANGETYPE::ADD:
        case SQL::CHANGETYPE::MODIFY:
            _segmentList.insert(si.segmentId(), si);
            break;
        case SQL::CHANGETYPE::DELETE:
            _segmentList.remove(si.segmentId());
        default:
            break;
        }
    });
    connect(ui->listWidget, &QListWidget::customContextMenuRequested,this, [=](const QPoint& pt ){
        QListWidgetItem* item = ui->listWidget->currentItem();
        contextMenu(item, pt);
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

void StationWizard::addPoint(int stationId, int pt , LatLng latLng, int segmentId)
{
    _bDirty = true;
    if(_sti == nullptr)
    {
        if(stationId > 0 )
        {
            _sti  = sql->getStationInfo(stationId);
            QVariantList objArray;
            objArray << _sti->stationKey << _sti->stationName << _sti->boardingPoints()->count();
            for(QPair<int, LatLng> pair : *_sti->boardingPoints())
            {
                objArray << pair.second.lat() << pair.second.lon() <<  pair.first ; // segmentId and draggable
            }
            emit stationAdded(*_sti);
            webViewBridge->processScript("displayStation", objArray);
        }
        else
        {
            _sti = new StationInfo();
            _sti->stationName = ui->txtStationName->text();
            _sti->setLat(latLng.lat());
            _sti->setLng(latLng.lon());
            _sti->segmentId= segmentId;
            _sti->infoKey = 0;
            _sti->routeType = (RouteType)0;
            _sti->startDate = ui->startDate->date();
            _sti->endDate = ui->endDate->date();
            _sti->markerType = "BP";
        }
    }
    if(segmentId < 1)
    {
        QList<CP*> list = lookupSegment(latLng, 5.0);
        double closestDist = INFINITY;
        CP* closestCp=nullptr;
        foreach (CP* cp, list) {
            if(cp->closestDistance < closestDist){
                closestDist = cp->closestDistance;
                closestCp = cp;
            }
        }
        if(closestCp)
        {
            SegmentInfo newSi = closestCp->si;
            if(!_sti->segments.contains(QString::number(newSi.segmentId())))
            {
                segmentId = newSi.segmentId();
                segmentSelected(0, newSi.segmentId());
            }
        }
    }
    for(int j =0; j<_sti->boardingPoints()->count(); j++)
    {
        QPair<int, LatLng> pair = _sti->boardingPoints()->at(j);
        if(pair.second == latLng && pt != j)
        {
            qWarning() << tr("invalid boardingPoint: %1 %2. LatLng already exists %3 as pt: %4")
                              .arg(_sti->stationName).arg(pt).arg(latLng.str()).arg(j);
            pt = j;
            break;
        }
    }
    if(pt == -1 || pt > _sti->boardingPoints()->count()-1)
        _sti->addBoardingPoint(latLng,segmentId);
    for(int j =0; j<_sti->boardingPoints()->count(); j++)
    {
        QPair<int, LatLng> pair = _sti->boardingPoints()->at(j);
        if(pair.second == latLng && pt != j)
        {
            qWarning() << tr("invalid boardingPoint: %1 %2. LatLng already exists %3 as pt: %4")
                            .arg(_sti->stationName).arg(pt).arg(latLng.str()).arg(j);
            pt = j;
            break;
        }
    }
    if(pt == -1 || pt > _sti->boardingPoints()->count()-1)
        _sti->addBoardingPoint(latLng,segmentId);
    for(int j =0; j<_sti->boardingPoints()->count(); j++)
    {
        QPair<int, LatLng> pair = _sti->boardingPoints()->at(j);
        if(pair.second == latLng && pt != j)
        {
            qWarning() << tr("invalid boardingPoint: %1. LatLng already exists %2 as pt: %3").arg(pt).arg(latLng.str()).arg(j);
            pt = j;
            break;
        }
    }
    if(pt == -1 || pt >= _sti->boardingPoints()->count())
        _sti->addBoardingPoint(latLng,segmentId);
    else
        _sti->updateBoardingPoint(pt, latLng,segmentId);
    ui->txtBoardingPoints->setText(QString::number(_sti->boardingPoints()->count()));
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(true);
}

void StationWizard::stationNameEdited()
{
    _currMode = webViewBridge->currAddMode();

    QString name = ui->txtStationName->text().trimmed();
    if(ui->txtStationName->text().isEmpty())
    {
        ui->txtBoardingPoints->clear();
        ui->listWidget->clear();
        ui->lblHelp->clear();
        ui->txtRoutes->clear();
    }
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Discard)->setEnabled(true);
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);

    QList<StationInfo> list = sql->getStationsLikeName(name);
    if(list.isEmpty())
    {
        if(_currMode != 1)
        {
            setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
            QVariantList objArray;
            objArray << -1 << ui->txtStationName->text() << true;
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
        if(sti.startDate == ui->startDate->date() && sti.stationName == ui->txtStationName->text().trimmed())
        {
            QVariantList objArray;

            _sti = new StationInfo(sti);
            //if(LatLng(_sti->latitude(),_sti->longitude()).isValid())
            if(_sti->latLng().isValid())
            {
                objArray << _sti->latitude() <<_sti->longitude() << 18;
                webViewBridge->processScript("zoomTo", objArray);
            }
            objArray.clear();
            objArray << _sti->stationKey << _sti->stationName << _sti->boardingPoints()->count();
            //webViewBridge->processScript("addStation",objArray);
            for(QPair<int, LatLng> pair : *sti.boardingPoints())
            {
                objArray << pair.second.lat() << pair.second.lon() <<  pair.first ; // segmentId and draggable
            }
            webViewBridge->processScript("displayStation", objArray);
            // int i = 0;
            // //save boarding points before clear; addPoint will add them back!
            // QList<QPair<int,LatLng>>* pairs = _sti->boardingPoints();
            // _sti->boardingPoints()->clear();
            // // add saved boardingPoints to display
            // for(QPair<int, LatLng> pair : *pairs) {
            //     QVariantList objArray;
            //     objArray << _sti->stationKey << i++ << _sti->stationName << pair.second.lat() << pair.second.lon()
            //              <<  pair.first << true; // segmentId and draggable
            //     webViewBridge->processScript("addBoardingPoint",objArray);
            // }
            ui->txtBoardingPoints->setText(QString::number(_sti->boardingPoints()->count()));
            ui->listWidget->clear();
            sti.clearRoutes();
            foreach (QString segment, _sti->segments) {
                int segmentId = segment.toInt();
                SegmentInfo si = sql->getSegmentInfo(segmentId);
                QListWidgetItem* item  =new QListWidgetItem(si.description());
                item->setData(Qt::UserRole, si.segmentId());
                ui->listWidget->addItem(item);
                QList<RouteInfo*> routes = sql->getRoutes(segmentId, ui->startDate->date());
                for(RouteInfo* ri : routes)
                {
                    if(!_sti->inRoutes(ri->alphaRoute()))
                        _sti->addRoute(ri->alphaRoute());
                }
                ui->txtRoutes->setText(_sti->routes().join(" "));

            }
            ui->txtRoutes->setText(_sti->routes().join(" "));
            return;
        }
    }
    if(_currMode != 1)
    {
        setHelp(tr("Click on the map at the station's first boarding point."), "color:blue;");
        QVariantList objArray;
        objArray << -1 << ui->txtStationName->text() << true;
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
    if(_sti->routes().isEmpty())
    {
        setHelp(tr(" need at least one route. click on the nearby segment to add one."),"color:red;");
        return;
    }
    _sti->checkARoutes();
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
    _bDirty=false;
    QVariantList objArray;
    objArray << _sti->stationKey << false;
    webViewBridge->processScript("updateStation", objArray); // update station on the map with the sql station key
                                                                // and turn off dragging.
    if(!_stationNames->contains(_sti->stationName))
    {
        _stationNames->append(_sti->stationName);
        ui->txtStationName->setCompleter(new QCompleter(*_stationNames));
    }
    _sti= nullptr;
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
    ui->listWidget->clear();
    ui->txtStationName->clear();
    ui->txtBoardingPoints->clear();
    webViewBridge->processScript("addModeOff");
}

void StationWizard::closeEvent(QCloseEvent* e)
{
    if(_bDirty)
    {
        int rslt =QMessageBox::question(this, tr("Save Changes"),tr("Changes have been made to this station."
                                                                      "\n Do you wisth to save them?"),QMessageBox::Save |QMessageBox::Cancel);
        if(rslt == QMessageBox::Save)
        {
            e->ignore();
            on_Save_clicked();
        }
        _sti = nullptr;
        ui->listWidget->clear();
        ui->txtStationName->clear();
        ui->txtBoardingPoints->clear();
        ui->txtRoutes->clear();
        webViewBridge->setAddMode(0);

    }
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
    if(_currMode != 2)
        return;
    if(ui->txtStationName->text().isEmpty())
        return;
    _bDirty = true;
    SegmentInfo si = sql->getSegmentInfo(segmentId);
    QList<QListWidgetItem*> items = ui->listWidget->findItems(si.description(),Qt::MatchExactly);
    if(items.isEmpty())
    {
        QListWidgetItem* item  =new QListWidgetItem(si.description());
        item->setData(Qt::UserRole, si.segmentId());
        ui->listWidget->addItem(item);
        _sti->segments.append(QString::number(si.segmentId())+",");
        QList<RouteInfo*> routes = sql->getRoutes(si.segmentId(), ui->startDate->date());
        for(RouteInfo* ri : routes)
        {
            if(!_sti->routes().contains(ri->alphaRoute()))
            {
                // _sti->routes.append(ri->alphaRoute());
                // _sti->aRoutes.append(ri->alphaRoute());
                _sti->addRoute(ri->alphaRoute());
                ui->txtRoutes->setText(_sti->routes().join(" "));
            }
            ri->addStation(_sti);
        }
    }
    if(!_sti->segments.isEmpty() && !_sti->boardingPoints()->isEmpty())
        ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(true);

}

void StationWizard::on_Discard_clicked()
{
    webViewBridge->processScript("deleteStation", QString::number(_sti->stationKey));
    webViewBridge->processScript("addModeOff");
    emit stationRemoved(*_sti);

    ui->listWidget->clear();
    ui->txtStationName->clear();
    ui->txtBoardingPoints->clear();
    ui->txtRoutes->clear();
    _sti = nullptr;
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Save)->setEnabled(false);
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Discard)->setEnabled(false);
    _bDirty = false;
}

void StationWizard::on_delete_clicked()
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
        if(rslt == QMessageBox::No)
            return;
    }
    webViewBridge->processScript("deleteStation", QString::number(_sti->stationKey));
    webViewBridge->processScript("addModeOff");

    emit stationRemoved(*_sti);
    ;
    _sti = nullptr;
    ui->listWidget->clear();
    ui->txtStationName->clear();
    ui->txtBoardingPoints->clear();
    ui->txtRoutes->clear();
    webViewBridge->setAddMode(0);
}

void StationWizard::boardingPointClicked(int stationKey, int pt, int segmentId)
{
    if(_sti == nullptr)
    {
        _sti =sql->getStationInfo(stationKey);
        if(_sti->stationKey == -1)
        {
            return;
        }
        ui->txtStationName->setText(_sti->stationName);
        ui->startDate->setDate(_sti->startDate);
        ui->endDate->setDate(_sti->endDate);
        ui->txtBoardingPoints->setText(QString::number(_sti->boardingPoints()->count()));
        _sti->clearRoutes();
        foreach (QString segment, _sti->segments) {
            int segmentId = segment.toInt();
            SegmentInfo si = sql->getSegmentInfo(segmentId);
            ui->listWidget->addItem(si.description());
            QList<RouteInfo*> routes = sql->getRoutes(segmentId, ui->startDate->date());
            for(RouteInfo* ri : routes)
            {
                if(!_sti->inRoutes(ri->alphaRoute()))
                {
                    _sti->addRoute(ri->alphaRoute());
                }

            }
            //ui->txtRoutes->setText(_sti->routes().join(" "));
        }
        ui->txtRoutes->setText(_sti->routes().join(","));
    }
    int  rslt =  QMessageBox::question(this, tr("Discard?"), tr("Do you want to discard this boarding point?"
                                                             "\n if not, drag it to a new place on the map"),
                                     QMessageBox::Yes | QMessageBox::No);
    if(rslt == QMessageBox::Yes)
    {
        QVariantList objArray;
        objArray << stationKey << pt;
        webViewBridge->processScript("deleteBoardingPoint", objArray);
        _sti->deleteBoardingPoint(pt,segmentId);
        return;
    }
    if(segmentId == -1)
    {
        if(_sti->segments.count()==1)
        {
            for(int i =0; i < _sti->boardingPoints()->count();i++)
            {
                QVariantList objArray;
                objArray << stationKey << i << _sti->segments.at(0);
                webViewBridge->processScript("updateBoardingPoint", objArray);
            }
            _bDirty = true;
        }
        else
        {
            // more than one segment, user must select.
            QStringList list;
            foreach (QString segmentId, _sti->segments) {
                SegmentInfo si = sql->getSegmentInfo(segmentId.toInt());
                list.append(si.description());
            }
            DialogSelectList *dlg = new DialogSelectList(this);
            dlg->setList(list);
            dlg->setInstructions(tr("Select the segment that this boarding point is located on."));
            int rslt = dlg->exec();
            if(rslt == Accepted)
            {

                QVariantList objArray;
                objArray << stationKey << list.indexOf(dlg->getResult()) << _sti->segments.at(0);
                webViewBridge->processScript("updateBoardingPoint", objArray);

            }
            _bDirty = true;

        }
    }
}
QList<StationWizard::CP*> StationWizard::lookupSegment(LatLng latLng, double dMax)
{
    QList<CP*> list;
    if(_segmentList.isEmpty())
        _segmentList = sql->getSegmentInfoList();
    double perpDist = INFINITY;
    SegmentInfo closestSi;
    double distanceToClosestPoint = INFINITY;
    for(SegmentInfo si : _segmentList)
    {
        if(si._segmentId == 1)
            continue;
        StationWizard::CP* cp = findClosestPoints(si,latLng);
        if((cp->dist*1000) < dMax)
        {
            list.append(cp);
            //qDebug() << "found segment " <<  cp->si.segmentId() << " " <<  cp->si.description() << " at a distance of "
            //         <<   cp->dist*1000 << " m, closest point on segment in m is " <<  cp->closestDistance;// << " km";                                                                                                                    );
        }
        if(cp->dist < perpDist)
        {
            perpDist = cp->dist;
            closestSi = cp->si;
            distanceToClosestPoint= cp->distanceToClosestPoint;
        }
    }
    // qDebug() << tr("found segment %1 %2 at a distance of %3 m, closest point on segment is %4 m")
    //                 .arg(closestSi.segmentId())
    //                 .arg(closestSi.description())
    //                 .arg(perpDist*1000)
    //                 .arg(distanceToClosestPoint*1000);
    std::sort(list.begin(), list.end(), [](const StationWizard::CP* a, const StationWizard::CP* b) -> bool { return a->distanceToClosestPoint < b->distanceToClosestPoint; });

    return list;
}

double perpendicularDistance(LatLng p1, LatLng p2, LatLng p)
{
    double A = p1.lat() - p2.lat();
    double B = p2.lon() - p1.lon();
    double C = (p1.lon() * p2.lat()) -(p2.lon()*p1.lat());
    double d = (A*p.lon()+B*p.lat()+C)/qSqrt(A*A+B*B);
    return d;
}
StationWizard::CP* StationWizard::findClosestPoints(SegmentInfo si, LatLng point)
{
    StationWizard::CP* cp = new CP(); // result structure

    LatLng closest = LatLng();
    double distToClosest = INFINITY;
    LatLng nextClosest = LatLng();
    double distToNextClosest = INFINITY;
    foreach (LatLng latLng, si.pointList()) {
        if(!closest.isValid())
        {
            closest = latLng;
            distToClosest = SQL::distance(latLng, point);
            continue;
        }
        else
        {
            double dist = SQL::distance(latLng, point);
            if(dist < distToClosest)
            {
                nextClosest = closest;
                distToNextClosest = distToClosest;
                closest = latLng;
                distToClosest = dist;
                continue;
            }
            if(dist < distToNextClosest)
            {
                nextClosest = latLng;
                distToNextClosest = dist;
            }
            // point is further than next closest.
        }
    }
    // calculate area of triangle with base b (the two closest points on the line)
    // double a = SQL::distance(closest, point);
    // double b = SQL::distance(closest,nextClosest);
    // double c = SQL::distance(nextClosest, point);
    // double s = (a+b+c)/2; // semiperimeter
    // double A = qSqrt(s*(s-a)*(s-b)*(s-c)); // area
    // double h = (2*A)/b; // height from base b.
    double h = perpendicularDistance(closest, nextClosest,point);
    cp->dist = abs(h);
    cp->si = si;
    cp->distanceToClosestPoint = SQL::distance(closest,point);
    cp->closestPoint = closest;
    return cp;
}

void StationWizard::contextMenu(QListWidgetItem* item, QPoint pt)
{
    QMenu menu;
    QAction* act = new QAction(tr("Delete"), this);
    connect(act, &QAction::triggered, this, [=]{
        QString segmentId = item->data(Qt::UserRole).toString();
        _sti->segments.removeOne(segmentId);
        ui->listWidget->takeItem(ui->listWidget->row(item));
    });
    menu.addAction(act);
    act = new QAction("Report",this);
    connect(act, &QAction::triggered, this, [=]{
        QString text = report(item->data(Qt::UserRole).toInt());
        QMessageBox box = QMessageBox(QMessageBox::Information,tr("Report"), tr("Report of boarding point distances from segment"));
        box.setDetailedText(text);
        box.exec();
    });
    menu.addAction(act);

    act = new QAction(tr("Select segment"),this);
    connect(act, &QAction::triggered, this, [=]{
        SegmentInfo si = sql->getSegmentInfo(item->data(Qt::UserRole).toInt());
        si.displaySegment(QDate(), "#FF00FF"," ",false);
    });
    menu.addAction(act);

    menu.exec(QCursor::pos());
}

QString StationWizard::report(int segmentId)
{
    QString report;
    SegmentInfo si = sql->getSegmentInfo(segmentId);
    if(si.segmentId() < 1)
        return report;
    report.append(QString::number(si.segmentId()) + " " +si.description()+"\n");
    for(QPair<int, LatLng> pair : *_sti->boardingPoints())
    {
        CP* cp = findClosestPoints(si, pair.second);
        report.append(tr("pt %1 d = %2 m  bpSegId: %3\n").arg(pair.second.str())
                          .arg(QString ::number(cp->dist*1000.)).arg(pair.first));
    }
    return report;
}

