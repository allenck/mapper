#include "webviewbridge.h"
#include <QDebug>
#include <QApplication>
#include <QClipboard>
#include "segmentview.h"
#include <QFileDialog>
#include "exceptions.h"
#include "mainwindow.h"

WebViewBridge* WebViewBridge::_instance = NULL;

WebViewBridge::WebViewBridge(QObject *parent)
 : QObject(parent)
{
 m_parent = (MainWindow*)parent;
 _instance = this;
 config = Configuration::instance();
}

WebViewBridge::WebViewBridge(LatLng latLng, int zoom, QString mapType, QString mapId, QString options, bool bRunInBrowser,  QObject *parent)
 : QObject()
{
 this->_latLng = latLng;
 this->_lat = latLng.lat();
 this->_lng = latLng.lon();
 this->_zoom = zoom;
 this->_mapType = mapType;
 this->_mapId = mapId;
 this->_bRunInBrowser = bRunInBrowser;
 m_parent = (MainWindow*)parent;
 this->_options = options;

 _instance = this;
 config = Configuration::instance();
 //this->_runInBrowser = config->bRunInBrowser;

 connect(m_parent, &MainWindow::windowActivated, this, [=]{
     //if(m_server && isListening())
     // if(!m_server)
     // {
     //     qDebug() << "WebViewBridge: begin auto reload of GoogleMaps";
     //     m_parent->reloadMap();
     // }
 });
 connect(this, SIGNAL(onMapTypeChanged()), this, SLOT(mapTypeChanged()));
}

WebViewBridge::~WebViewBridge()
{
    // 1. Terminate socket server listening to block new events
    if (m_server) {
        if (m_server->isListening()) {
            m_server->close();
        }
        delete m_server;
        m_server = nullptr;
    }

    if (m_OverlayServer) {
        if (m_OverlayServer->isListening()) {
            m_OverlayServer->close();
        }
        delete m_OverlayServer;
        m_OverlayServer = nullptr;
    }

    // 2. Clear out transport wrapper allocations
    if (m_clientWrapper) {
        delete m_clientWrapper;
        m_clientWrapper = nullptr;
    }

    if (m_overlayWrapper) {
        delete m_overlayWrapper;
        m_overlayWrapper = nullptr;
    }

    // 3. Clear out the main communication channel registry
    if (channel) {
        delete channel;
        channel = nullptr;
    }

    // 4. Safely clear global singleton mapping tracking
    if (_instance == this) {
        _instance = nullptr;
    }
}

WebViewBridge* WebViewBridge::instance()
{
 if(_instance == NULL)
  _instance = new WebViewBridge();
 return _instance;
}

void WebViewBridge::setLatLng(const LatLng &latLng){
    if(this->_latLng != latLng)
    {
        this->_latLng = latLng;
        emit onLatLngChanged();
    }
}

// convert the Bounds as a QJsonValue
Bounds WebViewBridge::getBounds()
{
    if (!_bounds.isObject()) {
        qWarning() << "Bounds value is not a JSON object!";
        return Bounds();
    }
    QJsonObject obj = _bounds.toObject();
    QJsonObject neObj = obj["_northEast"].toObject();
    QJsonObject swObj = obj["_southWest"].toObject();

    LatLng ne = LatLng(neObj["lat"].toDouble(), neObj["lng"].toDouble());
    LatLng sw = LatLng(swObj["lat"].toDouble(), swObj["lng"].toDouble());
    Bounds bounds(sw,ne);
    // bounds.setTopRight(LatLng(neObj["lat"].toDouble(), neObj["lng"].toDouble()));
    // bounds.setBottomLeft(LatLng(swObj["lat"].toDouble(), swObj["lng"].toDouble()));
    return bounds;
}

void WebViewBridge::setBounds(const QJsonValue &bounds )
{
    if(this->_bounds != bounds)
    {
        this->_bounds = bounds;
        emit boundsChanged();
    }
}

void WebViewBridge::setAddMode(const int mode)
{
    if(mode > 2)
        qCritical() <<"invalid addMode " << mode;
    if(_addMode != mode)
    {
        _addMode = mode;
        emit addModeChanged();
    }
}
void WebViewBridge::setCurOpacity(const int opacity)
{
    if(this->_opacity != opacity)
    {
        this->_opacity = opacity;
        emit curOpacityChanged();
    }
}

