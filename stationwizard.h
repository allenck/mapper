#ifndef STATIONWIZARD_H
#define STATIONWIZARD_H

#include <QDialog>

namespace Ui {
class StationWizard;
}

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

private slots:
    void addPoint(int stationKey, double, LatLng latLng, int segmentId);
    void segmentSelected(int pt, int segmentId);
    void on_Discard_clicked();
    void on_Save_clicked();
    void boardingPointClicked(int stationKey, int pt, int segmentId);

signals:
    void stationAdded(StationInfo sti);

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
};

#endif // STATIONWIZARD_H
