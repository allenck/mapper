#ifndef NEWCITYDIALOG_H
#define NEWCITYDIALOG_H

#include "bounds.h"
#include "latlng.h"
#include <QDialog>

namespace Ui {
class NewCityDialog;
}

class Connection;
class RouteInfo;
class SegmentData;
class Configuration;
class City;
class WebViewBridge;
class SQL;
class NewCityDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NewCityDialog(QWidget *parent = nullptr);
    ~NewCityDialog();
    City* newCity(City* _city) {return _city;}
signals:
    void newCityCreated(City*);

private slots:
    void onBoundsChanged();
    void on_sqlite_fn_edited();
    void on_Ok_clicked();
    void on_dateEdited();
    void verifyDb();

private:
    Ui::NewCityDialog *ui;
    WebViewBridge* webViewBridge;
    void on_cityNameEntered();
    City* _city = nullptr;
    Bounds _curCityBounds;
    Bounds _curBounds;
    int _currZoom = 0;
    bool _cityValid = false;
    bool _sqliteFnValid = false;
    bool _routeValid = false;
    bool isOk();
    Configuration* config = nullptr;
    SQL* sql = nullptr;
    SegmentData* sd = nullptr;
    RouteInfo* ri = nullptr;
    Connection* connection = nullptr;

};

#endif // NEWCITYDIALOG_H