void WebViewBridge::setName(const QString &name)
{
    if(name != _name)
    {
        _name = name;
        emit onNameChanged();
    }
}

void WebViewBridge::setZoom(int zoom){
    if(_zoom != zoom)
    {
        _zoom = zoom;
        emit onZoomChanged();
    }
}

void WebViewBridge::processScript(QString func, QString parms)
{
 //qDebug() << "processScript " << func << " " << parms;

 bResultReceived = false;
 emit executeScript( func,  parms);
 if(func == "loadOverlay")
  qDebug()<<func + " " + parms + "\n";
}
void WebViewBridge::processScript(QString func)
{
 //qDebug() << "processScript " << func;
 bResultReceived = false;
 //myRslt = QVariant();
 myList = QVariantList();
 //emit executeScript( func, myList);
 processScript(func, myList);
}

QVariant WebViewBridge::waitForScript(QString func, QVariantList objArray)
{
    processScript(func, objArray);
    _myRslt = QVariantList();
    QEventLoop loop;
    QTimer timer;

    // 1. Connect the target signal to exit the loop
    connect(this, &WebViewBridge::on_scriptResult, &loop, &QEventLoop::quit);

    // 2. Setup a safety timeout (e.g., 5000 milliseconds)
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(5000);

    // 3. Block sequentially until either the signal fires or the timer times out
    loop.exec();

    if (timer.isActive()) {
        // Success: The signal fired before the timeout occurred
        timer.stop();
        qDebug() << "Signal received successfully!";
        return _myRslt;
    } else {
        // Failure: The loop exited due to the timeout
        qWarning() << "Timed out waiting for the signal!";
        return QVariantList();
    }

}

bool WebViewBridge::isListening()
{
    if(m_server && m_server->isListening())
    {
        return true;
    }
    if(m_server)
        qDebug() << "WebViewBridge: not listening. " << m_server->errorString();

    return false;
}

void WebViewBridge::processScript(QString func, QString parms, QString name, QString value)
{
 //qDebug() << "processScript " << func;
 bResultReceived = false;
 myList.clear();
 myList <<func<< parms<< name << value;
 if(!isListening())
 {
    // return;
     qDebug() << "web channel not listening!";
 }
 //emit executeScript2( func,  parms, name, value);
 processScript(func, myList);
 if(func == "loadOverlay")
  qDebug()<<func + " " + parms + "\n";
}

void WebViewBridge::processScript(QString func, QVariantList objArray)
{
 //qDebug() << "processScript " << func;

 bResultReceived = false;
 if(!isListening())
 {
    // return;
    qDebug() << "web channel not listening!";
 }
 emit executeScript3(func, objArray, objArray.count() );
 // if(func == "loadOverlay")
 //  qDebug()<<func + " + " + QString("%1").arg(objArray.count()) + " parameters";
}

void WebViewBridge::selectSegment(qint32 i, qint32 SegmentId)
{
//    //MainWindow::selectSegment(i, SegmentId);
//    mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
    m_parent->segmentSelected(i, SegmentId);
 emit segmentSelected(i, SegmentId);
}

// void WebViewBridge::selectSegmentX(qint32 i, qint32 SegmentId, QVariantList array)
// {
// //    //MainWindow::selectSegment(i, SegmentId);
// //    mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
//     m_parent->segmentSelected(i, SegmentId);
//  emit segmentSelectedX(i, SegmentId, buildPoints(array));
// }

QString WebViewBridge::createIcon(QColor color)
{
    _name = m_parent->createTickIcon(color);
    return _name;
}

// Display a route comment for date.
void WebViewBridge::getInfoWindowComments(double lat, double lon, int route, QString date, int commentKey, int companyKey, int func)
{
 m_parent->getInfoWindowComments(lat, lon, route, date, commentKey, companyKey, func);
}

// receive result of function
void WebViewBridge::scriptResult(QVariant value)
{
 try {
  // if(value != QVariant())
  //  qDebug() << "scriptResult" << value;
  _myRslt = value;
  bResultReceived = true;
  emit on_scriptResult(value);
 }
 catch(Exception)
 {
  qDebug() << "bad script result";
 }
}

