#include "newcitydialog.h"
#include "exportsql.h"
#include "parameters.h"
#include "qpushbutton.h"
#include "querydialog.h"
#include "ui_newcitydialog.h"
#include "webviewbridge.h"
#include <QApplication>
#include "webviewbridge.h"
#include "bounds.h"
#include "connection.h"
#include "configuration.h"
#include "sql.h"

NewCityDialog::NewCityDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::NewCityDialog)
{
    ui->setupUi(this);
    ui->lblHelp->clear();
    webViewBridge = WebViewBridge::instance();
    config = Configuration::instance();
    sql = SQL::instance();
    sd = new SegmentData();
    ri = new RouteInfo();
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(false);
    _curCityBounds = webViewBridge->getBounds(); // save so curr city can be restored later.
    _currZoom = webViewBridge->curZoom();
    connect(webViewBridge, &WebViewBridge::boundsChanged, [=](){
        onBoundsChanged();
    });
    connect(ui->name, &QLineEdit::editingFinished, [=]{
        on_cityNameEntered();
    });
    connect(ui->sqlite_filename, &QLineEdit::editingFinished, [=]{
        on_sqlite_fn_edited();
    });
    connect(ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok), &QPushButton::clicked, [=]{
        on_Ok_clicked();
    });
    connect(ui->dateEdit, &QDateEdit::editingFinished, this,[=](){
        on_dateEdited();
    });
}

NewCityDialog::~NewCityDialog()
{
    delete ui;
}

void NewCityDialog::on_cityNameEntered()
{
    QString name = ui->name->text().trimmed();
    Configuration* config = Configuration::instance();
    if(config->cityNames().contains(name))
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("The city name already exists! Please enter a new one."));
        ui->name->setFocus();
        _cityValid = false;
        return;
    }
    _city = new City();

    _city->setName(name);
    _city->setBounds(_curBounds);
    _city->setCenter(_curBounds.center());
    Connection* nc = new Connection(); //default connection, uninitialized
    nc->setCityName(ui->name->text());
    _city->addConnection(nc);
    if(ui->title->text().isEmpty())
    {
        //QMessageBox::critical(this, tr("Title blank"), tr("Enter a title for this database"));
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a title for this database"));
        return;
    }

    _cityValid = true;
    isOk();
}

void NewCityDialog::onBoundsChanged()
{
    _curBounds = webViewBridge->getBounds();
    ui->txtLat->setText(QString::number(_curBounds.center().lat(),'g',6));
    ui->txtLng->setText(QString::number(_curBounds.center().lon(),'g',6));
    // _city = new City();

    // _city->setName(ui->name->text());
    // _city->setBounds(_curBounds);
    // _city->setCenter(_curBounds.center());
    // Connection* nc = new Connection(); //default connection, uninitialized
    // nc->setCityName(ui->name->text());
    // _city->addConnection(nc);
    // if(ui->title->text().isEmpty())
    // {
    //     //QMessageBox::critical(this, tr("Title blank"), tr("Enter a title for this database"));
    //     ui->lblHelp->setStyleSheet("color:red;");
    //     ui->lblHelp->setText(tr("Enter a title for this database"));
    //     return;
    // }
    //ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(true);
    isOk();
}

void NewCityDialog::on_sqlite_fn_edited()
{
    QDir dbs("Resources/databases");
    QStringList nameFilter;
    nameFilter << "*.sqlite3";

    QStringList dbFiles = dbs.entryList(nameFilter, QDir::Files);
    QString sqliteFn = ui->sqlite_filename->text().trimmed();
    QString ext;
    if(sqliteFn.contains("."))
    {
        ext = sqliteFn.mid(sqliteFn.lastIndexOf("."));
        if(ext.compare(".sqlite3",Qt::CaseInsensitive)!=0)
        {
            sqliteFn.remove(ext);
            sqliteFn.append(".sqlite3");
            ext = ".sqlite3";
            ui->sqlite_filename->setText(sqliteFn);
        }
    }
    else {
        ui->sqlite_filename->setText(sqliteFn + ".sqlite3");
    }
    if(dbFiles.contains(sqliteFn,Qt::CaseInsensitive)==0 && !ui->name->text().isEmpty())
    {
        int ret = QMessageBox::question(this, tr("Database exists"),tr("The database already exists.\n"
"        Do you want to use it or create a new one?"), QMessageBox::Yes | QMessageBox::No);
        if(ret == QMessageBox::Yes)
            verifyDb();
        _sqliteFnValid = false;
    }
    _sqliteFnValid = true;
    isOk();
}

