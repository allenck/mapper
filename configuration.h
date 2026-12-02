#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#include <QObject>
#include <QSettings>
//#include <iostream>
#include <QDebug>
#include "city.h"
#include "connection.h"
#include "qapplication.h"
#include "qobject.h"
#include <QFont>
#include <QMetaType>
#include <QPair>
#include <QDataStream>
#include <QString>
#include <QPalette>

using IntPair = QPair<QString, bool>;
Q_DECLARE_METATYPE(IntPair)

// Forward declarations (tells the compiler these exist globally)
QDataStream &operator<<(QDataStream &out, const IntPair &pair);
QDataStream &operator>>(QDataStream &in, IntPair &pair);

class SecureVault;
class Configuration;
class SQL;
class ODBCUtil;
struct query
{
 bool b_stop_query_on_error = false;
 bool b_sql_execute_after_loading = false;
 QString s_query_path;
 QByteArray geometry;
};

struct routeView
{
  QList<QVariant> hiddenColumns;
  QList<QVariant> movedColumns;
  QByteArray state;
  int columnCount;
};

struct streetView
{
    QByteArray state;
    QList<int> colWidths;
};

struct dupSegmentView
{
    QByteArray state;
};

struct routeCommentsDlg
{
    QByteArray state;
    QByteArray geometry;
    QList<QVariant> hiddenColumns;
    int columnCount;
};

struct dlgUpdateStreets
{
    QByteArray state;
    QList<int> colWidths;
    QByteArray geometry;
    QString text1;
    QString text2;
    QDate date;
};

struct editCityDialog
{
    QByteArray state;
    QList<int> colWidths;
    QByteArray geometry;
};

class Configuration : public QObject
{
 Q_OBJECT
public:
 City* currCity = nullptr;
 Connection* currConnection = nullptr;
 void getSettings();    // old
 void getSettings2();
 //void saveOldSettings();   // old
 void saveSettings2();
 void saveSettings() {saveSettings2();}
 const QList<City*> cityList(){return cityMap.values();}
 void setOverlay(Overlay* ov);
 void addCity(City*);
 City* getCity(QString cityName){return cityMap.value(cityName);}

 QString listToString(QList<int>);
 QList<int> stringToList(QString);
 bool buildOverlayLists();
 bool removeCity(QString name);

 //QList<City*> cityList;
 QMap<QString, Overlay*>* overlayMap = new QMap<QString, Overlay*>();
 qint32 currentCityId=-1;
 query q;
 streetView sv;
 routeView rv;
 dupSegmentView dsv;
 dlgUpdateStreets dus;
 editCityDialog ecd;
 routeCommentsDlg rcd;
 static Configuration* instance();
 bool bDisplayWebDebug = false;
 bool bRunInBrowser = false;
 bool bShowGMFeatures =true;
 bool bDisplayDebugMsgs = false;
 bool bDisplaySegmentArrows = false;
 bool bDisplayRouteOnReload = false;
 bool bDisplayMimerDistance = false;
 QString mapId;
 QString mapType;
 QStringList localOverlayList;
 QStringList georeferencedList;
 QString path;
 QString saveImageDir;
 QString googleMapsMapId = "99f6ba1d184ea0b6";
 QStringList cityNames();
 QString lookupCityName(Bounds b);
 int settingsVersion = 0;
 bool loggingOn() {return bLoggingOn;}
 void setLoggingOn(bool b) {bLoggingOn = b;}
 bool foreignKeyCheck() {return bForeignKeyCheck;}
 void setForeignKeyCheck(bool b) {bForeignKeyCheck = b;}
 QFont font = QApplication::font();
 void changeFonts(QWidget *obj, QFont f );
 QList<Overlay*> currentOverlays;
 int currOpacity = 65;
 QString style;
 QString theme;
 QVariant palette;

#ifdef Q_OS_MACOS
 //bool bUseBundleResources = false;
 QString startCwd;
#endif
 QString tileServerUrl;
 QMap<QUuid,Connection*> uuidConnectionMap;

 enum MAPSOURCE
 {
     GOOGLEMAPS,
     OPENSTREETMAPS,
     MAPQUEST
 };
 int mapSource = GOOGLEMAPS;
 //QList<QPair<QString, bool>> allowedSources = QList<QPair<QString, bool>>();
 QMap<QString, bool> allowedSources  = QMap<QString, bool>();


private:
 static Configuration* _instance;
 explicit Configuration(QObject *parent = 0);
 void createDefaultSettings();
 bool bLoggingOn = false;
 QUuid _connectionUniqueId;
 bool bForeignKeyCheck = false;
 QString cwd;
 QString devEnv;
 ODBCUtil* odbcUtil = nullptr;
 SecureVault* vault = nullptr;
 QMap<QString, City*> cityMap;
 QMap<QString, Bounds> cityBounds;

 signals:
  void newCityCreated(City*);
public slots:

};

#endif // CONFIGURATION_H