// receive result of function
void WebViewBridge::scriptFunctionResult(QVariant function, QVariant value)
{
    try {
        //qDebug() << "scriptFunctionResult" << function << value;
        //  if(value.isNull())
        //   return;
        _myRslt = value;
        bResultReceived = true;
        emit on_scriptFunctionResult(function,value);
    }
    catch(Exception)
    {
        qDebug() << "bad script result";
    }
}


void WebViewBridge::scriptArrayResult(QVariantList value)
{
    if(value.isEmpty()) return;
 myList = value;
 bResultReceived = true;
 emit on_scriptArrayResult(value);
}

bool WebViewBridge::isResultReceived()
{
 return bResultReceived;
}

void WebViewBridge::setPoint(qint32 i, double lat, double lon)
{

    m_parent->SetPoint(i, lat, lon);
}

void WebViewBridge::segmentStatus(QString txt, QString color)
{
//    mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
//    m_parent->segmentStatus(txt, color);
 bResultReceived = true;
 emit segmentStatusSignal(txt, color);
}

void WebViewBridge::setLat(double lat)
{
    if(lat != _lat)
    {
        _lat = lat;
        emit onLatChanged();
    }
}

void WebViewBridge::setLon(double lon)
{
    if(lon != _lng)
    {
        _lng = lon;
        emit onLngChanged();
    }
}

void WebViewBridge::setDebug(QString str)
{
 emit outputSetDebug(str);
}

void WebViewBridge::setLen(qint32 len)
{

    m_parent->setLen(len);
}

void WebViewBridge::setMapId(const QString &mapId)
{
    if(_mapId == mapId)
        return;        // Prevent infinite loops if the value didn't change
    _mapId = mapId;
    emit onMapIdChanged();
}

// called by js to report change of mapType
// void WebViewBridge::reportMapType(QString mapType)
// {
//     m_parent->m_mapType = mapType;
//     config->mapType = mapType;
//     config->currCity->mapType = mapType;
//     config->currCity->mapSource = config->mapSource;
// }

void WebViewBridge::mapTypeChanged()
{
    m_parent->m_mapType = _mapType;
    config->mapType = _mapType;
    config->currCity->mapType = _mapType;
    //config->currCity->mapSource = config->mapSource;
}

// void WebViewBridge::setCenter(double lat, double lon, int zoom, QString mapType)
// {
//     m_parent->m_latitude = lat;
//     m_parent->m_longitude = lon;
//     m_parent->m_zoom = zoom;
//     m_parent->m_mapType = mapType;
//     bResultReceived = true;
// }

void WebViewBridge::addPoint(int pt, double lat, double lon)
{
//    mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
//    m_parent->addPoint();
 emit addPointSignal(pt, lat, lon);
}

void WebViewBridge::addPointX(int pt, QVariantList array)
{
    //    mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
    //    m_parent->addPoint();
    emit addPointSignalX(pt, buildPoints(array));
}

void WebViewBridge::addPointMode(bool bOn)
{
 m_parent->m_bAddMode = bOn;
}

//TODO
void WebViewBridge::moveRouteStartMarker(double lat, double lon, qint32 segmentId, qint32 i)
{
    m_parent->moveRouteStartMarker(lat, lon, segmentId, i);
}

void WebViewBridge::moveRouteEndMarker(double lat, double lon, qint32 segmentId, qint32 i)
{

    m_parent->moveRouteEndMarker(lat, lon, segmentId, i);
}

QString WebViewBridge::getImagePath(qint32 i)
{
    Q_UNUSED(i)
    //mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
//TODO:    return m_parent->getImagePath(i);
    return "";  // remove when implemented.
}

void WebViewBridge::clickPoint(double lat, double lng)
{
    LatLng latlng = LatLng(lat, lng);
    emit clickLatLng(latlng );
    // QClipboard *clip = QApplication::clipboard();
    // QVariant v = QVariant::fromValue(latlng);
    // QMimeData* mimeData = new QMimeData;
    // QByteArray ba = v.toByteArray();
    // mimeData->setData("latlng", ba);
    // clip->setMimeData(mimeData);
    // clip->setText(latlng.str());
}

void WebViewBridge::movePoint(qint32 segmentId, qint32 i, double lat, double lng)
{
 emit movePointSignal(segmentId, i, lat, lng);
 //m_parent->movePoint(segmentId, i, lat, lng);
}