void NewCityDialog::on_Ok_clicked()
{
    if(!isOk())
        return;
    _curBounds = webViewBridge->getBounds();
    _city->setBounds(_curBounds);
    _city->mapSource = config->currCity->mapSource;
    _city->bDisplayMapInBrowser = config->currCity->bDisplayMapInBrowser;
    Connection* connection = _city->connections.at(0);
    _city->curConnectionId = 0;
    connection->setId(0);
    connection->setConnectionName(_city->getLabel());
    connection->setConnectionType("Sqlite");
    connection->setServerType("Sqlite");
    connection->setSqliteFileName(ui->sqlite_filename->text());
    connection->setDescription(_city->name() + " SQLITE3 connection");
    QSqlDatabase db;
    QStringList connections = QSqlDatabase::connectionNames();
    if(connections.contains(_city->getLabel()))
    {
        if (QSqlDatabase::contains(_city->getLabel())) {
            {
                QSqlDatabase oldDb = QSqlDatabase::database(_city->getLabel());
                if (oldDb.isOpen()) oldDb.close();
            }
            // FIX WARNING: Clear the outer 'db' reference before removing from registry
            db = QSqlDatabase();
            QSqlDatabase::removeDatabase(_city->getLabel());
        }
        connections = QSqlDatabase::connectionNames();
    }
    db = QSqlDatabase::addDatabase("QSQLITE",connection->connectionName());
    db.setDatabaseName("Resources/databases/" + ui->sqlite_filename->text());
    if(db.open())
    {
        QueryDialog* queryDialog = QueryDialog::instance();
        if(queryDialog)
        {
            queryDialog->setConnection(connection);
            queryDialog->setWindowTitle(connection->description());
            queryDialog->show();
            qApp->processEvents();
        }
        if(!sql->executeScript(":/sql/Sqlite3/sqlite3_create_tables.sql",db))
        {
            ui->lblHelp->setStyleSheet("color:red;");
            ui->lblHelp->setText("Sql error: " + db.lastError().text());
            qCritical() << ui->lblHelp->text();
            return;
        }
        ui->lblHelp->setStyleSheet("color:green;");
        ui->lblHelp->setText(tr("%1 Tables created").arg(db.tables().count()));
    }
    else
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText("Sql error: " + db.lastError().text());
        qCritical() << ui->lblHelp->text();
        return;
    }
    // Configuration::instance()->addCity(_city);
    // EditConnectionsDlg* dlg = new EditConnectionsDlg(nullptr);
    Parameters parms;
    parms.title = ui->title->text();
    parms.lat = _curBounds.center().lat();
    parms.lon = _curBounds.center().lon();
    _city->setCenter(_curBounds.center());
    parms.city = _city->name();
    parms.minDate = QDate::fromString("1850-01-01","yyyy-MM-dd");
    parms.maxDate = QDate::fromString("2050-12-31","yyyy-MM-dd");
    parms.bAlphaRoutes = true;
    parms.dateFormat() = "yyyy-MM-dd";
    parms.versionString = MY_VERSION;
    // dlg->setParameter(parms);
    // dlg->setCity(_city);
    // int ret =dlg->exec();
    // emit finished(ret);
    if(!sql->insertParameters(&parms,db) || parms.key == -1)
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText("Sql error: " + db.lastError().text());
        qCritical() << ui->lblHelp->text();
        return;
    }
    int companyKey = sql->addCompany("New Company", -1, "1870-01-01", "2050-12-31", db);

    sql->executeScript(":/sql/Sqlite3/sqlite3_create_routeView.sql", db);

    sql->updateTractionType(1, "Electric", "#FF0000", 0, db);

    sql->updateTractionType(2, "Horse/Mule", "#61380b",0, db);

    // create a dummy segment so we can create the first route
    bool bAlreadyExists = false;

    if(!sql->addAltRoute(ui->txtRoute->text().toInt(), ui->txtRoute->text(),"",db))
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText("Sql error creating altRoute: " + db.lastError().text());
        qCritical() << ui->lblHelp->text();
        return;
    }
    sd->setDescription("Dummy segment");
    sd->setTracks(1);
    sd->setStartDate(ui->dateEdit->date());
    LatLng latLng = LatLng(parms.lat,parms.lon);
    sd->addPoint(latLng);
    LatLng latLng2 = LatLng(parms.lat+1,parms.lon+1);
    sd->addPoint(latLng2);
    sd->setStartLatLng(latLng);
    sd->setEndLatLng(latLng2);
    sd->setSegmentId(sql->addSegment(*sd,&bAlreadyExists, false, db));
    sd->setCompanyKey(companyKey);
    sd->setRoute(ui->txtRoute->text().toInt());
    sd->setAlphaRoute(ui->txtRoute->text());
    sd->setRouteName(ui->txtRouteName->text());
    if(sd->segmentId()<0)
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText("Sql error creating segment: " + db.lastError().text());
        qCritical() << ui->lblHelp->text();
        return;
    }
    //RouteInfo ri;
    ri->setCompanyKey(companyKey);
    ri->setRoute(sd->route());
    ri->setAlphaRoute(ui->txtRoute->text());
    ri->setRouteName(ui->txtRouteName->text());
    ri->setStartDate(ui->dateEdit->date());
    ri->setEndDate(QDate::fromString("2050-12-31", "yyyy-MM-dd"));
    //ri->setRouteId(sql->addRouteName(*ri, &bAlreadyExists,db));
    sd->setRouteName(ri->routeName());
    sd->setRoute(ri->route());
    sd->setRouteId(ri->routeId());
    sd->setStartDate(ri->startDate());
    sd->setEndDate(QDate::fromString("2050-12-31", "yyyy-MM-dd"));
    sd->setEndDate(ri->endDate());
    if(!sql->addSegmentToRoute(sd,false,db))
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText("Sql error creating route: " + db.lastError().text());
        qCritical() << ui->lblHelp->text();
        return;
    }
    config->currCity->setCenter(_curCityBounds.center());
    config->currCity->zoom = _currZoom;
    config->addCity(_city);

    //emit newCityCreated(_city);
}

