#include "stationinfo.h"

StationInfo::StationInfo() {
    stationKey = -1;
}
StationInfo::StationInfo(const StationInfo& o)
{
    _routes = o._routes;
    stationName =o.stationName;
    //stationSuffix = o.stationSuffix; // if multiple stops exist at say the intersection of two lines, each stop can be identified with a suffix code.
    latitude = o.latitude;       // latitude of the station
    longitude = o.longitude;      // longitude of the station.
    stationKey = o.stationKey;
    infoKey = o.infoKey;        // key to the comments table containing descritptive text for the station.
    startDate = o.startDate;
    endDate = o.endDate;
    routeType = o.routeType;
    markerType = o.markerType;
    segmentId = o.segmentId;
    segments = o.segments;
    _boardingPoints = o._boardingPoints;
    jRoutesListString = o.jRoutesListString;
    _aRoutes = o._aRoutes;
}

void StationInfo::addBoardingPoint(LatLng latLng,int segmentId) {
    _boardingPoints.append(QPair<int, LatLng>(segmentId,latLng));
}

void StationInfo::updateBoardingPoint(int pt, LatLng latLng, int segmentId){
    //_boardingPoints.replace(pt,latLng);
    QPair<int, LatLng> p = QPair<int, LatLng>(segmentId, latLng);
    _boardingPoints.replace(pt, p);

}

QList<QPair<int, LatLng>> *StationInfo::boardingPoints(){
    return &_boardingPoints;
}

void StationInfo::deleteBoardingPoint(int segmentId, int pt){
    _boardingPoints.removeAt(pt);
}

QString StationInfo::boardingPointsToString()
{
    QString result;
    for(QPair<int, LatLng> p: _boardingPoints)    {
        result.append(QString::number(p.first)+",");
        result.append(p.second.str());
        result.append(",");
    }
    result.chop(1);
    return result;
}

// boarding points are stored as repeated segmentId,lat.lng, ...
void StationInfo::setBoardingPoints(QString in)
{
    _boardingPoints.clear();

    QStringList sl = in.split(",");
    int segmentId;
    int i = 0;
    while (i < sl.count())
    {
        if(sl.at(i).contains("."))
        {
            // no segment Id, assume -1
            segmentId = -1;
            _boardingPoints.append(QPair<int, LatLng>(segmentId,LatLng(sl.at(i).toDouble(),sl.at(i+1).toDouble())));
            i+=2;
        }
        else {
            segmentId = sl.at(i).toInt();
            _boardingPoints.append(QPair<int, LatLng>(segmentId,LatLng(sl.at(i+1).toDouble(),sl.at(i+2).toDouble())));
            i+=3;
        }
    }
}
QStringList StationInfo::toAroutesList(QJsonArray aRoutes)
{
    QStringList list;
    QVariantList vl = aRoutes.toVariantList();
    foreach (QVariant v, vl) {
        list.append(v.toString());
    }
    return list;
}

void StationInfo::populateARoutes(QString jRouteList)
{
    if(jRouteList.isEmpty() || !(jRouteList.startsWith('[') && jRouteList.endsWith("]")))
        return;
    QString listOfStrings = jRouteList.mid(1, jRouteList.length()-2); // strip off [ & ]
    QStringList sl = listOfStrings.split(",");
    foreach (QString s, sl) {
        if(s.startsWith("\"") && s.endsWith("\""))
        {
            QString s1 = s.mid(1, s.length()-2);
            // aRoutes.append(s1);
            // routes.append(s1);
            addRoute(s1);
        }
    }
}


/*static*/ QString StationInfo::routesTableToString(QList<int> table)
{
    QString routeList;
    foreach (int route, table) {
        if(route < 1)
            continue;
        routeList.append(QString::number(route));
        routeList.append(",");
    }
    routeList.chop(1);
    return routeList;
}

QString StationInfo::jRoutesTableToString(QList<QString> table){
    QString routeList = "[";
    foreach (QString aRoute, table) {
        routeList.append("\"" + aRoute + "\"");
        routeList.append(",");
        _aRoutes.append(aRoute);
    }
    routeList.chop(1);
    routeList.append("]");
    _aRoutes = QJsonArray::fromStringList(table);
    return routeList;
}

QString StationInfo::aRoutesToString()
{
    QString routeList = "[";
    QVariantList vl = _aRoutes.toVariantList();
    foreach (QVariant aRoute, vl) {
        routeList.append("\"" + aRoute.toString() + "\"");
        routeList.append(",");
    }
    routeList.chop(1);
    routeList.append("]");
    return routeList;
}
void StationInfo::clearRoutes()
{
    _routes.clear();
    _aRoutes.empty();
}
void StationInfo::addRoute(QString route)
{
    if(route.isEmpty())
        return;
    _routes.append(route);
    _aRoutes.append(route);
}
bool StationInfo::inRoutes(QString route)
{
    return _routes.contains(route);
}

void StationInfo::setRoutes(QStringList sl)
{
    _routes = sl;
}
void StationInfo::removeRouteAt(int i)
{
    _routes.removeAt(i);
}
void StationInfo::checkARoutes()
{
    foreach(QString alphaRoute, _routes)
    {
        if(!_aRoutes.contains(alphaRoute))
            _aRoutes.append(alphaRoute);
    }
    jRoutesListString = aRoutesToString();
}