void WebViewBridge::movePointX(qint32 segmentId, qint32 i, double lat, double lon, QVariantList array)
{
    LatLng pt = LatLng(lat,lon);
    emit movePointSignalX(segmentId, i, pt, buildPoints(array));
    //m_parent->movePoint(segmentId, i, lat, lng);
}

void WebViewBridge::moveBPoint(qint32 stationId, qint32 i, double lat, double lng,int segmentId)
{
    emit moveBPointSignal(stationId, i, LatLng(lat, lng), segmentId);
}

void WebViewBridge::bPClicked(qint32 stationId, qint32 index, int segmentId)
{
    emit bPClickedSignal(stationId, index, segmentId);
}

void WebViewBridge::insertPoint(int SegmentId, qint32 i, double newLat, double newLon)
{
 emit insertPointSignal(SegmentId, i, newLat, newLon);
}

void WebViewBridge::insertPointX(int SegmentId, qint32 i, QVariantList array)
{
    emit insertPointSignalX(SegmentId, i, buildPoints(array));
}

void WebViewBridge::updateIntersection(qint32 i, double newLat, double newLon)
{

    return m_parent->updateIntersection( i, newLat, newLon);
}

void WebViewBridge::circleDoubleClicked(double lat, double lon)
{
    LatLng latLng = LatLng(lat,lon);
    emit circleDoubleClickedSignal(latLng);
}

void WebViewBridge::showSegmentsAtPoint(double lat, double lon, qint32 segmentId)
{

    m_parent->segmentView->showSegmentsAtPoint(lat, lon, segmentId);
}

void WebViewBridge::queryOverlay()
{
//    mainWindow * parent = qobject_cast<mainWindow*>(this->parent());
//    m_parent->queryOverlay();
    emit queryOverlaySignal();
    m_parent->enableControls(true);
}

// void WebViewBridge::initialized()
// {
//  //m_parent->showGoogleMapFeaturesAct->trigger();
// }

void WebViewBridge::opacityChanged(QString name, qint32 opacity)
{
    m_parent->opacityChanged(name, opacity);
}

void WebViewBridge::getGeocoderResults(QString text)
{
    m_parent->getGeocoderResults(text);
}

void WebViewBridge::setStation(double lat, double lon, qint32 SegmentId, qint32 i)
{
    m_parent->setStation(lat, lon, SegmentId, i);
}

void WebViewBridge::updateStation(qint32 stationKey, qint32 segmentId)
{

    m_parent->updateStation(stationKey, segmentId);
}

void WebViewBridge::moveStationMarker(qint32 stationKey, qint32 segmentId, double lat, double lng)
{
    m_parent->moveStationMarker(stationKey, segmentId, lat, lng);
}

void WebViewBridge::moveRouteComment(qint32 route, QString date, double lat, double lng, int commentKey, int companyKey)
{
    m_parent->moveRouteComment(route, date, commentKey, lat, lng, companyKey);
}

void WebViewBridge::mapInit()
{
    m_parent->mapInit();
    m_parent->enableControls(true);
    m_parent->bReloadInProgress=false;
    ++openConnections;
}

void WebViewBridge::debug(QString text)
{
 qDebug() << text;
}

void WebViewBridge::cityBounds(double neLat, double neLng, double swLat, double swLng)
{
    Bounds bounds = Bounds(LatLng(swLat, swLng), LatLng(neLat, neLng));
    qDebug() << "city bounds" << bounds.toString() << "valid=" << bounds.isValid();
    config->currCity->setBounds(bounds);
    LatLng center = bounds.center();
    //config->currCity->setCenter(center);
    config->saveSettings();
    processScript("closeCityBoundsButton");
    emit on_cityBounds(bounds);

    Parameters parms;
    if(SQL::instance()->getParameters(&parms, config->currConnection->servertype(),
                                       QSqlDatabase::database(config->currConnection->connectionName())))
    {
        parms.lat = center.lat();
        parms.lon = center.lon();
        SQL::instance()->updateParameters(parms);
    }
}

void WebViewBridge::rightClicked(double lat, double lon)
{
    //_rightClickLoc = rightClickLoc;
    qDebug() << "LatLng:"<< lat << " " << lon;
    emit on_rightClicked(LatLng(lat, lon));
}

void WebViewBridge::pinClicked(int pinId, double lat, double lon, QString street, int streetId, QString location, int seq)
{
    emit on_pinClicked(pinId, LatLng(lat, lon), street, streetId, location, seq);
}

