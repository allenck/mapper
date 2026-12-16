#ifndef STATIONINFO_H
#define STATIONINFO_H

// Stations are some type of transit stop whether it be a Rapid Transit or railroad station or a streetcar or bus stop.
// Stations are associated with a point on a segment of a specific route type. This enables us to
// differentiate say between a streetcar stop at the same location as a subway stop.
#include "latlng.h"
#include "routetype.h"
#include <qcontainerfwd.h>
#include <qdatetime.h>
#include <qjsonarray.h>
#include <qobject.h>
class StationInfo
{
public:
    //explicit stationInfo(QObject *parent = 0);
    StationInfo();
    ~StationInfo() {}
    StationInfo(const StationInfo&);
    QString stationName;
    //QString stationSuffix; // if multiple stops exist at say the intersection of two lines, each stop can be identified with a suffix code.
    qint32 stationKey = -1;
    qint32 infoKey =0;        // key to the comments table containing descritptive text for the station.
    QDate startDate;
    QDate endDate;
    RouteType routeType =Surface;
    QString markerType;
    int segmentId = -1;
    QStringList segments; // list of segments
    void setBoardingPoints(QString);
    QString boardingPointsToString();
    void addBoardingPoint(LatLng latLng,int segmentId);
    void updateBoardingPoint(int pt, LatLng latLng, int segmentId);
    QList<QPair<int, LatLng> > *boardingPoints();
    void deleteBoardingPoint(int segmentId, int pt);
    QStringList toAroutesList(QJsonArray aRoutes);
    static QString routesTableToString(QList<int> table);
    QString jRoutesTableToString(QList<QString> table); // create jRoutesListString from table
    QString aRoutesToString();  // create jRoutesListString from stringlist aRoutesList
    void populateARoutes(QString jRouteList);
    void clearRoutes();
    void addRoute(QString route);
    bool inRoutes(QString route);
    QStringList routes(){return _routes;}
    void setRoutes(QStringList sl);
    void removeRouteAt(int i);
    QJsonArray aRoutes(){return _aRoutes;}
    void checkARoutes();
    void setLat(double lat);
    void setLng(double lng);
    void setLatLng(LatLng latLng);
    void setLatLng(double lat, double lng);
    LatLng latLng();
    double latitude();
    double longitude();

private:
    QList<QPair<int,LatLng>> _boardingPoints;
    friend class SQL;
    QJsonArray _aRoutes = QJsonArray();
    QStringList _routes;
    QString jRoutesListString; // string representation of QJsonArray, e.g ["81","82"]
    double _latitude =0;       // latitude of the station
    double _longitude =0;      // longitude of the station.
    LatLng _latLng;
};
#endif // STATIONINFO_H