bool NewCityDialog::isOk()
{
    ui->lblHelp->clear();
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(false);
    if(!_cityValid)
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a city name"));

        ui->name->setFocus();
        return false;
    }
    if(!_sqliteFnValid)
    {
        ui->lblHelp->setStyleSheet("color:#fc8000;");
        ui->lblHelp->setText(tr("Need the name of the sqlite3 database file!"));
        ui->sqlite_filename->setFocus();
        return false;
    }
    if(!_curBounds.isValid())
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Display the target city in the map!"));
        return false;
    }
    if(ui->title->text().isEmpty())
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a title for this database"));
        return false;
    }
    if(ui->txtRoute->text().isEmpty())
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a route number for the first route"));
        _routeValid = false;
    }
    if(ui->txtRouteName->text().isEmpty())
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a route name for the first route"));
        _routeValid = false;
    }
    _routeValid = true;
    if(!ui->dateEdit->date().isValid())
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a startDate for the first route"));
        ui->dateEdit->setFocus();
        return false;

    }
    ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(true);
    return true;
}

void NewCityDialog::on_dateEdited()
{
    if(!ui->dateEdit->date().isValid())
    {
        ui->lblHelp->setStyleSheet("color:red;");
        ui->lblHelp->setText(tr("Enter a valid start date for the first route"));
        return;
    }
    isOk();
}

void NewCityDialog::verifyDb()
{
    QSqlDatabase db;
    QStringList connections = QSqlDatabase::connectionNames();
    if(connections.contains(_city->getLabel()))
    {
        if (QSqlDatabase::contains(_city->getLabel())) {
            {
                QSqlDatabase oldDb = QSqlDatabase::database(_city->getLabel());
                if (oldDb.isOpen()) oldDb.close();
            }
            // FIX WARNING: Clear the outer 'db' reference before removing from registry
            db = QSqlDatabase();
            QSqlDatabase::removeDatabase(_city->getLabel());
        }
        connections = QSqlDatabase::connectionNames();
    }
    db = QSqlDatabase::addDatabase("QSQLITE",_city->getLabel());
    db.setDatabaseName("Resources/databases/" + ui->sqlite_filename->text());
    if(db.open())
    {
        QStringList tables = db.tables();
        if(tables.size() == 0)
        {
            ui->lblHelp->setStyleSheet("color:red;");
            ui->lblHelp->setText(tr("The database is empty. It cannot be used"));
            ui->sqlite_filename->setFocus();
            return;
        }
        ExportSql* exportSql = ExportSql::instance();

        QSqlDatabase srcDb = QSqlDatabase::database(sql->connectionName(),true);
        if(!exportSql->requiredTablesPresent(db))
        {
            QMessageBox::critical(this, tr("Error"), tr("The required tables have not been created.\n"
                                                        " Continue to create the tables and a first route."),
                                  QMessageBox::Ok);
            return;
        }
        if(!exportSql->verifyTables(srcDb, db))
        {
            QMessageBox::critical(this, tr("Error"), tr("The required tables are present\n"
                                                        " but may need updating which will be done when you click Ok."));
            return;
        }
        else
        {
            int ret =QMessageBox::information(this, tr("Tables Ok"), tr("The database appears to be OK\n"
                                                               " Click on Ok to add it to the app or cancel to do nothing."),
                                     QMessageBox::Ok | QMessageBox::Cancel);
            if(ret == QMessageBox::Ok)
            {
                config->addCity(_city);
            }
            close();
        }
    }
}