void WebViewBridge::pinMarkerMoved(double lat, double lon)
{
    LatLng latlng = LatLng(lat,lon);
    emit on_pinMarkerMoved(latlng);
    QClipboard *clip = QApplication::clipboard();
    QVariant v = QVariant::fromValue(latlng);
    QMimeData* mimeData = new QMimeData;
    QByteArray ba = v.toByteArray();
    mimeData->setData("latlng", ba);
    clip->setMimeData(mimeData);
    clip->setText(latlng.str());}

void WebViewBridge::screenshot(QString base64image)
{
 QString saveFilename = QFileDialog::getSaveFileName(nullptr, "Save as", "Choose a filename", "PNG(*.png);; TIFF(*.tiff *.tif);; JPEG(*.jpg *.jpeg)");

 QString saveExtension = "PNG";
 int pos = saveFilename.lastIndexOf('.');
 if (pos >= 0)
     saveExtension = saveFilename.mid(pos + 1);
 QString ext = "." + saveExtension.toLower();
 if(!saveFilename.endsWith(ext))
  saveFilename.append(ext);

 QByteArray base64Data = base64image.toLatin1().mid(base64image.indexOf(",")+1);
 QImage image;
 if(image.loadFromData(QByteArray::fromBase64(base64Data)))
 {
  image.save(saveFilename, "PNG");
 }
}

QList<LatLng> WebViewBridge::buildPoints(QVariantList array)
{
    QList<LatLng> points;
    for(int i=0; i < array.count(); i+=2)
    {
        points.append(LatLng(array.at(i).toDouble(), array.at(i+1).toDouble()));
    }
    return points;
}

bool WebViewBridge::setupbridge()
{
    //_runInBrowser = config->bRunInBrowser;
    // setup the QWebSocketServer
    if(!m_server)
        m_server = new QWebSocketServer(QStringLiteral("WebViewBridge"), QWebSocketServer::NonSecureMode);
    if (!m_server->listen(QHostAddress::LocalHost, 12345))
    {
        QString err = m_server->errorString();
        qCritical() << "QWebSocketServer:" <<tr("Failed to connect to web socket server(%1).").arg(err);
        return false;
    }
    connect(m_server, &QWebSocketServer::newConnection, [=]{
        if(m_server)
            qInfo() << "QWebSocketServer:" << "new connection to browser: " << (m_server->isListening()? "listening":"not listening");

    });
    connect(m_server, &QWebSocketServer::serverError, [=](QWebSocketProtocol::CloseCode closeCode){
        qDebug() << "QWebSocketServer:" << "server error" << m_server->errorString();
    });
    connect(m_server, &QWebSocketServer::acceptError, [=](QAbstractSocket::SocketError socketError){
        qDebug() << "QWebSocketServer:" << "server socket error" << socketError;
    });
    connect(m_server, &QWebSocketServer::closed, [=] {
        qDebug()  << "QWebSocketServer:" << "server closed";
        m_server = nullptr;
        //m_parent->ui->statusbar->showMessage(tr("connection to browser closed"));
        MainWindow::instance()->ui->statusbar->showMessage(tr("connection to browser closed"));
    });
    if(m_server->isListening())
        qInfo() << "QWebSocketServer:" << "listening on localhost:12345";

    // wrap WebSocket clients in QWebChannelAbstractTransport objects
    m_clientWrapper = new WebSocketClientWrapper (m_server);

    // if(!webView)
    //     connect(m_clientWrapper, SIGNAL(clientClosed()), this, SLOT(onWebSocketClosed()));

    // setup the channel
    channel = new QWebChannel();
    QObject::connect(m_clientWrapper, &WebSocketClientWrapper::clientConnected,
                     channel, &QWebChannel::connectTo);
    qInfo() << "registering webViewBridge";
    channel->registerObject("webViewBridge", this);
    connect(m_clientWrapper, &WebSocketClientWrapper::clientConnected,this, [=]{
        if(config->bDisplayRouteOnReload)
        {
            m_parent->ui->btnDisplayRoute->click();
        }
    });
    connect(m_clientWrapper,  &WebSocketClientWrapper::clientClosed, this, [=]{
        m_parent->onWebSocketClosed();
    });
    return true;
}

