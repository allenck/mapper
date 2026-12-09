#ifndef CITY_H
#define CITY_H

#include <QObject>
#include "latlng.h"
#include <QUuid>
#include "bounds.h"

class Overlay;
class Connection;
class WebViewBridge;
class City : public QObject
{
 Q_OBJECT
public:
 explicit City(QObject *parent = nullptr);
 QList<Connection*> connections;
 QT_DEPRECATED QStringList connectionNames;
 QMap<QUuid, Connection*> connectionByUuid; // connections by Uuid
 QMap<QString, Connection*> connectionByDescr; // connections by description
 //QMap<Connection*, QString> descrByConnection; // descriptions by connection
 qint32 curConnectionId = 0;
 QUuid curUuid;
 qint32 curExportConnId =-1;
 qint32 curOverlayId =0;
 LatLng center;
 QString mapType = "roadmap";
 QString mapId = "";
 qint32 zoom =8;
 bool bAlphaRoutes = true;
 bool bNoPanOpt = false;
 bool bGeocoderRequest = false;
 qint32 lastRoute = 0;
 QString lastRouteName;
 QString lastRouteEndDate;
 bool bDisplayStationMarkers = false;
 bool bDisplayTerminalMarkers = false;
 bool bDisplayRouteComments = false;
 bool bDisplayRoutesForSelectedCompanies = false;
 bool bShowOverlay = false;
 bool bDisplayMapInBrowser = false;
 bool bZeroLeadingRouteNumbers = true;
 QString stationType="old";
 int  mapSource =0;
 qint32 companyKey=-1;
 //QString selectedCompanies; // comma separated list of companies selected to show in routes
 QList<int> selectedCompaniesList;
 qint32 routeSortType = 0;
 QString savedClipboard;
 bool bUserMap = false;
 QMap<QString, Overlay*>* city_overlayMap = new QMap<QString, Overlay*>();
 void addOverlay(Overlay* ov);
 void removeOverlay(Overlay* ov);
 bool isDirty();
 void setDirty(bool = true);
 //QList<Overlay*> selectedOverlays() {return overlays;}
 Bounds bounds() {return _bounds;}
 void setBounds(Bounds bounds){_bounds = bounds;}
 void setCityBounds(WebViewBridge *m_bridge);
 void setName(QString name){
  // if(_name.isEmpty())
  //    {
         _name = name;
        _label = createLabel(name);
  // }
  // else
   // throw IllegalArgumentException("city name is protected");
 }
 QString getLabel() {return _label;}

 void setNameOverride(QString name)
 {
     _name = name;
     _label = createLabel(name);
 }
 QString name() {return _name;}
 void setCenter(LatLng center);
 void setId(int id);
 void setConnectionUniqueId(QUuid connectionUniqueId){_connectionUniqueId = connectionUniqueId;}
 QUuid connectionUniqueId() {return _connectionUniqueId;}
 void addConnection(Connection*connection);
 int id(){return _id;}
 bool zeroLeadingRouteNumbers(){return bZeroLeadingRouteNumbers;}
signals:
 void connectionAdded(City* city, Connection* connection);

public slots:

private:
    Bounds _bounds;
    QUuid _connectionUniqueId;
    QString createLabel(QString name);
    int _id =-1;
    bool bDirty;
    QString _name;
    QString _label; // name with spaces change to _ and commas removed.
};

#endif // CITY_H
