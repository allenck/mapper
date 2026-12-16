#ifndef STATIONWIZARD_H
#define STATIONWIZARD_H

#include "segmentinfo.h"
#include <QDialog>
#include <qlistwidget.h>

namespace Ui {
class StationWizard;
}

class SegmentInfo;
class LatLng;
class StationInfo;
class Configuration;
class SQL;
class WebViewBridge;
class StationWizard : public QDialog
{
    Q_OBJECT

public:
    explicit StationWizard(QWidget *parent = nullptr);
    ~StationWizard();
    void setHelp(QString text, QString color);
    void setStartDate(QDate startDate);
    void setEndDate(QDate endDate);
    class CP
    {
    public:
        CP(){dist=INFINITY;}
        ~CP(){};
        CP(const CP& o){si = o.si; dist = o.dist;}
        SegmentInfo si;
        double dist =INFINITY;
        LatLng closestPoint;
        double distanceToClosestPoint = INFINITY;
        double closestDistance;
    };

private slots:
    void addPoint(int stationKey, int, LatLng latLng, int segmentId);
    void segmentSelected(int pt, int segmentId);
    void on_Discard_clicked();
    void on_Save_clicked();
    void boardingPointClicked(int stationKey, int pt, int segmentId);
    void on_delete_clicked();

signals:
    void stationAdded(StationInfo sti);
    void stationRemoved(StationInfo sti);

private:
    Ui::StationWizard *ui;
    Configuration* config = nullptr;
    SQL* sql = nullptr;
    WebViewBridge* webViewBridge = nullptr;
    StationInfo* _sti = nullptr;
    int _currMode=-1;
    void stationNameEdited();
    void closeEvent(QCloseEvent *event)override;
    bool _bDirty= false;
    QPushButton* btnAdd = nullptr;
    QPushButton* btnDelete = nullptr;
    QList<CP *> lookupSegment(LatLng latlng, double dMax);
    QMap<int,SegmentInfo> _segmentList;
    CP* findClosestPoints(SegmentInfo si, LatLng);
    void contextMenu(QListWidgetItem* item, QPoint pt);
    QString report(int segmentId);
    QStringList* _stationNames =nullptr;

};

#endif // STATIONWIZARD_H
