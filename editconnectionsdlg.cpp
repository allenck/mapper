#include "editconnectionsdlg.h"
#include "dialognewconnection.h"
#include "exportsql.h"
#include "ui_editconnectionsdlg.h"
#include <QCompleter>
#include <QFileDialog>
#include <QMessageBox>
#include "mainwindow.h"
#include <QClipboard>
#include <QApplication>
//#include <unistd.h>
#include "vptr.h"
#include "exceptions.h"
#include "odbcutil.h"
#include <QHostInfo>
#include "city.h"
#include "dsn.h"
#include "securevault.h"
#include "psql.h"
#include "mymessagebox.h"

EditConnectionsDlg::EditConnectionsDlg( QWidget *parent) :
  QDialog(parent),
  ui(new Ui::editConnectionsDlg)
{
    ui->setupUi(this);
    ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    ui->lblHelp->setTextInteractionFlags(Qt::TextSelectableByMouse);
    ui->lblHelp->clear();
    ui->btnSave->setEnabled(false);
#ifndef QTKEYCHAIN_VERSION_6
    ui->chkSavePwd->hide();
#endif
    config = Configuration::instance();
    odbcUtil = ODBCUtil::instance();
    currCity = config->currCity;
    sql = SQL::instance();
    this->setWindowTitle(tr("Edit Connections "));
    drivers = QSqlDatabase::drivers();
    myDrivers << "QSQLITE" << "QODBC" << "QPSQL" << "QMIMER" << "QMYSQL";
    for(int i = myDrivers.count()-1; i <=0; i--)
    {
        if(!drivers.contains(myDrivers.at(i)))
            myDrivers.removeAt(i);
    }
    ui->cbODBCDsn->setEditable(false);

   // connection that is being edited
   connection = currCity->connections.at(currCity->curConnectionId);

   refreshCities();
   ui->cbCities->setEnabled(true);

   dbTypes <<"MySql"<<"MsSql"<<"MimerSql"<<"Sqlite"<<"PostgreSQL";  // currently supported database types.
   for(int i=0; i < dbTypes.count(); i++)
   {
     ui->cbDbType->addItem(dbTypes.at(i), (DBTYPE)i);
   }
   ui->cbDriverType->clear();
   ui->cbDriverType->addItems(myDrivers);
   ui->cbConnect->clear();
   ui->cbConnect->addItem("Sqlite");
   ui->cbConnect->addItem("Direct");
   ui->cbConnect->addItem("ODBC");

   ui->cbDbType->setCurrentText(connection->servertype());
   setupComboBoxes(connection->servertype());

//   int index = 0;
   for(int i=0; i < config->currCity->connections.count(); i++)
   {
     if(config->currCity->connections.at(i)->cityName().isEmpty()) //get well code!
       config->currCity->connections.at(i)->setCityName(config->currCity->name());
     City* selectedCity = config->getCity(ui->cbCities->currentText());
     Connection* connection = selectedCity->connections.at(i);
     setControls(connection->connectionType());
     ui->cbConnections->addItem(connection->description(),VPtr<Connection>::asQVariant(connection));
     if(connection->connectionType() == "ODBC")
     {
         QString dsnName = connection->dsn();
         _dsn = odbcUtil->getDsn(dsnName);
         if(!_dsn)
         {
             // ui->lblHelp->setStyleSheet("color: red");
             // setHelp(tr("DSN <b>%1</b> not found, please select another").arg(dsnName));
             // setControls(connection->connectionType());
             continue;
         }
         if(_dsn && !_dsn->bServerAccessible)
         {
             // auto* model = qobject_cast<QStandardItemModel*>(ui->cbConnections->model());
             // if (model) {
             //     QStandardItem* item = model->item(i);
             //     if (item) {
             //         item->setEnabled(false);
             //     }
             // }
             const QModelIndex idx = ui->cbConnections->model()->index(i,0);
             ui->cbConnections->model()->setData(idx, QColor("F8C8DC"), Qt::BackgroundRole);
         }
     }
   }

   cbDbType_selectionChanged(connection->servertype());

   connect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)), this, SLOT(cbDriverTypeSelectionChanged(QString)));

    connect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this,  SLOT(cbDbType_selectionChanged(QString)));

    connect(ui->cbCities, SIGNAL(currentIndexChanged(int)),this, SLOT(cbCitiesSelectionChanged(int)));
    connect(ui->cbCities, SIGNAL(editTextChanged(QString)), this, SLOT(cbCitiesTextChanged(QString)));
    connect(ui->cbCities->lineEdit(), SIGNAL(editingFinished()), this, SLOT(cbCitiesLeave()));

    ui->cbConnections->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->cbConnections, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(cbConnections_contextMenuRequested(QPoint)));
    connect(ui->cbConnections, SIGNAL(currentIndexChanged(int)), this, SLOT(cbConnectionsSelectionChanged(int)));
    connect(ui->cbConnections, SIGNAL(editTextChanged(QString)), this, SLOT(cbConnectionsTextChanged(QString)));
    connect(ui->cbConnections->lineEdit(), &QLineEdit::editingFinished, [=]{
       cbConnectionsTextEditFinished();
    });
    connect(ui->btnTest,SIGNAL(clicked(bool)), this, SLOT(btnTestClicked()));
    connect(ui->btnNew, &QPushButton::clicked, this, [=](){
        DialogNewConnection dlg = DialogNewConnection(this);
        dlg.setCity(config->currCity);
        int rslt = dlg.exec();
        if(rslt == QDialog::Accepted)
        {
            disconnect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)), this, SLOT(cbDriverTypeSelectionChanged(QString)));
            disconnect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this,  SLOT(cbDbType_selectionChanged(QString)));
            setupComboBoxes(dlg.dbType());
            setControls(dlg.connectionType());
            ui->cbDbType->setCurrentText(dlg.dbType());
            ui->cbDriverType->setCurrentText(dlg.driver());
            ui->cbConnect->setCurrentText(dlg.connectionType());
            _connectionString = dlg.connectString();
            if(dlg.dbType()== "MsSql" || dlg.dbType()== "MySql")
                dlg.odbc()->fillDSNCombo(ui->cbODBCDsn,dlg.dbType(),"");
            else
                dlg.odbc()->fillDSNCombo(ui->cbODBCDsn,dlg.dbType(),config->currCity->getLabel());
            int ix = ui->cbODBCDsn->findData(dlg.getDsn()->name);
            ui->cbODBCDsn->setCurrentIndex(ix);
            connection = new Connection();
            City* city = VPtr<City>::asPtr(ui->cbCities->currentData());
            connection->setCityName(city->name());
            if(dlg.availableDatabases().count() >0)
            {
                ui->txtUseDb->clear();
                //ui->txtUseDb->addItems(dlg.availableDatabases());
                ui->txtUseDb->setCompleter(new QCompleter(dlg.availableDatabases()));
                ui->txtUseDb->setText(dlg.useDataBase());
                qDebug() << "use database " << dlg.useDataBase();
            }
            ui->txtHost->setText(dlg.server());
            ui->txtUserId->setText(dlg.uid());
            ui->txtPWD->setText(dlg.pwd());
        }
    });
    // connect(ui->btnNew, &QPushButton::clicked, [=]{
    //     newConnection();
    // });
    connect(ui->btnCancel, SIGNAL(clicked()), this, SLOT(btnCancelClicked()));
    connect(ui->btnSave, SIGNAL(clicked()), this, SLOT(btnSaveClicked()));
    connect(ui->btnDelete, SIGNAL(clicked()), this, SLOT(btnDeleteClicked()));
    connect(ui->btnAbort, &QPushButton::clicked, [=]{exit(EXIT_FAILURE);});
    //connect(ui->cbConnections->lineEdit(), SIGNAL(editingFinished()),this, SLOT(cbConnectionsLeave()));
    connect(ui->txtHost, SIGNAL(editingFinished()), this, SLOT(txtHostLeave()));
    connect(ui->txtPort, SIGNAL(editingFinished()), this, SLOT(txtPortLeave()));
    connect(ui->txtPWD, SIGNAL(editingFinished()), this, SLOT(txtPwdLeave()));
    connect(ui->txtUserId, SIGNAL(editingFinished()),this, SLOT(txtUserIdLeave()));
    connect(ui->txtSqliteFileName, SIGNAL(textChanged(QString)), this, SLOT(txtDsnTextChanged(QString)));
    connect(ui->txtSqliteFileName, SIGNAL(editingFinished()), this, SLOT(ontxtSqliteFileName_editingFinished()));
    ui->cbODBCDsn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->cbODBCDsn, &QComboBox::customContextMenuRequested,this, [=](QPoint pos){
        cbODBCDsn_contextMenuRequested(pos);
    });


    ui->tbView->setIcon(QIcon(":/icons/show-password.png"));
    connect(ui->tbView, &QToolButton::clicked, [=](bool checked){
        if(!checked)
        {
            ui->tbView->setIcon(QIcon(":/icons/show-password.png"));
            ui->txtPWD->setEchoMode(QLineEdit::Password);
        }
        else
        {
            ui->tbView->setIcon(QIcon(":/icons/hidden.png"));
            ui->txtPWD->setEchoMode(QLineEdit::Normal);
        }
    });
    ui->tbView->setChecked(false);
    ui->txtPWD->setEchoMode(QLineEdit::Password);

    // connect(ui->tbReload, &QToolButton::clicked, [=]{
    //     QSqlDatabase db = QSqlDatabase::database(_testCN);
    //    //openTestDb();
    //   if(db.isOpen())
    //       populateDatabases();
    //   else
    //   {
    //       //ui->lblHelp->setStyleSheet("QLabel {  color : #FF8000; }");
    //       setHelp(tr("not open!"),"QLabel {  color : #FF8000; }");
    //   }
    // });
    //connect(ui->txtUseDb, SIGNAL(currentTextChanged(QString)), this, SLOT(txtUseDb_changed()));
    connect(ui->txtUseDb, &QLineEdit::editingFinished, [=](){
        txtUseDb_changed();
    });

    connect(ui->txtHost, &QLineEdit::textChanged,this, [=](QString txt){
        if(ui->txtHost->hasFocus())
            return;
        if(bCheckingHost)
            return;
        checkHost(ui->txtHost->text());
        createDescription();
    });


   connect(ui->cbODBCDsn, SIGNAL(currentIndexChanged(int)), this, SLOT(cbODBCDsn_currentIndex_changed(int)));

   ui->cbConnections->setCurrentIndex(ui->cbConnections->
                                       findText(connection->description()));
   // cbConnectionsSelectionChanged(ui->cbConnections->currentIndex());
   cb_enable(ui->cbDbType,false);

   timer = new QTimer(this);
   timer->setInterval(1000);
   connect(timer, SIGNAL(timeout()), this, SLOT(quickProcess()));
}

void EditConnectionsDlg::setupComboBoxes(QString dbType)
{
    for(int i=0; i < 3; i++)
        setComboBoxItemEnabled(ui->cbConnect, i, false); // make all disabled
    for(int i=0; i < myDrivers.count(); i++)
        setComboBoxItemEnabled(ui->cbDriverType, i, false); // make all disabled

    if(dbType=="Sqlite")
    {
        ui->cbDriverType->setCurrentText("QSQLITE");
        ui->txtSqliteFileName->setText(connection->sqlite_fileName());
        setComboBoxItemEnabled(ui->cbConnect, 0, true); // Sqlite"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QSQLITE"), false); // make all disabled
    }
    else if(dbType=="MySql")
    {
        if(myDrivers.contains("QMYSQL"))
        {
             setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct"
             setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QMySQL"), false); // make all disabled
        }
        setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QODBC"), false); // make all disabled

        ui->cbDriverType->setCurrentText(connection->driver());
        ui->txtDefaultDb->setText(connection->defaultSqlDatabase());
        ui->txtUseDb->setText(connection->database());
    }
    else if(dbType == "MsSql")// MsSql
    {
        setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QODBC"), false); // make all disabled

        ui->cbDriverType->setCurrentText(connection->driver());
        ui->txtDefaultDb->setText(connection->defaultSqlDatabase());
        ui->txtUseDb->setText(connection->database());
    }
    else if(dbType=="PostgreSQL" )
    {
        setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QODBC"), false); // make all disabled
        setComboBoxItemEnabled(ui->cbConnect, 1, true); // direct"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QPSQL"), false); // make all disabled

        if(connection->connectionType()== "ODBC")
        {
        _dsn = odbcUtil->getDsn(connection->dsn());
        if(_dsn)
            ui->txtDefaultDb->setText(_dsn->database);
        }
    }
    else if(dbType=="MimerSql" )
    {
        setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QODBC"), false); // make all disabled
        setComboBoxItemEnabled(ui->cbConnect, 1, true); // direct"
        setComboBoxItemEnabled(ui->cbDriverType, ui->cbDriverType->findText("QMIMER"), false); // make all disabled

        if(connection->connectionType()== "ODBC")
        {
            _dsn = odbcUtil->getDsn(connection->dsn());
            if(_dsn)
                ui->txtDefaultDb->setText(_dsn->database);
        }
    }
    else
    return;

    setControls(ui->cbConnect->currentText());
}

void EditConnectionsDlg::cbDbType_selectionChanged(QString dbType)
{
    setCursor(Qt::WaitCursor);
    disconnect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this, SLOT(cbDbType_selectionChanged(QString)));
    disconnect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)),this,SLOT(cbDriverTypeSelectionChanged(QString)));
    QSqlDatabase db = QSqlDatabase::database(_testCN);
 //ui->btnPgSetup->setVisible(false);
 if(dbType == "Sqlite")
 {
     ui->label_2->setVisible(true);
     ui->txtSqliteFileName->setVisible(true);
     ui->tbBrowse->setVisible(true);
     foreach (QString driver, drivers) {
        int index = ui->cbDriverType->findText(driver);
        setComboBoxItemEnabled(ui->cbDriverType,index, driver == "QSQLITE");
     }

     setComboBoxItemEnabled(ui->cbConnect, 0, true); // Sqlite"
     setComboBoxItemEnabled(ui->cbConnect, 1, false); // Direct");
     setComboBoxItemEnabled(ui->cbConnect, 2, false); // ODBC");
     ui->cbConnect->setCurrentText("Sqlite");
     ui->cbDriverType->setCurrentText("QSQLITE");
     ui->lblSslMode->setVisible(false);
     ui->lblPwdMethod->setVisible(false);
     ui->cbPwdMethod->setVisible(false);
     ui->cbSslMode->setVisible(false);
     ui->txtDefaultDb->setVisible(false);
     ui->txtUseDb->setVisible(false);
 }
 else if(dbType == "MySql")
 {
     ui->label_2->setVisible(false);
     ui->txtSqliteFileName->setVisible(false);
     ui->tbBrowse->setVisible(false);

    ui->cbODBCDsn->setVisible(true);
    odbcUtil->fillDSNCombo(ui->cbODBCDsn,"MySql");
    foreach (QString driver, drivers) {
        int index = ui->cbDriverType->findText(driver);
        setComboBoxItemEnabled(ui->cbDriverType,index,
                          driver == "QMYSQL" || driver == "QMYSQL3"
                          || driver == "QMARIADB" || driver == "QODBC"
                          || driver == "QODBC3");
  }

     setComboBoxItemEnabled(ui->cbConnect, 0, false); // Sqlite"
     setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct");
     setComboBoxItemEnabled(ui->cbConnect, 2, true); //ODBC
     ui->cbDriverType->setCurrentText("QODBC");
     ui->cbConnect->setCurrentText("ODBC");
     ui->lblSslMode->setVisible(false);
     ui->lblPwdMethod->setVisible(false);
     ui->cbPwdMethod->setVisible(false);
     ui->cbSslMode->setVisible(false);
     ui->txtDefaultDb->setVisible(true);
     ui->txtUseDb->setVisible(true);
 }
 else if(dbType == "MsSql")
 {
     ui->label_2->setVisible(false);
     ui->txtSqliteFileName->setVisible(false);
     ui->tbBrowse->setVisible(false);
     ui->cbODBCDsn->setVisible(true);
     odbcUtil->fillDSNCombo(ui->cbODBCDsn,"MsSql");
  foreach (QString driver, drivers) {
   int index = ui->cbDriverType->findText(driver);
   setComboBoxItemEnabled(ui->cbDriverType,index,
                         driver == "QODBC" || driver == "QODBC3" );
  }
     setComboBoxItemEnabled(ui->cbConnect, 0, false); // Sqlite"
     setComboBoxItemEnabled(ui->cbConnect, 1, false); // Direct");
     setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC");
     ui->cbDriverType->setCurrentText("QODBC");
     ui->cbConnect->setCurrentText("ODBC");
     ui->lblSslMode->setVisible(false);
     ui->lblPwdMethod->setVisible(false);
     ui->cbPwdMethod->setVisible(false);
     ui->cbSslMode->setVisible(false);
     ui->txtDefaultDb->setVisible(true);
     ui->txtUseDb->setVisible(true);
 }
 else if(dbType == "PostgreSQL")
 {
     //ui->btnPgSetup->setVisible(true); // disabled. not working yet

     ui->label_2->setVisible(false);
     ui->txtSqliteFileName->setVisible(false);
     ui->tbBrowse->setVisible(false);
     ui->cbODBCDsn->setVisible(true);
     ui->cbDriverType->setCurrentText("QPSQL");
     ui->cbConnect->setCurrentText("Direct");
     ui->cbDbType->setCurrentText("PostgreSQL");
     ui->txtDefaultDb->setVisible(true);
     ui->txtUseDb->setVisible(true);
     odbcUtil->fillDSNCombo(ui->cbODBCDsn,"PostgreSQL");
     bDSNCanBeUsed=false;
     if(!ui->cbODBCDsn->currentText().isEmpty())
     {
         _dsn = odbcUtil->getDsn(ui->cbODBCDsn->currentData().toString());
         db.close();
         db.setDatabaseName(_dsn->name);
         if(db.open())
         {
             populateDatabases();
             ui->txtHost->setText("");
             ui->txtHost->setPlaceholderText(_dsn->server);
             ui->txtPort->setText("");
             ui->txtPort->setPlaceholderText(_dsn->port>0?QString::number(_dsn->port):"");
             ui->txtPWD->setText("");
             ui->txtPWD->setPlaceholderText("dsn's password");
             bDSNCanBeUsed=true;
             setHelp(tr("Connection established to %1, database %2 for user %3")
                         .arg(_dsn->server, _dsn->database, _dsn->userId), "#ff8000");
         }
     }
     foreach (QString driver, drivers) {
         int index = ui->cbDriverType->findText(driver);
         setComboBoxItemEnabled(ui->cbDriverType,index,driver == "QODBC" || driver == "QODBC3" || driver == "QPSQL");
     }
     setComboBoxItemEnabled(ui->cbConnect, 0, false); // Sqlite"
     setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct");
     setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC");
     ui->cbDriverType->setCurrentText("QODBC");
     ui->cbConnect->setCurrentText("ODBC");
     qApp->processEvents();
     ui->lblSslMode->setVisible(true);
     ui->lblPwdMethod->setVisible(true);
     ui->cbPwdMethod->setVisible(true);
     ui->cbSslMode->setVisible(true);
 }
 else if(dbType == "MimerSql")
 {
     //ui->btnPgSetup->setVisible(true); // disabled. not working yet

     ui->label_2->setVisible(false);
     ui->txtSqliteFileName->setVisible(false);
     ui->tbBrowse->setVisible(false);
     ui->cbODBCDsn->setVisible(true);
     ui->cbDriverType->setCurrentText("QMIMER");
     ui->cbConnect->setCurrentText("Direct");
     ui->cbDbType->setCurrentText("MimerSql");
     ui->txtDefaultDb->setVisible(true);
     ui->txtUseDb->setVisible(true);
     odbcUtil->fillDSNCombo(ui->cbODBCDsn,"MimerSql", VPtr<City>::asPtr(ui->cbCities->currentData())->getLabel());
     bDSNCanBeUsed=false;
     if(!ui->cbODBCDsn->currentText().isEmpty())
     {
         _dsn = odbcUtil->getDsn(ui->cbODBCDsn->currentData().toString());
         db.close();
         //db.setDatabaseName(dsn->name);
         Connection::connectToCityMimer(_dsn->database, _dsn->server, _testCN);
         db = QSqlDatabase::database(_testCN);
         QSqlError sqlErr = db.lastError();
         if(sqlErr.type()== QSqlError::NoError)
         {
             if(db.open())
             {
                 populateDatabases();
                 ui->txtHost->setText("");
                 ui->txtHost->setPlaceholderText(_dsn->server);
                 ui->txtPort->setText("");
                 ui->txtPort->setPlaceholderText(_dsn->port>0?QString::number(_dsn->port):"");
                 ui->txtPWD->setText("");
                 ui->txtPWD->setPlaceholderText("dsn's password");
                 bDSNCanBeUsed=true;
             }
         }
     }
     foreach (QString driver, drivers) {
         int index = ui->cbDriverType->findText(driver);
         setComboBoxItemEnabled(ui->cbDriverType,index,driver == "QODBC" || driver == "QODBC3" || driver == "QMIMER");
     }
     setComboBoxItemEnabled(ui->cbConnect, 0, false); // Sqlite"
     setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct");
     setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC");
     ui->cbDriverType->setCurrentText("QODBC");
     ui->cbConnect->setCurrentText("ODBC");
     qApp->processEvents();
     ui->lblSslMode->setVisible(true);
     ui->lblPwdMethod->setVisible(true);
     ui->cbPwdMethod->setVisible(true);
     ui->cbSslMode->setVisible(true);
 }else
 {
  throw IllegalArgumentException("invalid dbType");
 }
 if(dbType != "Sqlite")
 {
  QString driverType = ui->cbDriverType->currentText();
  // driver type must be either QMYSQL  or QODBC
  if(!(driverType == "QMYSQL"  || driverType == "QODBC" ))
  {
   ui->cbDriverType->setCurrentText("QODBC");
   ui->cbConnect->setCurrentText("ODBC");
  }
 }
 setControls(ui->cbConnect->currentText());
 connect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this, SLOT(cbDbType_selectionChanged(QString)));
 connect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)),this,SLOT(cbDriverTypeSelectionChanged(QString)));
 createDescription();
 setCursor(Qt::ArrowCursor);
}

void EditConnectionsDlg::setCity(City* city)
{
    //refreshCities();

    int ix = ui->cbCities->findData(VPtr<City>::asQVariant(city));
    if(ix <0)
    {
     ui->cbCities->addItem(city->name(), VPtr<City>::asQVariant(city));
     ix = ui->cbCities->count()-1;
    }
    ui->cbCities->setCurrentIndex(ix);
    currCity = city;
    connection = city->connections.at(0);

    ui->cbConnections->clear();
    for(int i=0; i < city->connections.count(); i++)
    {
     Connection* connection = city->connections.at(i);
     setControls(connection->connectionType());
     ui->cbConnections->addItem(connection->description(),VPtr<Connection>::asQVariant(connection));
    }
}

EditConnectionsDlg::~EditConnectionsDlg()
{
 delete ui;
}

void EditConnectionsDlg::cbCitiesSelectionChanged(int sel)
{
 Q_UNUSED(sel)
// QString name = ui->cbCities->currentText();
// foreach(City* c, config->cityList)
// {
//  if(c->name() == name)
//  {
 _testConnection = nullptr;
   currCity = VPtr<City>::asPtr(ui->cbCities->currentData());
   if(currCity == nullptr)
       return;
   ui->cbConnections->clear();
   //ui->cbConnections->addItem(tr("Add new connection"));
   foreach(Connection* cn, currCity->connections)
   {
    ui->cbConnections->addItem(cn->description(), VPtr<Connection>::asQVariant(cn));
   }
   //ui->cbConnections->setCurrentIndex(currCity->curConnectionId);
   ui->cbConnections->setCurrentText(currCity->connections.at(currCity->curConnectionId)->description());
   //cbConnectionsSelectionChanged(currCity->curConnectionId);
   ui->btnNew->setEnabled(true);
   return;
//  }
// }
}

void EditConnectionsDlg::cbCitiesTextChanged(QString text)
{
    bCbCitiesTextChanged = true;
    if(ui->cbCities->isEditable())
        return;
    if(ui->cbCities->currentIndex() < ui->cbCities->count())
    {
        ui->cbCities->setCurrentIndex(ui->cbCities->count()-1);
    }
}


void EditConnectionsDlg::cbCitiesLeave()
{
 if(bCbCitiesTextChanged)
 {
  QString name = ui->cbCities->currentText();

  foreach(City* c, config->cityList())
  {
   // name already present
   if(c->name() == name)
   {
    ui->cbConnections->clear();
    //ui->cbConnections->addItem(tr("Add new connection"));
    ui->txtSqliteFileName->setText("");

    foreach(Connection* cn, c->connections)
    {
     ui->cbConnections->addItem(cn->description(), VPtr<Connection>::asQVariant(cn));
    }
    return;
   }
  }
  // new city
  City* c = new City();
  c->name() = name;
  c->curConnectionId = -1;
  c->curExportConnId = -1;
  //c->setId(0);
  ui->cbCities->addItem(name);
  config->addCity(c);
  //c->id() = config->cityList().count()-1;
  ui->cbConnections->clear();
  //ui->cbConnections->addItem(tr("Add new connection"));
  ui->txtSqliteFileName->setText("");
 }
}

void EditConnectionsDlg::cbConnectionsSelectionChanged(int sel)
{
    if(sel < 0)
        return;
    ui->lblHelp->clear();
    ui->btnTest->setEnabled(false);
    ui->btnSave->setEnabled(false);
    ui->btnDelete->setEnabled(true);
    connection = VPtr<Connection>::asPtr(ui->cbConnections->itemData(sel));
    if(connection == nullptr)
        connection = new Connection();
    if(!dbTypes.contains( connection->servertype()) || !myDrivers.contains(connection->driver()))
    {
        setHelp(tr("The connection is invalid. Select dbType and driver type!"), "#FF8000");

        disconnect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this, SLOT(cbDbType_selectionChanged(QString)));
        disconnect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)), this, SLOT(cbDriverTypeSelectionChanged(QString)));
        disconnect(ui->cbODBCDsn, SIGNAL(currentIndexChanged(int)), this, SLOT(cbODBCDsn_currentIndex_changed(int)));

        ui->cbDbType->clear();
        ui->cbDbType->addItems(dbTypes);
        ui->cbDriverType->clear();
        ui->cbDriverType->addItems(myDrivers);
        ui->cbConnect->clear();
        ui->cbConnect->addItem("Sqlite");
        ui->cbConnect->addItem("Direct");
        ui->cbConnect->addItem("ODBC");
        connect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this, SLOT(cbDbType_selectionChanged(QString)));
        connect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)), this, SLOT(cbDriverTypeSelectionChanged(QString)));
        connect(ui->cbODBCDsn, SIGNAL(currentIndexChanged(int)), this, SLOT(cbODBCDsn_currentIndex_changed(int)));
        return;
    }
    setCursor(Qt::WaitCursor);
    disconnect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this, SLOT(cbDbType_selectionChanged(QString)));
    disconnect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)), this, SLOT(cbDriverTypeSelectionChanged(QString)));
    disconnect(ui->cbODBCDsn, SIGNAL(currentIndexChanged(int)), this, SLOT(cbODBCDsn_currentIndex_changed(int)));

    // Clean up older connection instance on the main thread safely
    QSqlDatabase db;
    if (QSqlDatabase::contains(_testCN)) {
        {
            QSqlDatabase oldDb = QSqlDatabase::database(_testCN);
            if (oldDb.isOpen()) oldDb.close();
        }
        // FIX WARNING: Clear the outer 'db' reference before removing from registry
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(_testCN);
    }
    ui->btnSave->setEnabled(false);
    ui->lblHelp->clear();
 // ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    qApp->processEvents();
    _testConnection = nullptr;

    connectionChanging = true;
//    db = QSqlDatabase::addDatabase(connection->driver(),_testCN);

    setupComboBoxes(connection->servertype());

    ui->btnDelete->setEnabled(true);

    ui->cbDbType->setCurrentIndex(ui->cbDbType->findText(connection->servertype()));
    ui->cbDriverType->setCurrentIndex(ui->cbDriverType->findText(connection->driver()));
    ui->cbConnect->setCurrentIndex(ui->cbConnect->findText(connection->connectionType()));
    setControls(connection->connectionType());
    setCursor(Qt::WaitCursor);
    qApp->processEvents();

    if(ui->cbConnect->currentText()== "Sqlite") // Sqlite
    {
        ui->txtSqliteFileName->setText(connection->sqlite_fileName());
    }
    else if(ui->cbConnect->currentText() == "Direct") // Direct
    {
        ui->txtHost->setText(connection->host());
        if(!bCheckingHost)
        {
            checkHost(connection->host());
        }
        ui->txtPort->setText(QString::number(connection->port()));
        if(connection->port() < 1)
        {
          if(connection->servertype() == "MsSql")
              ui->txtPort->setText("1443");
          if(connection->servertype() == "MySql")
              ui->txtPort->setText("3306");
          if(connection->servertype() == "PostgreSQL")
              ui->txtPort->setText("5432");
        }
        ui->txtHost->setPlaceholderText(connection->host());
        if(!connection->userId().isEmpty() && !connection->pwd().isEmpty())
        {
            ui->txtUserId->clear();
            ui->txtPWD->clear();
            ui->txtUserId->setPlaceholderText("provided in DSN");
        }
        else
        {
            ui->txtUserId->setText(connection->userId());
            ui->txtPWD->setText(connection->pwd());
        }
        ui->cbODBCDsn->setCurrentIndex(ui->cbODBCDsn->findData(connection->dsn()));
        ui->txtDefaultDb->setText(connection->defaultSqlDatabase());
        ui->txtUseDb->setText(connection->database());
        if(connection->database().isEmpty())
          connection->setDatabase(connection->defaultSqlDatabase());
        logonInBackground(ui->txtUseDb->text().isEmpty() ? connection->database() : ui->txtUseDb->text(),
                          connection->driver(),
                          "",
                          connection->servertype(),
                          "Direct",
                          ui->txtHost->text().isEmpty() ? connection->host()  :   ui->txtHost->text(),
                          ui->txtUserId->text().isEmpty() ? connection->userId() : ui->txtUserId->text(),
                          ui->txtPWD->text().isEmpty() ? connection->pwd() : ui->txtPWD->text(),
                          true);
#if 0
        if(bDSNCanBeUsed && openTestDb())
        {
          if(ui->cbConnect->currentText() != "Sqlite")
          {
            populateDatabases();
          }
          //ui->lblHelp->setStyleSheet("color: green");
          setHelp(tr("OK database has %1 tables").arg(db.tables().count()),"color: green");
          ui->tbReload->click();
        }
        ui->txtUseDb->setText(connection->defaultSqlDatabase());
#endif
    }
    else
    {
        // ODBC (MsSql, MySql/MariaDb or PostgreSQL
        ui->txtHost->clear();
        ui->txtDefaultDb->clear();
        ui->txtPWD->clear();
        ui->txtUserId->clear();
        ui->txtUseDb->clear();
        _dsn = odbcUtil->getDsn(connection->dsn());
        if(_dsn == nullptr)
        {
            setHelp(tr("Connection uses unkown DSN '%1'").arg(connection->dsn()),"color:magenta");
            setCursor(Qt::ArrowCursor);
            connect(ui->cbODBCDsn, SIGNAL(currentIndexChanged(int)), this, SLOT(cbODBCDsn_currentIndex_changed(int)));
            return;
        }
        ui->cbODBCDsn->setVisible(true);
        odbcUtil->fillDSNCombo(ui->cbODBCDsn, ui->cbDbType->currentText());
        ui->cbODBCDsn->setCurrentIndex(ui->cbODBCDsn->findData( connection->dsn()));
        if(!connection->connectString().isEmpty())
        {
            QMap<QString,QString> map = connection->decodeConnectionString(connection->connectString());
            if(connection->servertype() == "MimerSql")
            {
                ui->txtUseDb->setText(map.value("DATABASE"));
                if(map.value("NODE") == _dsn->server)
                    ui->txtHost->setPlaceholderText(_dsn->server);
                else
                    ui->txtHost->setPlaceholderText(map.value("NODE"));
                ui->txtDefaultDb->setText(_dsn->database);
                ui->txtUserId->setPlaceholderText(map.value("UID"));
                ui->txtPWD->setPlaceholderText("******");
            }
            else
            {
                // PostgreSQL
                ui->txtUseDb->setText(map.value("Database"));
                if(map.value("Server") == _dsn->server)
                    ui->txtHost->setPlaceholderText(_dsn->server);
                else
                    ui->txtHost->setPlaceholderText(map.value("Server"));
                ui->txtDefaultDb->setText(_dsn->database);
                ui->txtUserId->setPlaceholderText(map.value("User Id"));
                ui->txtPWD->setPlaceholderText("******");
            }
        }
        else
        {
            ui->txtUseDb->setText(connection->database());
            ui->txtHost->setPlaceholderText(_dsn->server);
            if(!connection->host().isEmpty())
                ui->txtHost->setText(connection->host());
            ui->txtDefaultDb->setText(_dsn->database);
            if(connection->userId()!= _dsn->userId)
                ui->txtUserId->setText(connection->userId());
            if(connection->database() != _dsn->database)
                ui->txtUseDb->setText(connection->database());
        }

        db.close();
    }
    cb_enable(ui->cbDbType,false);

    connectionChanging=false;
    connect(ui->cbDbType,SIGNAL(currentTextChanged(QString)), this, SLOT(cbDbType_selectionChanged(QString)));
    connect(ui->cbDriverType, SIGNAL(currentTextChanged(QString)), this, SLOT(cbDriverTypeSelectionChanged(QString)));
    connect(ui->cbODBCDsn, SIGNAL(currentIndexChanged(int)), this, SLOT(cbODBCDsn_currentIndex_changed(int)));
    ui->btnTest->setEnabled(true);
    setCursor(Qt::ArrowCursor);
} // end cbConnectionsSelectionChanged

void EditConnectionsDlg::cbODBCDsn_currentIndex_changed(int ix)
{
    _testConnection = nullptr;
    QSqlDatabase db = QSqlDatabase::database(_testCN);

    _dsn = odbcUtil->getDsn(ui->cbODBCDsn->currentData().toString());
    if(_dsn == nullptr)
        return;
    ui->btnTest->setEnabled(true);
    ui->txtHost->setText("");
    ui->txtHost->setPlaceholderText(_dsn->server);
    ui->txtPort->setText("");
    ui->txtUserId->setText("");
    ui->txtUserId->setPlaceholderText(_dsn->userId);
    if(!_dsn->userId.isEmpty() && !_dsn->password().isEmpty())
        ui->txtPWD->setPlaceholderText("********");
    else
        ui->txtPWD->setPlaceholderText("enter user password");
    ui->txtUseDb->clear();

    QString key = _dsn->createSecureVaultKey();
#ifdef QTKEYCHAIN_VERSION_6

    SecureVault* vault = new SecureVault(this);
    vault->loadPassword(key,[=](const QString &password) {
        if(password.isEmpty())
            qDebug() << "no saved password for " <<key;
        else
        {
            ui->txtPWD->setText(password);
            _dsn->setPassword(password);
        }
    });
#endif
    if(connection->connectionType() != ui->cbConnect->currentText())
        connection->setConnectionType(ui->cbConnect->currentText());
    if(connection->driver().isEmpty())
        connection->setDriver(ui->cbDriverType->currentText());
    if(connection->servertype().isEmpty())
        connection->setServerType(ui->cbDbType->currentText());
    QString database = connection->database();
    if(database.isEmpty() && _dsn )
        database = _dsn->database;
    if(!ui->txtUseDb->text().isEmpty())
        database = ui->txtUseDb->text();
    logonInBackground(database,
                        connection->driver(),
                        _dsn->name,
                        connection->servertype(),
                        "ODBC",
                        ui->txtHost->text().isEmpty() ? _dsn->server  :   ui->txtHost->text(),
                        ui->txtUserId->text(),
                        ui->txtPWD->text(),
                      true);

#if 0
    bDSNCanBeUsed =false;
    QString drvName = db.driverName();
    if(drvName.isEmpty())
        db = QSqlDatabase::addDatabase("QODBC", _testCN);
    db.setDatabaseName(ui->cbODBCDsn->currentData().toString());

    bDSNCanBeUsed = db.open();
    if(bDSNCanBeUsed)
    {
        populateDatabases();
        ui->txtHost->setPlaceholderText(_dsn->server);
        ui->txtDefaultDb->setText(_dsn->database);
        ui->txtPort->setPlaceholderText(QString::number(_dsn->port));
        ui->txtUserId->setPlaceholderText(_dsn->userId);
        ui->txtPWD->setPlaceholderText("dsn password");
    }

    if(ui->cbDbType->currentText() == "PostgreSQL")
    {
        if(_dsn->userId == "postgres")
            bDSNCanBeUsed = false;  // don't want to use superuser
        if(!_dsn->server.isEmpty())
        {
            ui->txtHost->setText(_dsn->server);
        }
        if(!_dsn->userId.isEmpty())
        {
            ui->txtUserId->setText(_dsn->userId);
            ui->txtUserId->setPlaceholderText(_dsn->userId);

        }
        if(!_dsn->password.isEmpty())
        {
            ui->txtPWD->setText(_dsn->password);
            ui->txtPWD->setPlaceholderText("dsn password");
        }
        if(!_dsn->database.isEmpty())
        {
            ui->txtDefaultDb->setText(_dsn->database);
            ui->txtUseDb->setPlaceholderText(_dsn->database);
            ui->txtUseDb->setText(_dsn->database);
        }
    }

    if(ui->cbDbType->currentText() == "MsSql")
    {
        if(!_dsn->database.isEmpty())
        {
            ui->txtDefaultDb->setText(_dsn->database);
            ui->txtUseDb->setPlaceholderText(_dsn->database);
        }
        if(!_dsn->server.isEmpty())
        {
            ui->txtHost->setText(_dsn->server);
            ui->txtHost->setPlaceholderText(_dsn->server);
        }
        if(!_dsn->password.isEmpty())
        {
            ui->txtUserId->setText(_dsn->userId);
            ui->txtUserId->setPlaceholderText(_dsn->userId);
            ui->txtPWD->setPlaceholderText("enter password");
        }
    }
    if(ui->cbDbType->currentText() == "MySql")
    {
        if(!_dsn->database.isEmpty())
        {
            ui->txtDefaultDb->setText(_dsn->database);
            ui->txtUseDb->setPlaceholderText(_dsn->database);
        }
        if(!_dsn->server.isEmpty())
        {
            ui->txtHost->setText(_dsn->server);
            ui->txtHost->setPlaceholderText(_dsn->server);
        }
        if(!_dsn->userId.isEmpty())
        {
            ui->txtUserId->setText(_dsn->userId);
            ui->txtUserId->setText(_dsn->userId);
            ui->txtPWD->setText(_dsn->password);
        }
    }

    createDescription();

    if(db.open())
    {
        setHelp("DSN open","color:green");
        ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
    }
    else
    {
        setHelp(db.lastError().text(),"color:red");
        ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    }
#endif
}

void EditConnectionsDlg::cbConnections_contextMenuRequested(QPoint pos)
{
    QMenu menu;
    QAction* deleteAct = new QAction(tr("Delete connection"),this);
    connect(deleteAct, &QAction::triggered, [=]{
        QString txt = ui->cbConnections->currentText();
        int index = ui->cbConnections->currentIndex();
        Connection* c = VPtr<Connection>::asPtr(ui->cbConnections->currentData());
        config->currCity->connections.removeOne(c);
    });
    menu.addAction(deleteAct);
    menu.exec(QCursor::pos());
}

void EditConnectionsDlg::cbODBCDsn_contextMenuRequested(QPoint pos)
{
    //QMenu *contextMenu = ui->cbODBCDsn->lineEdit()->createStandardContextMenu();
    QLineEdit* edit = ui->cbODBCDsn->lineEdit();
    QMenu* contextMenu = new QMenu();
    if(edit)
        contextMenu = edit->createStandardContextMenu();
    // Add a visual separator if the standard menu isn't empty
    if (!contextMenu->isEmpty()) {
        contextMenu->addSeparator();
    }
    QAction* refreshAct = new QAction(tr("Refresh"),this);
    connect(refreshAct, &QAction::triggered, [=]{
        odbcUtil->initialize();
        odbcUtil->fillDSNCombo(ui->cbODBCDsn, ui->cbDbType->currentText());
    });
    DSN* dsn = odbcUtil->getDsn(ui->cbODBCDsn->currentData().toString());
#ifndef QTKEYCHAIN_VERSION_6

    if(dsn->pwdInDsn.isEmpty() && !ui->txtPWD->text().isEmpty() && !dsn->userId.isEmpty())
    {
        QAction* savePwdAct = new QAction(tr("Save Password"), this);
        savePwdAct->setToolTip(tr("Save password in secure store"));
        connect(savePwdAct, &QAction::triggered,this,[=]{
            QString key = dsn->secureVaultKey();
            SecureVault* vault = new SecureVault(this);
            vault->savePassword(key, ui->txtPWD->text());
        });
        contextMenu->addAction(savePwdAct);
    }
#endif
    contextMenu->addAction(refreshAct);
    contextMenu->exec(QCursor::pos());
}

void EditConnectionsDlg::cbDriverTypeSelectionChanged(QString sel)
{
 Q_UNUSED(sel)
    createDescription();

 QString text = ui->cbDriverType->currentText();
 QString connectionType = ui->cbConnect->currentText();
 Connection*  c = VPtr<Connection>::asPtr(ui->cbConnections->currentData());
 //QString driverType = c->driver();
 QString driverType = ui->cbDriverType->currentText();
 QString dbType = ui->cbDbType->currentText();

 if(dbType == "Sqlite" && (driverType == "QSQLITE" || driverType == "QSQLITE3"))
 {
  ui->cbDbType->setCurrentIndex(ui->cbDbType->findText("Sqlite"));
  if(ui->cbConnect->currentText() != "Sqlite")
   ui->cbConnect->setCurrentText("Sqlite");
 }
 else if(dbType == "MySql" && (driverType == "QMYSQL" || driverType == "QMYSQL3"
         || driverType == "QMARIADB" || driverType == "QMARIADB"))
 {
  ui->cbDbType->setCurrentIndex(ui->cbDbType->findText("MySql"));
    //ui->cbConnect->setCurrentIndex(ui->cbConnect->findText(c->connectionType()));
    ui->cbODBCDsn->setVisible(true);
    setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct");
    ui->cbConnect->setCurrentIndex(1);
    setControls("Direct");
    qDebug() << QCoreApplication::libraryPaths().join(",");
    qDebug() << QSqlDatabase::drivers().join(",");
    ui->txtPort->setText("3306");
    setComboBoxItemEnabled(ui->cbConnect, 0, false); // Sqlite"
    setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct");
    setComboBoxItemEnabled(ui->cbConnect, 2, false); // ODBC");

 }
 else if(dbType == "PostgreSQL" && driverType == "QPSQL")
 {
     ui->cbODBCDsn->setVisible(false);
     setComboBoxItemEnabled(ui->cbConnect, 1, true); // Direct");
     ui->cbConnect->setCurrentIndex(1);
     setControls("Direct");
     ui->txtHost->setEnabled(true);
     ui->txtPort->setEnabled(true);
     ui->txtPWD->setEnabled(true);
     ui->txtUserId->setEnabled(true);
     ui->txtPort->setText("5432");
 }
 else if((dbType == "MySql" || dbType == "MsSql" || dbType == "PostgreSQL" ) && (ui->cbDriverType->currentText() == "QODBC"
          || ui->cbDriverType->currentText() == "QODBC3"))
 {
     ui->cbODBCDsn->setVisible(true);
     //odbcUtil->fillDSNCombo(ui->cbODBCDsn, dbType);
     if(!((ui->cbDbType->currentText() == "MySql") || (ui->cbDbType->currentText() == "MsSql")))
         ui->cbDbType->setCurrentIndex(ui->cbDbType->findText(c->servertype()));
     ui->txtHost->setEnabled(true);
     ui->txtPort->setEnabled(true);
     ui->txtPWD->setEnabled(true);
     ui->txtUserId->setEnabled(true);
     if(dbType == "MySql")
         ui->txtPort->setText("3306");
     if(dbType == "PostgreSQL")
         ui->txtPort->setText("5432");
     if(dbType == "MsSql")
         ui->txtPort->setText("1443");
     setComboBoxItemEnabled(ui->cbConnect, 0, false); // Sqlite"
     setComboBoxItemEnabled(ui->cbConnect, 1, false); // Direct");
     setComboBoxItemEnabled(ui->cbConnect, 2, true); // ODBC");
     ui->cbConnect->setCurrentIndex(2);
 }
 setControls(ui->cbConnect->currentText());
}

void EditConnectionsDlg::setControls(QString txt)
{
 if(txt == "Direct")
 {
  ui->label_2->setVisible(false);
  ui->txtSqliteFileName->setVisible(false);
  ui->tbBrowse->setVisible(false);
  //ui->cbDbType->setCurrentIndex(ix);
  ui->txtHost->setEnabled(true);
  ui->txtPort->setEnabled(true);
  ui->txtSqliteFileName->setText("");
  ui->txtSqliteFileName->setPlaceholderText("select MySqlDatabase");
  //ui->cbConnections->setCurrentText(tr("MySql Connection"));
  ui->txtPWD->setEnabled(true);
  ui->tbView->setEnabled(true);
  ui->txtUserId->setEnabled(true);
  if(ui->cbDbType->currentText() == "MySql")
      ui->txtPort->setText("3306");
  if(ui->cbDbType->currentText() == "PostgreSQL")
      ui->txtPort->setText("5432");
  if(ui->cbDbType->currentText() == "MsSql")
      ui->txtPort->setText("1443");


  // use database (required for ODBC or Direct)
  ui->label_10->setVisible(true);
  ui->txtUseDb->setVisible(true);
  ui->label_13->setVisible(true);
  ui->txtDefaultDb->setVisible(true);
  //ui->tbReload->setVisible(true);
  // host (required for ODBC, MYSQL)
  ui->label_4->setVisible(true);
  ui->label_5->setVisible(true);
  ui->txtHost->setVisible(true);
  ui->txtPort->setVisible(true);
  // userId/Password (required for ODBC, MYSQL)
  ui->label_6->setVisible(true);
  ui->txtUserId->setVisible(true);
  ui->label_7->setVisible(true);
  ui->txtPWD->setVisible(true);
  ui->tbView->setVisible(true);
  ui->tbBrowse->setVisible(false); // browse, only for Sqlite.
  ui->label_2->setVisible(false);
  ui->label_2->setText(tr("DSN")+":");
  ui->txtSqliteFileName->setVisible(false);
  ui->txtSqliteFileName->setCompleter(nullptr);
  ui->label_12->setVisible(false);
  ui->cbODBCDsn->setVisible(false);
  ui->lblSslMode->setVisible(false);
  ui->lblPwdMethod->setVisible(false);
  ui->cbPwdMethod->setVisible(false);
  ui->cbSslMode->setVisible(false);
  ui->chkSavePwd->setVisible(true);
 }
 else if(txt == "ODBC")
 {
  ui->txtPWD->setVisible(true);
  ui->tbView->setVisible(true);

  ui->label_2->setText("DSN:");
  //ui->cbDbType->setCurrentIndex(1);
  ui->txtHost->setEnabled(false);
  ui->txtPort->setEnabled(false);
  ui->txtPWD->setEnabled(true);
  ui->tbView->setEnabled(true);
  ui->txtUserId->setEnabled(true);

  // use database (required for ODBC)
  ui->label_10->setVisible(true);
  ui->txtUseDb->setVisible(true);
  ui->label_13->setVisible(true);
  ui->txtDefaultDb->setVisible(true);
  //ui->tbReload->setVisible(true);
  // host (required for MYSQL)
  ui->label_4->setVisible(true); // Host:
  ui->label_5->setVisible(true); // Port:
  ui->txtHost->setVisible(true);
  ui->txtHost->setEnabled(true);
  ui->txtPort->setEnabled(true);
  ui->txtPort->setVisible(true);
  // userId/Password (required for MYSQL)
  ui->label_6->setVisible(true); // User id:
  ui->txtUserId->setEnabled(true);
  ui->txtUserId->setVisible(true);
  ui->label_7->setVisible(true); // Password:
  ui->txtPWD->setEnabled(true);
  ui->txtPWD->setVisible(true);
  ui->tbView->setVisible(true); // view password
  ui->tbBrowse->setVisible(false); // browse, only for Sqlite.
  ui->label_2->setVisible(false);
  ui->txtSqliteFileName->setVisible(true);
  ui->txtDefaultDb->setEnabled(false);
  ui->tbBrowse->setVisible(false);
  //ui->label_2->setText(tr("ODBC DSN")+":");
  ui->txtSqliteFileName->setVisible(false);
  ui->label_12->setVisible(true);
  ui->cbODBCDsn->setVisible(true);
  ui->chkSavePwd->setVisible(true);
  if(ui->cbDbType->currentText()=="PostgreSQL")
  {
      ui->lblSslMode->setVisible(true);
      ui->lblPwdMethod->setVisible(true);
      ui->cbPwdMethod->setVisible(true);
      ui->cbSslMode->setVisible(true);
  }
  else
  {
      ui->lblSslMode->setVisible(false);
      ui->lblPwdMethod->setVisible(false);
      ui->cbPwdMethod->setVisible(false);
      ui->cbSslMode->setVisible(false);
  }
 }
 else if(txt == "Sqlite") // Sqlite (Sqlite only)
 {
  ui->label_2->setText("Database:");
  //ui->cbDbType->setCurrentIndex(2);  // "Sqlite"
  ui->txtHost->setEnabled(false);
  ui->txtPort->setEnabled(false);
  ui->tbBrowse->setVisible(true);
  ui->txtPWD->setEnabled(false);
  ui->tbView->setEnabled(false);
  ui->txtUserId->setEnabled(false);
  ui->txtHost->setText("");
  ui->txtPort->setText("");
  ui->txtPWD->setText("");
  ui->txtUserId->setText("");
  ui->chkSavePwd->hide();

  // use database (required for ODBC)
  ui->label_10->setVisible(false);
  ui->txtUseDb->setVisible(false);
  ui->label_13->setVisible(false);
  ui->txtDefaultDb->setVisible(false);
  //ui->tbReload->setVisible(false);
  // host (required for ODBC, MYSQL)
  ui->label_4->setVisible(false);
  ui->label_5->setVisible(false);
  ui->txtHost->setVisible(false);
  ui->txtPort->setVisible(false);
  // userId/Password (required for ODBC, MYSQL)
  ui->label_6->setVisible(false);
  ui->txtUserId->setVisible(false);
  ui->label_7->setVisible(false);
  ui->txtPWD->setVisible(false);
  ui->tbView->setVisible(false);
  ui->tbBrowse->setVisible(true); // browse, only for Sqlite.
  ui->label_2->setVisible(true);
  ui->label_2->setText(tr("DSN")+":");
  ui->txtSqliteFileName->setVisible(true);
  ui->txtSqliteFileName->setCompleter(nullptr);
  ui->label_12->setVisible(false);
  ui->cbODBCDsn->setVisible(false);
  ui->lblSslMode->setVisible(false);
  ui->lblPwdMethod->setVisible(false);
  ui->cbPwdMethod->setVisible(false);
  ui->cbSslMode->setVisible(false);
 }
}

#if 0
#ifndef Q_OS_WIN
void EditConnectionsDlg::findODBCDsn(QString iniFile, QStringList* dsnList)
{
 QFile ini(iniFile);
 QList<QPair<QString, QString>> list;
 QString entry;

 if(ini.open(QIODevice::ReadOnly | QIODevice::Text))
 {
  while(!ini.atEnd())
  {
   QString str = ini.readLine();
   if(str.contains("[ODBC Data Sources]") || str.contains("[Default]") || str.contains("FreeTDS"))
    continue;

   if(str.contains("["))
   {
    if(!entry.isEmpty())
    {
     odbcPairMap.insert(entry,list);
     entry = "";
     list.clear();
    }

    int first = str.indexOf("[")+1;
    int last = str.indexOf("]");
    if((last - first) > 0)
    {
      entry = str.mid(first, last-first);
      if(entry == "ODBC")
        continue;
      if(!dsnList->contains(entry.trimmed()))
        dsnList->append(entry.trimmed());
    }
   }
   else
   {
    // get parameter pairs
    QStringList sl = str.split("=");
    if(sl.count() ==2)
    {
      QPair<QString, QString> pair(sl.at(0).trimmed(),sl.at(1).trimmed());
      list.append(pair);
    }
   }
  }
  odbcPairMap.insert(entry,list);
 }
 else
 {
  qDebug()<< ini.errorString();
 }
 ini.close();

 qDebug()<<ini.fileName();
 qDebug()<< "number of databases" << QString("%1").arg(databases.count());
}

QString EditConnectionsDlg::getODBCDSNValue(QString iniFile, QString dsn, QString key)
{
    QFile ini(iniFile);
    if(ini.open(QIODevice::ReadOnly | QIODevice::Text))
    {
      while(!ini.atEnd())
      {
         QString str = ini.readLine();
          if(str.contains("["+dsn+"]"))
         {
             while(!ini.atEnd())
             {
                 QString str2 = ini.readLine().trimmed();
                 QStringList sl = str2.split("=");
                 if(sl.count()==2 && sl.at(0).trimmed()== key)
                   return sl.at(1).trimmed();
             }
         }
      }
    }
    return "";
}
#endif
#endif
void EditConnectionsDlg::btnTestClicked()
{
   removeEmptyFiles();
   ui->lblHelp->clear();
   ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
   qApp->processEvents();
   ui->btnSave->setEnabled(false);

   if(ui->cbConnections->lineEdit()->text().isEmpty())
   {
       QString newDescr = QString(ui->cbDbType->currentText() + " " + ui->txtHost->text() + " "
                                  + ui->cbConnect->currentText() + " connection ("+ui->txtUseDb->text() + ")" );
       this->connection->setDescription(newDescr);
       ui->cbConnections->addItem(newDescr, VPtr<Connection>::asQVariant(connection));
   }
   if(!openTestDb())
       return;
   connection->setValid(testConnection());
   if(connection->isValid())
       ui->btnSave->setEnabled(true);

   setCursor(Qt::ArrowCursor);
}

void EditConnectionsDlg::btnCancelClicked()
{
 if(ui->cbConnect->currentText() == "Sqlite")
 {
    removeEmptyFiles();
 }
 this->rejected();
 this->close();
}

void EditConnectionsDlg::removeEmptyFiles()
{
    QDir dbDir(basePath);
    QStringList filters;
    filters << "*.sqlite3" ;
    dbDir.setNameFilters(filters);
    dbDir.setFilter(QDir::Files);
    QFileInfoList list = dbDir.entryInfoList();
    for(QFileInfo fi : list)
    {
        if(fi.size() == 0 && fi.exists())
        {
          QFile f(fi.absoluteFilePath());
          f.remove();
        }
    }
}

void EditConnectionsDlg::btnSaveClicked()
{
   ui->lblHelp->clear();
   ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
   if(ui->cbConnections->currentText().isEmpty())
   {
      //ui->lblHelp->setStyleSheet("QLabel {  color : blue; }");
      setHelp(tr("Edit the new connection's description"),"color:blue");
      createDescription();
      ui->btnSave->setEnabled(false);
      return;
   }
   if(ui->txtSqliteFileName->text() == "" && ui->cbDbType->currentText() == "Sqlite")
   {
     //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
     setHelp(tr("Database or DSN name required"),"color:red");
     ui->btnSave->setEnabled(false);
     return;
   }
   if(ui->cbDriverType->currentText() == "")
   {
     ui->lblHelp->setStyleSheet("QLabel {  color : #FF8000; }");
     setHelp(tr("Select driver Type"),"color:#ff8000");
     ui->btnSave->setEnabled(false);
     return;
   }
   if(ui->cbConnections->currentText().isEmpty())
   {
      //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
      setHelp(tr("Connection description cannot be blank and must be unique!"),"color:red");
      ui->btnSave->setEnabled(false);
      return;
   }
   if(ui->cbConnect->currentText() == "Direct")
   {
      if(ui->txtUserId->text() == "")
      {
         //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
         setHelp(tr("User Id required"),"color:red");
         ui->btnSave->setEnabled(false);
         return;
      }
   }
   if(ui->cbDbType->currentText() != "Sqlite" && ui->cbDbType->currentText() != "MimerSql" && ui->txtUseDb->text().isEmpty())
   {
       //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
       setHelp(tr("Use database required"),"color:red");
       ui->btnSave->setEnabled(false);
       return;
   }

   if(!_testConnection || (_testConnection && !_testConnection->verified()))
   {
       if(!testConnection(true)) // create files or databases
         return;
   }

   QSqlDatabase db = QSqlDatabase::database(_testCN);

   if(!config->cityList().contains(currCity))
       config->addCity(currCity);
   if(connection->description() != ui->cbConnections->currentText())
   {
       currCity->connectionByDescr.remove(connection->description());
   }
   connection->setDescription(ui->cbConnections->currentText());
   currCity->connectionByDescr.insert(ui->cbConnections->currentText(),connection);
   connection->setDriver(ui->cbDriverType->currentText());
   connection->setServerType(ui->cbDbType->currentText());
   connection->setConnectionType(ui->cbConnect->currentText());
   connection->setCityName(currCity->name());
   connection->setHost(ui->txtHost->text());
   int id = findId(connection);

  if(ui->cbDbType->currentText() == "MySql" || ui->cbDbType->currentText() == "MsSql"
       || ui->cbDbType->currentText() == "PostgreSQL" || ui->cbDbType->currentText() == "MimerSql")
  {
     //connection->setOdbcConnectorName(ui->txtSqliteFileName->text());
     connection->setDSN(ui->cbODBCDsn->currentData().toString());
     connection->setDefaultSqlDatabase(ui->txtDefaultDb->text());
     connection->setDatabase(ui->txtUseDb->text());
     connection->setUserId(ui->txtUserId->text());
     connection->setPWD(ui->txtPWD->text());
     if((ui->cbDbType->currentText() == "PostgreSQL" || ui->cbDbType->currentText() == "MimerSql")
         && ui->cbConnect->currentText()=="ODBC")
     {
         connection->setHost(db.hostName());
         connection->setPort(db.port());
         connection->setConnectString(db.databaseName());
         connection->setPwdMethod(ui->cbPwdMethod->currentText());
         connection->setSslMode(ui->cbSslMode->currentText());
         connection->setDSNCanBeUsed(!db.databaseName().startsWith("Driver="));
     }
  }
  else if(ui->cbDbType->currentText() == "Sqlite")
  {
       QFileInfo info(ui->txtSqliteFileName->text());
       if(!info.isAbsolute())
       {
        info = QFileInfo("Resources/databases/" + ui->txtSqliteFileName->text());
        connection->setSqliteFileName(info.fileName());
       }
       else
       {
        connection->setSqliteFileName(info.absoluteFilePath());
       }
       if(!info.exists())
       {

          SQL::instance()->executeScript(":/sql/Sqlite3/sqlite3_createTables.sql", db);

          SQL::instance()->insertParameters(&parms, db);

          SQL::instance()->addCompany("New Company", -1, "1870/01/01", "2050-12-31");

          SQL::instance()->executeScript("/sql/Sqlite3/sqlite3_create_routeView.sql");

          SQL::instance()->updateTractionType(1, "Electric", "#FF0000", 0, db);

          SQL::instance()->updateTractionType(2, "Horse/Mule", "#61380b",0, db);

       }
  }
  else // MySql or MsSql
  {
   if(ui->cbConnect->currentText() == "ODBC")
   {
    connection->setDSN(ui->cbODBCDsn->currentData().toString());
    if(ui->txtHost->isEnabled())
     connection->setHost(ui->txtHost->text());
    if(ui->txtPort->isEnabled())
     connection->setPort(ui->txtPort->text().toInt());
    if(ui->txtUserId->isEnabled())
     connection->setUserId(ui->txtUserId->text());
    if(ui->txtPWD->isEnabled())
     connection->setPWD(ui->txtPWD->text());
   }
   else
   {
    connection->setHost(ui->txtHost->text());
    connection->setPort(ui->txtPort->text().toInt());
    connection->setUserId(ui->txtUserId->text());
    connection->setPWD(ui->txtPWD->text());
   }
   connection->setServerType(ui->cbDbType->currentText());
   connection->setDefaultSqlDatabase(ui->txtUseDb->text());
   connection->setDatabase(ui->txtDefaultDb->text());
  }

  if(ui->cbCities->currentText() == config->currCity->name()
     && connection->uniqueId() == config->currConnection->uniqueId())
    config->currConnection = connection;
  config->currentCityId = config->currCity->id();
  if(ui->cbConnections->currentIndex() < 1)
  {
    connection->setId(currCity->connections.count());
    //if(!currCity->connections.contains(connection))
    if(!currCity->connectionByUuid.contains(connection->uniqueId()))
    {
    //     currCity->connections.append(connection);
    //     currCity->connectionNames.append(connection->description());
        currCity->addConnection(connection);
        currCity->connectionByUuid.insert(connection->uniqueId(),connection);
        config->uuidConnectionMap.insert(connection->uniqueId(),connection);
    }
  }
  else
  {
   //if(!currCity->connections.contains(connection))
   if(!currCity->connectionByUuid.contains(connection->uniqueId()))
   {
//     currCity->connections.append(connection);
//     currCity->connectionNames.append(ui->cbConnections->currentText());
//     currCity->connectionMap.insert(connection->uniqueId().toString(), connection);
       currCity->addConnection(connection);
        currCity->connectionByUuid.insert(connection->uniqueId(),connection);
        config->uuidConnectionMap.insert(connection->uniqueId(),connection);
   }
  }

  if(config->currCity->id() == currCity->id())
   config->currCity->connections = currCity->connections;
#ifdef QTKEYCHAIN_VERSION_6
  QString pwd = connection->pwd();
  if(ui->chkSavePwd->isChecked() )
  {
      QString key = connection->createSecureVaultKey(&pwd);
      SecureVault* vault = new SecureVault(this);
      vault->savePassword(key,connection->pwd());
      vault->loadPassword(key,[=](const QString &password) {
          if(password.isEmpty())
              qDebug() << "no saved password for " <<key;
          else
          {
              //connection->setPWD("");
              qInfo() << "saved password for " <<key;

          }
      });
      qApp->processEvents();
      config->saveSettings();

  }
#endif
  ui->btnNew->setEnabled(true);

  this->accept();
  //this->close();
}

void EditConnectionsDlg::btnDeleteClicked()
{
    bool deleted = false;
    for(int j=0; j< config->cityList().count(); j++)
    {
        City * currCity = config->cityList().at(j);
        if(ui->cbCities->currentText() == currCity->name())
        {
            if(QMessageBox::warning(this, tr("Confirm delete"),
                                  tr("Are you sure that you want to delete city '%1'?")
                                  .arg(currCity->name()),
                                  QMessageBox::Yes |QMessageBox::No) == QMessageBox::No)
            return;

            for(int i =0; i< currCity->connections.count(); i++)
            {
            Connection* c = config->currCity->connections.at(i);
            if(c->servertype() == "Sqlite")
            {
                QFile f("Resources/databases/"+c->sqlite_fileName());
                if(f.exists())
                    f.remove();
            }
            config->uuidConnectionMap.remove(c->uniqueId());
        }
        //   if(config->currCity->id == currCity->id)
        //    config->currCity->connections = currCity->connections;
          if(currCity)
            config->removeCity(currCity->name());
          deleted = true;
          continue;
        }
    }
    config->saveSettings();
    refreshCities();
}

void EditConnectionsDlg::cbConnectionsTextEditFinished()
{
    QString newDescr = ui->cbConnections->lineEdit()->text();
    if(newDescr == connection->description())
        return;
    if(currCity->connectionByDescr.contains(newDescr))
    {
        QMessageBox::critical(this, tr("Error"),tr("connection description not unique!"));
        ui->cbConnections->setCurrentText(connection->description());
        return;
    }
    connection->setDescription(newDescr);
    connection->setDirty(true);
}

void EditConnectionsDlg::cbConnectionsTextChanged(QString text)
{
 bCbConnectionsTextChanged=true;
}

void EditConnectionsDlg::cbConnectionsLeave()
{
    ui->lblHelp->clear();
 if(bCbConnectionsTextChanged)
 {
#if 0
  int ix = ui->cbConnections->currentIndex();
  if(ix >= 0)
  {
   Connection* c = config->currCity->connections.at(ix);
   c->setDescription(ui->cbConnections->currentText());
   //config->currCity->connections.replace(ix-1, c);
//   switch(QMessageBox::question(this, tr("Add a new connection"), tr("Do you wish to add a new connection with this name\n"
//                                                              "or just change the connection name?\n"
//                                                              "Yes to add a new connection, \n"
//                                                              "No to change the connection name\n"
//                                                              "Ignore to change nothing!"),
//                         QMessageBox::Yes | QMessageBox::No | QMessageBox::Ignore))
//   {
//    case QMessageBox::Yes:
//       newConnection();
//       break;
//   case QMessageBox::No:
//       break;
//   case QMessageBox::Ignore:
//       ui->cbConnections->setCurrentText(connection->connectionName());
//       break;
//   }
   if(!config->currCity->connections.contains(c))
   {
//    config->currCity->connections.append(c);
//    config->currCity->connectionNames.append(c->description());
       config->currCity->addConnection(c);
   }
  }
#else
  // verify that this connectionName is not currently used elsewhere
  foreach(Connection* c, currCity->connections)
  {
   if(ui->cbConnections->currentText() == c->connectionName())
   {
    setHelp(tr("The connection name \"%1\" is already used for this city\n"
                            "Please enter another name that is unique").arg(ui->cbConnections->currentText()),"color:#ff8000");
    ui->cbConnections->lineEdit()->setText("");
    break;
   }
  }
  connection->setConnectionName(ui->cbConnections->currentText());
#endif
 }
 bCbConnectionsTextChanged=false;
}

void EditConnectionsDlg::newConnection(){
    setCursor(Qt::WaitCursor);
    setupComboBoxes("Sqlite");
    ui->lblHelp->setStyleSheet("color: #FF8000;");
    setHelp(tr("Select database type and driver"),"color:#ff8000");
    qApp->processEvents();
    ui->btnNew->setEnabled(false);
    cb_enable(ui->cbDbType,true);
    ui->btnSave->setEnabled(false);
    ui->cbDriverType->setCurrentIndex(0); //QSQLITE
    ui->txtSqliteFileName->setText("");
    ui->txtHost->setText("");
    ui->txtPort->setText("");
    ui->txtPWD->setText("");
    ui->txtUserId->setText("");
    ui->lblHelp->clear();
    ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    ui->cbDbType->setCurrentIndex(3); // Sqlite
    ui->cbCities->setEnabled(false);
    ui->cbCities->setEditable(true);
    // ui->cbCities->setCurrentText("");
    // ui->cbCities->lineEdit()->setPlaceholderText(tr("enter a city name. e.g. 'St Louis, MO'"));
    connection = new Connection();
    connection->cityName() = ui->cbCities->currentText();
    City* city = VPtr<City>::asPtr(ui->cbCities->currentData());
    // if(!populateDatabases() && ui->cbDbType->currentText() != "MimerSql")
    // {
    //     setCursor(Qt::ArrowCursor);
    //     return;
    // }
    connection->setConnectionName(city->getLabel());
    //ui->cbConnections->addItem("",VPtr<Connection>::asQVariant(connection));
    ui->cbConnections->setCurrentIndex(ui->cbConnections->findData(VPtr<Connection>::asQVariant(connection)));
    ui->cbConnections->setCurrentText("");
    ui->cbConnections->lineEdit()->setPlaceholderText(tr("enter unique connection description"));
    //ui->cbConnections->lineEdit()->setPlaceholderText(tr("enter connetion description"));
    //ui->cbDriverType->setCurrentIndex(-1);
    //ui->cbDbType->setCurrentIndex(-1);
    ui->cbConnect->setCurrentIndex(0); // Sqlite
    ui->btnSave->setEnabled(false);
    ui->cbDriverType->setFocus();
    setCursor(Qt::ArrowCursor);
}

bool EditConnectionsDlg::testConnection(bool bCreate)
{
    // Clean up older connection instance on the main thread safely
    //QSqlDatabase db = QSqlDatabase::database(_testCN, false);
#if 0
    if(db.isOpen()) db.close();

    ui->lblHelp->clear();
    // if(!openTestDb())
    // {
    //     ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    //     setHelp(db.lastError().text());
    //     return false;
    // }

    this->setCursor(QCursor(Qt::WaitCursor));
    qInfo() << "begin test";
    timer->start(1000);
    ui->lblHelp->setStyleSheet("QLabel {  color : #FF8000; }");
    setHelp(tr("Testing connection..."));
    qApp->processEvents();
    if(ui->cbDbType->currentText() == "Sqlite")
    {
        QString fn = ui->txtSqliteFileName->text();
        if(!fn.toLower().endsWith(".sqlite3"))
        fn.append(".sqlite3");
        QFileInfo file(fn);
        if(!file.isAbsolute())
//#ifndef Q_OS_MACOS
        file = QFileInfo("Resources/databases/"+fn);
// #else
//       file = QFileInfo(config->macOSPublic+"/databases/"+fn);
// #endif
        if( file.exists() && !file.isWritable())
        {
            MyMessageBox::warning(this, tr("Warning"), tr("The file pathname '%1' is invalid or not writable").arg(file.absoluteFilePath()));
            return false;
        }
        if(!file.exists() || db.tables().count() == 0)
        {
            if(!bCreate)
            {
                ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
                setHelp(tr("%1 tables are defined in %2").arg(db.tables().count()).arg(fn));
                this->setCursor(QCursor(Qt::ArrowCursor));
                return true;
            }
            int btn = QMessageBox::question(this, tr("Question"), tr("Sqlite db '%1' does not exist<br>Do you wish to create a new database?").arg(file.absoluteFilePath()),QMessageBox::Yes | QMessageBox::No);

            if(btn == QMessageBox::Yes)
            {
                if(db.open())
                {
                    createSqliteTables(db);
                    SQL::instance()->insertParameters(parms, db);
                }
            }
            else
            {
                this->setCursor(QCursor(Qt::ArrowCursor));
                ui->txtDefaultDb->clear();
                return false;
            }
        }
        QStringList tableList = db.tables();
        ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
        setHelp(tr("Connection succeeded! Sqlite database <B><I>%1</I></B> has <B><I>%2</I></B> tables!<br> <I>%3</I>")
                               .arg(ui->txtSqliteFileName->text()).arg(tableList.count()).arg(tableList.join(", ")));
        return true;
    } // end Sqlite
    else
    { // not Sqlite
        QString defaultDb = getDatabase();
        ui->txtDefaultDb->setText(connection->defaultSqlDatabase());
        if(!ui->txtUseDb->text().isEmpty())
        {
         setDatabase(ui->txtUseDb->text());
        }
        if(ui->cbConnect->currentText() != "Sqlite") // .i.e. Direct or ODBC
        {
            if(!db.open())
            {
                ui->lblHelp->setStyleSheet("color: red");
                setHelp(db.lastError().text());
                displayDbInfo(db);
                return false;
            }
            QVariantList vl;
            QString script;
            //if(!SQL::instance()->executeCommand("select distance(1,1,3, 4)",db,&vl))
            if(!SQL::instance()->isFunctionInstalled("distance",ui->cbDbType->currentText(),ui->txtUseDb->text(),db))
            {
                if(ui->cbDbType->currentText() == "MySql")
                    script = ":/sql/MySql/CreateMySqlFunction.sql";
                else if(ui->cbDbType->currentText() == "MsSql")
                    script = ":/sql/MsSql/CreateMsSqlFunction.sql";
                else if(ui->cbDbType->currentText() == "PostgreSQL")
                {
                    script = ":/sql/PostgreSQL/createPostgreSQLFunction.sql";
                }
                else if(ui->cbDbType->currentText() == "MimerSql")
                {
                    if(!config->bDisplayMimerDistance)
                    {
                        QCheckBox* cb = new QCheckBox(tr("Don't show this again"));
                            cb->setChecked(config->bDisplayMimerDistance);
                        QMessageBox* box = new QMessageBox(QMessageBox::Warning, tr("Warning"), tr("MimerSql has a distance function:\n"
                                                                        " SELECT ST_Distance_Sphere(point, point)\n"
                                                                        "Use it in queries instead of distance()"),
                                                           QMessageBox::Ok);
                        QLayout* layout = box->layout();
                        if(qobject_cast<QGridLayout*>(layout))
                        {
                            ((QGridLayout*)layout)->addWidget(cb,1,2);

                            if(box->exec() == QMessageBox::Ok)
                            {
                                config->bDisplayMimerDistance = cb->isChecked();
                            }
                        }
                    }
                    script = "";
                }
                else throw IllegalArgumentException("invalid db type");

                if(!script.isEmpty())             {
                    QFile this_file(script);
                    if (!this_file.open(QIODevice::ReadOnly | QIODevice::Text))
                    {
                        QMessageBox::critical(this,tr("Error"), "Could not load sql query text file: " + script);
                        return false;
                    }
                    QTextStream* in = new QTextStream(&this_file);
                    // if(ui->cbDbType->currentText() == "PostgreSQL")
                    // {
                    //     Psql::runPsql(ui->txtHost->text(), ui->txtUserId->text(),ui->txtPWD->text(),ui->txtUseDb->text(),":/sql/PostgreSQL/CreatePostgreSQLFunction.sql");

                    // }
                    // else
                    if(!SQL::instance()->processStream(in, db))
                    {
                        if(SQL::instance()->getQuery())
                        {
                            QSqlError error = SQL::instance()->getQuery()->lastError();
                            qCritical() << "processStream failed: " << script << " " << error.text();
                            qDebug() << SQL::instance()->getQuery()->lastQuery();
                        }
                        ui->lblHelp->setStyleSheet("QLabel {  color : #FF8000; }");
                        setHelp(tr("required user function, distance() not present"));
                        //return false;
                        //Psql::runPsql(ui->txtHost->text(), ui->txtUserId->text(),ui->txtPWD->text(),ui->txtUseDb->text(),":/sql/PostgreSQL/CreatePostgreSQLFunction.sql");
                    }
                    else
                    {
                        qInfo() << script << " installed";
                    }
                }
            }
            else
                qInfo() << "distance function is installed";
            if(!script.isEmpty())
            {
                double val;
                if(vl.count() == 1 )
                {
                    val = vl.at(0).toDouble();
                    if(val < 314.40295 || val > 314.402951 )
                    {
                        ui->lblHelp->setStyleSheet("QLabel {  color : #FF8000; }");
                        setHelp(tr("required user function, distance() returns incorrect value: %1").arg(val));
                        return false;
                    }
                }
            }
        }
    }
#endif
    if(!db.isOpen())
    {
        // ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
        setHelp( db.lastError().text(),"color:red");
        timer->stop();
        displayDbInfo(db);
        this->setCursor(QCursor(Qt::ArrowCursor));
        return false;
    }

    QString currDb = getDatabase(); //DSN or connect string
#if 0
#ifdef Q_OS_MACOS
 // iODBC not setting default db
 if(currDb.isEmpty())
 {
     QString defaultDb;
     defaultDb= getODBCDSNValue(QDir::home().absolutePath() + QDir::separator()+ ".odbc.ini",
                                 ui->cbODBCDsn->currentData().toString(), "database");
     if(defaultDb.isEmpty())
        defaultDb= getODBCDSNValue( "/Library/ODBC/odbc.ini",ui->cbODBCDsn->currentText(), "database");
     if(!defaultDb.isEmpty())
     {
         if(SQL::instance()->useDatabase(defaultDb, ui->cbDbType->currentText(),db))
         {
             currDb = getDatabase();
             ui->txtUseDatabase->setText(currDb);
             ui->txtDefaultDb->setText(defaultDb);
         }
         else
             qDebug() << QString("useDatabase(%1)").arg(defaultDb) << " failed";
     }
 }
#endif
#endif
    bool bOpen = db.open(/*ui->txtUserId->text(), ui->txtPWD->text()*/);
    if(!ui->txtUseDb->text().isEmpty())
    {
        QString currDatabase = ui->txtUseDb->text();
        setDatabase(currDatabase);
        connection->setDatabase(currDatabase);
    }
    QStringList tableList = db.tables();
    if(tableList.contains("Parameters"))
        SQL::instance()->getParameters(&parms, connection->servertype(), db);
    if(!currDb.isEmpty() && !tableList.contains("Parameters", Qt::CaseInsensitive))
    {
        //createSqliteTables(db);
        ExportSql* expSql = ExportSql::instance();
        if(ui->cbDbType->currentText() == "Sqlite")
            expSql->createParametersTable(db, ui->cbDbType->currentText());
        else
        {
            //ui->tbReload->click();
            QMessageBox::warning(nullptr, tr("Setup database"),
                                   tr("No tables exist in this database. \n"
                                   "The database administrator must create the tables and users.\n"
                                   "Or you can export to this database."));
            //ui->lblHelp->setStyleSheet("color: magenta");
            setHelp("Connection OK but no tables exist!","color:magenta");
            return true;
        }
    }

    QString odbcDsn = db.databaseName();

    //if(ui->cbDbType->currentText() =="MsSql" || ui->cbDbType->currentText() =="MySql")
    if(ui->cbConnect->currentText() == "ODBC")
    {
     if(!currDb.isEmpty())
     {
         QString currDb = connection->database();
         QString dsnName = connection->dsn();
         QString connector = ui->cbODBCDsn->currentData().toString();
         DSN* dsn = odbcUtil->getDsn(connector);
         QString user = (!db.userName().isEmpty() ? db.userName() : dsn->userId);
         QString server = (!db.hostName().isEmpty() ? db.hostName() : dsn->server);

         //ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
         setHelp(tr("Connection succeeded! Database <B><I>%1</I></B> on <B><I>%4</I></B>."
                                 " user: <B><I>%5</I></B> has <B><I>%2</I></B> tables!<br> <I>%3</I>")
                                  .arg(currDb).arg(tableList.count()).arg(tableList.join(", "),server,user),"color:green");
         ui->txtDefaultDb->setText(currDb);
         //parms = SQL::instance()->getParameters(db);
         currCity->setCenter(LatLng(parms.lat, parms.lon));
         ui->txtDefaultDb->setText(currDb);
     }
     else
     {
         if(ui->cbDbType->currentText() != "MimerSql")
         {
             if(!ui->txtUseDb->text().isEmpty())
             {
                 if(!SQL::instance()->useDatabase(ui->txtUseDb->text(),ui->cbDbType->currentText(), db))
                 {
                     //ui->lblHelp->setStyleSheet("color:red");
                     setHelp(tr("unable to set used database %1").arg(currDb),"color:red");
                     return false;
                 }
             }
             else
             {
                 //ui->lblHelp->setStyleSheet("color:red");
                 setHelp(tr("A database must be specified"),"color:red");
                 populateDatabases();
                 return false;
             }
         }
         //ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
         setHelp(tr("Connection succeeded. No default database. <B><I>%1</I></B> has <B><I>%2</I></B>"
                                 " tables!<br> <I>%3</I>").arg(currDb).arg(tableList.count()).arg(tableList.join(", ")),"color:green");
         if(tableList.contains("Parameters",Qt::CaseInsensitive)){
             SQL::instance()->getParameters(&parms, connection->servertype(), db);
             currCity->setCenter(LatLng(parms.lat, parms.lon));
             if(parms.city == ui->cbCities->currentText())
              currCity->setCenter(LatLng(parms.lat, parms.lon));
             else
                 QMessageBox::warning(this, tr("City Name"), tr("The city name entered, '%1'; is not"
                                                                " the same as in the database:'%2'\n"
                                                                "The name in the database will be used.")
                                      .arg(ui->cbCities->currentText(),parms.city));
             currCity->setNameOverride(parms.city);
             ui->cbCities->setCurrentText(parms.city);
         }
     }
     if(ui->cbDbType->currentText()!="MimerSql")
     {
        populateDatabases();
     }
     if(!ui->cbConnections->currentText().isEmpty() && !ui->cbCities->currentText().isEmpty())
     {
         // Connection* c = VPtr<Connection>::asPtr(ui->cbConnections->currentData());
         DSN* dsn = odbcUtil->getDsn( ui->cbODBCDsn->currentData().toString());

         QString cn = ui->cbCities->currentText() + " " + ui->cbDbType->currentText()
                                           + " " + ui->cbConnect->currentText() + " " + ui->txtHost->text();
         if(!dsn->userId.isEmpty())
             cn.append(" user "+ dsn->userId );
         ui->cbConnections->setCurrentText(cn);
     }
    }
    else // direct
    {
        //ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
        setHelp(tr("Connection succeeded! Database <B><I>%1</I></B> on <B><I>%4</I></B>, user"
                                " <B><I>%5</I></B> Has <B><I>%2</I></B> tables!<br> <I>%3</I>")
                                 .arg(currDb).arg(tableList.count()).arg(tableList.join(", "), connection->host(), db.userName()),"color:green");
    }
    timer->stop();
    this->setCursor(QCursor(Qt::ArrowCursor));

    db.close();
    ui->btnSave->setEnabled(true);

    _testConnection->setVerified(true);
    _testConnection->setValid(true);
    return true;
}

bool EditConnectionsDlg::openTestDb()
{
    db = QSqlDatabase::database(_testCN);

    setCursor(Qt::WaitCursor);
    QStringList connections = QSqlDatabase::connectionNames();
    if(connections.contains(_testCN))
    {
        if (QSqlDatabase::contains(_testCN)) {
        {
            QSqlDatabase oldDb = QSqlDatabase::database(_testCN);
            if (oldDb.isOpen()) oldDb.close();
        }
        // FIX WARNING: Clear the outer 'db' reference before removing from registry
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(_testCN);
        }
        connections = QSqlDatabase::connectionNames();
    }
    foreach (QString cn, connections) {
        QSqlDatabase oldDb = QSqlDatabase::database(cn, false);
        qDebug() << "active connection: " << (db.isOpen()?"open ":"not open ") << cn << oldDb.driverName() << " " << db.databaseName();
    }
    QString connstring;
    if(!_testConnection)
     _testConnection = new Connection();
    setCursor(Qt::WaitCursor);
    _testConnection->setConnectionType(ui->cbConnect->currentText());
    _testConnection->setDriver(ui->cbDriverType->currentText());
    _testConnection->setServerType(ui->cbDbType->currentText());
    _testConnection->setConnectionName(_testCN);
    if(ui->cbConnect->currentText()=="ODBC")
    {
        _testConnection->setDSN(ui->cbODBCDsn->currentData().toString());
        _testConnection->setDsnData(ODBCUtil::instance()->getDsn(ui->cbODBCDsn->currentData().toString()));
    }
    if(!ui->txtHost->text().isEmpty())
        _testConnection->setHost(ui->txtHost->text());
#if 0
    qDebug() << "begin test connection block";

    QString uniqueTestName = QString("%1_temp_test").arg(_testConnection->connectionName());

    if (QSqlDatabase::contains(uniqueTestName)) {
        {
            QSqlDatabase oldDb = QSqlDatabase::database(uniqueTestName, false);
            if (oldDb.isOpen()) oldDb.close();
        }
        QSqlDatabase::removeDatabase(uniqueTestName);
    }

    QSqlDatabase db = QSqlDatabase::addDatabase("QODBC", uniqueTestName);

    db.setHostName("");
    db.setPort(-1);
    db.setUserName("");
    db.setPassword("");
    db.setConnectOptions("");

    // DSN-less connection string pointing directly to the verified physical library
    QString connectionString = "DRIVER=/opt/mimersql1109-11.0.9G/lib/libmimodbc.so;"
                               "Database=indianapolis_db;"
                               "Uid=mapperuser;"
                               "Pwd=iic723@knobacres;";

    db.setDatabaseName(connectionString);

    if (!db.open()) {
        qDebug() << "Connection failed:" << db.lastError().text();
        displayDbInfo(db);
    }
    else {
        qDebug() << "SUCCESS: Application connected bypassing system ini mappings!";
        db.close();
    }

    QSqlDatabase::removeDatabase(uniqueTestName);
    qDebug() << "end test connection block";
#else
    if (QSqlDatabase::contains(_testConnection->connectionName())) {
        {
            QSqlDatabase oldDb = QSqlDatabase::database(_testConnection->connectionName(), false);
            if (oldDb.isOpen()) oldDb.close();
        }
        QSqlDatabase::removeDatabase(_testConnection->connectionName());
    }
#endif
    db = QSqlDatabase::addDatabase(_testConnection->driver(), _testConnection->connectionName());

    connections = QSqlDatabase::connectionNames();
    qDebug() << "Total tracked Qt connections:" << connections.count();
    // QSqlError error = db.lastError();
    // if(error.type() != QSqlError::NoError)
    // {
    //     ui->lblHelp->setStyleSheet("color: red");
    //     setHelp(error.text());
    // }
    if(_testConnection->servertype() == "Sqlite"  )
    {
        if(ui->txtSqliteFileName->text().isEmpty())
        {
            //ui->lblHelp->setStyleSheet("color: red");
            setHelp(tr("An sqlite database filename is required! "),"color:red");
            return false;
        }
        QFileInfo info(ui->txtSqliteFileName->text());
        if(info.isAbsolute())
            db.setDatabaseName( ui->txtSqliteFileName->text());
        else
            db.setDatabaseName("Resources/databases/" + ui->txtSqliteFileName->text());
        _testConnection->setSqliteFileName(db.databaseName());
    }
    else if(_testConnection->connectionType() == "ODBC")
    {
        QString connector = ui->cbODBCDsn->currentData().toString();
        DSN* dsn = odbcUtil->getDsn(connector);
        if(!dsn)
            return false;
        if(_testConnection->servertype() == "PostgreSQL" && _testConnection->driver() == "QODBC")
        {
            if(dsn->database  != ui->txtUseDb->text())
                bDSNCanBeUsed = false;  //use connect string
            // Because PostgreSQL does not have a use [database] command, we will instead use a connection string.
            // in other cases, a connection string might be necessary if there are connection options.
            QString userId = dsn->userId;
            if(!ui->txtUserId->text().isEmpty())
                userId = ui->txtUserId->text();
            QString password = dsn->password();
            if(!ui->txtPWD->text().isEmpty())
                password = ui->txtPWD->text();
            _connstring = odbcUtil->connectString2("{" + dsn->driverName() + "}",dsn->server, dsn->port,
                                                     userId, password, ui->txtUseDb->text() );
            _connstring.append(QString("sslmode=%1;").arg(ui->cbSslMode->currentText()));
        // }

        // if(_testConnection->servertype() == "PostgreSQL" && ui->cbConnect->currentText() == "ODBC")
        // {
            db.setDatabaseName(bDSNCanBeUsed?connector:_connstring);
            _testConnection->setDSN(_connstring);
             _testConnection->setConnectString(db.databaseName());
            goto open1;
        }
        else if(_testConnection->servertype() == "MimerSql" && ui->cbConnect->currentText() == "ODBC"){
            QString host = dsn->server;
            if(!ui->txtHost->text().isEmpty())
                host = ui->txtHost->text();
            Connection::connectToCityMimer(dsn->database,  host, _testConnection->connectionName());
            _testConnection->setDSN(_connstring);
            db = QSqlDatabase::database(_testConnection->connectionName());
            _testConnection->setConnectString(db.databaseName());
            return true;
        }
        else // MsSql & MySql
        {
            db.setDatabaseName(connector);
           _testConnection->setDSN(connector);
            if(!ui->txtHost->text().isEmpty())
            {
                // NOTE MySql allows server to be overridden!
               if(ui->cbDbType->currentText() == "MsSql" && ui->txtHost->text() != dsn->server)
               {
                    ui->txtHost->setText(dsn->server);
                    ui->lblHelp->setStyleSheet("color:#ff8000");
                    setHelp(tr("DSN server cannot be overridden!"),"color:#ff8000");
                    return false;
               }
                db.setHostName(ui->txtHost->text());
            }

            if(ui->cbDbType->currentText() == "MySql" || ui->cbDbType->currentText() == "MsSql"
                || ui->cbDbType->currentText() == "PostgreSQL")
            {
                if(_dsn->userId.isEmpty())
                {
                    // userid, server, etc are not defined in the DSN override here
                    if(db.userName().isEmpty())
                    {
                        ui->txtUserId->setEnabled(true);
                        db.setUserName(ui->txtUserId->text());
                    }
                    if(db.password().isEmpty())
                    {
                        ui->txtPWD->setEnabled(true);
                        db.setPassword(ui->txtPWD->text());
                    }
                }
                if(_dsn->server.isEmpty())
                {
                    if(db.hostName().isEmpty())
                    {
                        ui->txtHost->setEnabled(true);
                        db.setHostName(ui->txtHost->text());

                        qDebug() << db.hostName();
                    }
                    if(db.port()< 1)
                    {
                        ui->txtPort->setEnabled(true);
                        if(!ui->txtPort->text().isEmpty())
                         db.setPort(ui->txtPort->text().toInt());
                    }
                }
            }
            else
            {
                db.setUserName(ui->txtUserId->text());
                db.setPassword(ui->txtPWD->text());
            }
        }
    }
    else if(_testConnection->connectionType() == "Direct")
    {
        if (_testConnection->servertype() == "MimerSql") {
            // Build a direct DSN-less path that works on both Windows and Linux without system .ini files
            QString mimerStr = QString("Driver={MIMER};Protocol=tcp;Node=%1;Service=%2;Database=%3;")
                                   .arg(ui->txtHost->text())
                                   .arg(ui->txtPort->text().isEmpty() ? "1360" : ui->txtPort->text())
                                   .arg(ui->txtUseDb->text().toLower());
            db.setDatabaseName(mimerStr);
        } else {
            // MySql or PostgreSQL
            db.setDatabaseName(ui->txtUseDb->text());
            db.setHostName(ui->txtHost->text());
            int port = ui->txtPort->text().toInt();
            if(port > 0)
            db.setPort(port);
            db.setUserName(ui->txtUserId->text());
            db.setPassword(ui->txtPWD->text());
        }
    }
    else
    {
        QString msg = tr("invalid configuration db type: %1, driver: %2, connType: %3")
                       .arg(ui->cbDbType->currentText(), ui->cbDriverType->currentText(), ui->cbConnect->currentText());
    //throw IllegalArgumentException(msg);
        ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
        setHelp(msg,"color:red");
        setCursor(Qt::ArrowCursor);
        return false;
    }
    ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    ui->lblHelp->clear();
    _testConnection->setUserId(db.userName());
    _testConnection->setPWD(db.password());
    _testConnection->setHost(db.hostName());
    _testConnection->setPort(db.port());
    _testConnection->setConnectionName(_testCN);
    _testConnection->setTables(db.tables());
    _testConnection->setDSN(db.connectionName());
    _testConnection->setDriver(db.driverName());
    _testConnection->setDatabase(db.databaseName());
open1:
 bool bOpen= false;
    if(db.databaseName() == _connstring || (ui->txtUserId->text().isEmpty() && ui->txtPWD->text().isEmpty()))
        bOpen = db.open();
    else
        bOpen= db.open(ui->txtUserId->text(), ui->txtPWD->text());
    displayDbInfo(db);
    if(bOpen)
    {
        if(_testConnection->servertype() == "MsSql" || _testConnection->servertype() == "MySql")
        {
            QString defaultDatabase = getDatabase();
            ui->txtDefaultDb->setText(defaultDatabase);
                populateDatabases();
            // if(!availableDatabases.contains( ui->txtUseDb->text()))
            //     ui->txtUseDatabase->setText(defaultDatabase);
        }
        //displayDbInfo(db);

        setCursor(Qt::ArrowCursor);
        return true;
    }
    ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    QString errorCode = db.lastError().nativeErrorCode();
    if((_testConnection->servertype() == "MsSql" &&  errorCode == "28000") // Login failed for user '??'
        || (_testConnection->servertype() == "PostgreSQL" &&  errorCode == "08001") // password authentication failed for user '??'
        )
    {
        ui->lblHelp->setStyleSheet("color:#ff8000");
        setHelp(tr("check user credentials"),"color:#ff8000");
        return false;
    }

    setHelp(tr("error: %1 %2").arg(db.driverName()).arg(db.lastError().text()),"color:red");
    displayDbInfo(db);
    setCursor(Qt::ArrowCursor);
    return false;
}

bool EditConnectionsDlg::populateDatabases()
{
    QSqlDatabase db = QSqlDatabase::database(_testCN);
    QString currDatabase = ui->txtUseDb->text();
    QSqlQuery query = QSqlQuery(db);

    if(!db.open())
    {
        QSqlError err = db.lastError();
        displayDbInfo(db);
        //throw SQLException(tr("database not open ") +txt );
        return false;
    }

    qInfo() << "database is open. CN:" << db.connectionName() << " driver:" << db.driverName() << " DSN:"
            << db.databaseName() << " userId: " << db.userName() << " " << db.tables().count()<< " tables";

    if(ui->cbDbType->currentText() == "MySql")
        availableDatabases = SQL::instance()->showMySqlDatabases(db);
    else if(ui->cbDbType->currentText() == "MsSql")
        availableDatabases = SQL::instance()->showMsSqlDatabases(db);
    else if(ui->cbDbType->currentText() == "PostgreSQL")
        availableDatabases = SQL::instance()->showPostgreSQLDatabases(db);
    else
        return false; // Sqlite
    ui->txtUseDb->clear();
    ui->txtUseDb->setCompleter(new QCompleter(availableDatabases));
    ui->txtUseDb->setText(currDatabase);
    if(ui->txtUseDb->text().isEmpty() && availableDatabases.count()==1)
        ui->txtUseDb->setText(availableDatabases.at(0));
    if(!currDatabase.isEmpty() && !availableDatabases.contains(currDatabase),Qt::CaseInsensitive)
    {
        int rslt = QMessageBox::question(nullptr, tr("Create database?"),
                                         tr("The database %1 does not exist on the server.<br>"
                                            "Do you wish to create it?").arg(currDatabase));
        if(rslt == QMessageBox::Yes)
        {
          // if(SQL::instance()->useDatabase("master",ui->cbDbType->currentText(), db))
          // {
            if(SQL::instance()->createSqlDatabase(currDatabase, db, "ui->cbDbType->currentText()"))
            {
                if(ui->cbDbType->currentText() == "MySql")
                    SQL::instance()->executeScript(":/sql/MySql/CreateMySqlFunction.sql");
                else if(ui->cbDbType->currentText() == "MsSql")
                    SQL::instance()->executeScript(":/sql/MsSql/CreateMsSqlFunction.sql");
                else if(ui->cbDbType->currentText() == "PostgreSQL")
                {
                    //SQL::instance()->executeScript(":/sql/PostgreSQL/CreatePostgreSQLFunction.sql");
                    Psql::runPsql(ui->txtHost->text(), ui->txtUserId->text(),ui->txtPWD->text(),ui->txtUseDb->text(),":/sql/PostgreSQL/CreatePostgreSQLFunction.sql");
                }
                else throw IllegalArgumentException("invalid db type");
            }

        }
        if(rslt == QMessageBox::No)
        {
            ui->txtUseDb->clear();
            return false;
        }
    }
    else
    {
        // database exists
        qDebug() << "database " << currDatabase << " exists " << db.tables().count() << " tables";
    }
    return false;
}

QString EditConnectionsDlg::getDatabase()
{
    QSqlDatabase db = QSqlDatabase::database(_testCN);
    if(!db.isOpen())
        return QString();
    qInfo() << "database is open. CN:" << db.connectionName() << " driver:" << db.driverName() << " DSN:"
            << db.databaseName() << " userId: " << db.userName();

    QSqlQuery query = QSqlQuery(db);
    QString dbName ="";
    QString commandText;
    if(ui->cbDbType->currentText() == "MsSql")
        commandText = "SELECT DB_NAME() ";
    else if(ui->cbDbType->currentText() == "MySql")
        commandText = "SELECT DATABASE()";
    else if(ui->cbDbType->currentText() == "PostgreSQL")
        commandText = "SELECT current_database()";
    else
        return dbName;
    if(!query.exec(commandText))
    {
        SQLERROR(std::move(query));
        return dbName;
    }
    else
    {
        while(query.next())
        {
            if(!query.value(0).isNull())
                dbName = query.value(0).toString();
        }
        ui->txtDefaultDb->setText(dbName);
    }
    return dbName;
}

bool EditConnectionsDlg::setDatabase(QString useDatabase)
{
    QSqlDatabase db = QSqlDatabase::database(_testCN);
    QString currentDb = getDatabase();
    if(currentDb == useDatabase)
        return true;
    if(ui->cbDbType->currentText() == "PostgreSQL")
        return false;
    if(ui->cbDbType->currentText() == "MimerSql")
        return false;
    QSqlQuery query = QSqlQuery(db);
    if(!db.open())
        throw SQLException(tr("db not open!"));
    QString commandText;
    //if(ui->cbDbType->currentText() == "MsSql")
     commandText = "use " + useDatabase;
    if(!query.exec(commandText))
    {
         QString errCommand = query.lastQuery() + " line:" + QString("%1").arg(__LINE__) +"\n";
         qDebug() << errCommand;
         QSqlError error = query.lastError();
        SQLERROR(std::move(query));
        return false;
    }
    return true;

}

void EditConnectionsDlg::quickProcess()
{
 qApp->processEvents();
}

void EditConnectionsDlg::txtHostLeave()
{
    _testConnection = nullptr;

    ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    ui->lblHelp->clear();
    qint16 port =0;
    if(ui->cbDbType->currentText() == "MySql")
        ui->txtPort->setText("3306");
    else if(ui->cbDbType->currentText() == "PostgreSQL")
        ui->txtPort->setText("5432");
    else if(ui->cbDbType->currentText() == "MsSql")
        ui->txtPort->setText("1443");

    if(ui->txtPort->text().toInt()> 0)
        port = ui->txtPort->text().toInt();
    if(!ui->txtHost->text().isEmpty()){
        checkHost(ui->txtHost->text());
        if(bDSNCanBeUsed)
        {
            bDSNCanBeUsed = false;
            QString host = ui->txtHost->text();

            if(ui->cbDbType->currentText() == "MsSql" && ui->txtHost->text().contains("\\ "))
            {
                int ix = host.indexOf("\\");
                host = host.mid(0, ix);
            }
            socket.connectToHost(host, port, QIODevice::ReadWrite);
            if(!socket.waitForReadyRead(1000))
            {
                //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
                setHelp(socket.errorString(),"color:red");
                ui->txtHost->setFocus();
            }
            socket.close();
        }
    }
    createDescription();
}

void EditConnectionsDlg::checkHost(QString txtHost)
{
    if(txtHost.isEmpty())
        return;
    bCheckingHost = true;
    setCursor(Qt::WaitCursor);
    QString host = ui->txtHost->text();
    if(txtHost.contains('\\'))
        host = txtHost.mid(0,txtHost.indexOf('\\'));
    if(txtHost.contains('/'))
        host = txtHost.mid(0,txtHost.indexOf('/'));

    QHostInfo::lookupHost(host,this, &EditConnectionsDlg::printResults);
}

void  EditConnectionsDlg::printResults(const QHostInfo& info)
{
    bCheckingHost = false;
    setCursor(Qt::ArrowCursor);
    ui->txtHost->setStyleSheet("color: black");

    QString hostname = info.hostName();
    QList<QHostAddress> addresses = info.addresses();
    if(info.error())
    {
        //QMessageBox::critical(this, tr("Error"), tr("Error looking up host: %1").arg(info.errorString()));
        setHelp(tr("Error looking up host: %1").arg(info.errorString()),"color:red");
        ui->lblHelp->setStyleSheet("color: red");
        bDSNCanBeUsed = false;
        ui->txtHost->setStyleSheet("color: red");
        ui->cbConnections->setCurrentText("");
        return;
    }
    QString hostTxt = ui->txtHost->text();
    if(ODBCUtil::isIp(hostTxt ) && !(ui->txtHost->text() == "127.0.0.1" || ui->txtHost->text() == "::1"))
    {
        // setCursor(Qt::WaitCursor);
        // QHostInfo info = QHostInfo::fromName(hostTxt);
        // setCursor(Qt::ArrowCursor);
        if(hostTxt != info.hostName())
        {
            if(QMessageBox::warning(this, tr("Warning"), tr("Using IP address %1 instead of %2").arg(ui->txtHost->text(),info.hostName()), QMessageBox::Yes|QMessageBox::No)== QMessageBox::Yes)
            {
                ui->txtHost->setText(info.hostName());
                ui->txtHost->setStyleSheet("color: black;");
                connection->setHost(info.hostName());
                ui->cbConnections->setCurrentText("");
            }
            else
                ui->txtHost->setStyleSheet("color: #FF8000;");
        }
        else
        {
            //ui->txtHost->setStyleSheet("color: red;");
            //QMessageBox::critical(this, tr("Error"), tr("Using invalid IP address %1. Enter a valid hostname or IP.").arg(ui->txtHost->text()));
            setHelp(tr("Using invalid IP address %1. Enter a valid hostname or IP.").arg(ui->txtHost->text()),"color:red");
            ui->lblHelp->setStyleSheet("color: red");
            bDSNCanBeUsed = false;
            ui->btnSave->setEnabled(false);
            ui->cbConnections->setCurrentText("");

            return;
        }
    }
    ui->btnSave->setEnabled(true);

    return;
}

void EditConnectionsDlg::txtPortLeave()
{
    _testConnection = nullptr;

    ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
 ui->lblHelp->clear();
 qint16 port =0;
 if(ui->cbDbType->currentText() == "MySql")
     ui->txtPort->setText("3306");
 else if(ui->cbDbType->currentText() == "PostgreSQL")
     ui->txtPort->setText("5432");
 else if(ui->cbDbType->currentText() == "MsSql")
     ui->txtPort->setText("1443");
 if(ui->txtPort->text().toInt()> 0)
  port = ui->txtPort->text().toInt();
 socket.connectToHost(ui->txtHost->text(), port, QIODevice::ReadWrite);
 if(!socket.waitForReadyRead(1000))
 {
     //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    setHelp(socket.errorString(),"color:red");
    ui->txtHost->setFocus();
 }
 socket.close();
}

void EditConnectionsDlg::txtUserIdLeave()
{
    _testConnection = nullptr;

    if(!ui->txtUserId->text().isEmpty())
        bDSNCanBeUsed=false;
    if(ui->txtPWD->text().isEmpty())
        return;
    if(!openTestDb())
        return;
    if(availableDatabases.empty())
        populateDatabases();
    createDescription();
}

void EditConnectionsDlg::txtPwdLeave()
{
    if(ui->txtPWD->text().isEmpty())
        return;
    if(_dsn==nullptr)
        return;
    if(connection->connectionType() != "ODBC")
        return;
    logonInBackground(ui->txtUseDb->text().isEmpty() ? _dsn->database : ui->txtUseDb->text(),
                      connection->driver(),
                      _dsn->name,
                      connection->servertype(),
                      "ODBC",
                      ui->txtHost->text().isEmpty() ? _dsn->server  :   ui->txtHost->text(),
                      ui->txtUserId->text().isEmpty() ? _dsn->userId : ui->txtUserId->text(),
                      ui->txtPWD->text().isEmpty() ? _dsn->password() : ui->txtPWD->text(),
                      true);

}

void EditConnectionsDlg::txtUseDb_changed()
{
    QSqlDatabase db = QSqlDatabase::database(_testCN);
    QString database = ui->txtUseDb->text();
    _testConnection = nullptr;

    if(ui->cbDbType->currentText() == "PostgreSQL" && ui->cbConnect->currentText() == "Direct")
    {
        db.close();
        db.setDatabaseName(database);
        ui->txtUseDb->setText(database);
        if(!db.open())
        {
            ui->lblHelp->setStyleSheet("QLabel {  color : #FF8000; }");
            setHelp(tr("not open!"),"color:red");
        }
        return;
    }
    if(ui->cbDbType->currentText() == "PostgreSQL" && ui->cbConnect->currentText() == "ODBC")
    {
        DSN* dsn = odbcUtil->getDsn(ui->cbODBCDsn->currentData().toString());
        if(dsn->database != ui->txtUseDb->text())
            bDSNCanBeUsed=false;
    }
    if(ui->cbDbType->currentText() == "MsSql" || ui->cbDbType->currentText() == "MySql")
    {
      if(db.open() && !database.isEmpty())
      {
         QSqlQuery query = QSqlQuery(db);
         QString commandText = "use " + database;
         if(!query.exec(commandText))
         {
          if(query.lastError().driverText().startsWith("Unknown database"))
          {
            int rslt = MyMessageBox::question(nullptr, tr("Create database?"), tr("The database %1 does not exist on the server."
                       "\nDo you wish to create it?").arg(database));
            if(rslt == QMessageBox::Yes)
                SQL::instance()->createSqlDatabase(database, db, ui->cbDbType->currentText());
          }
          else
          {
           int rslt = MyMessageBox::critical(nullptr, tr("Sql Error"), tr("An SqL error has occurred.\n"
                                           "Sql error:%1\nquery: \"%2\"").arg(query.lastError().text()).arg(query.lastQuery()),
                                           QMessageBox::Retry|QMessageBox::Ignore|QMessageBox::Abort);
            return;
          }
         }
      }
    }
}

void EditConnectionsDlg::txtDsnTextChanged(QString text)
{
    _testConnection = nullptr;

    QCompleter *completer = new QCompleter(databases, this);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    ui->txtSqliteFileName->setCompleter(completer);
}

void EditConnectionsDlg::on_tbBrowse_clicked()
{
//#ifndef Q_OS_MACOS
   basePath = MainWindow::pwd + QDir::separator() + "Resources" + QDir::separator() +"databases" + QDir::separator();
// #else
//    basePath = config->macOSPublic + QDir::separator() +"databases" + QDir::separator();

// #endif
// QFileInfo info(ui->txtSqliteFileName->text());
// if(info.exists())
//  basePath=info.canonicalPath();

 QString path = QFileDialog::getOpenFileName(this, "Select Sqlite database",basePath, "Sqlite3 databases (*.sqlite3);; All Files (*)");
 if(!path.isEmpty())
 {
  QFileInfo pInfo(path);
  if(pInfo.isAbsolute() && !path.startsWith( basePath))
  {
    ui->txtSqliteFileName->setText(path);
  }
  else
   ui->txtSqliteFileName->setText(pInfo.fileName());
 }
}

bool EditConnectionsDlg::createSqliteTables(QSqlDatabase db)
{
 if(!db.open())
  return false;
 QFile file(":/sql/sqlite3_create_tables.sql");
 if(!file.open(QIODevice::ReadOnly | QIODevice::Text))
 {
  qDebug()<<file.errorString() + " '" + file.fileName()+"'";
  //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
  setHelp(file.errorString() + " '" + file.fileName()+"'","color:red");
  //return;
 }
 //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
 setHelp(tr("Creating tables"),"color:red");
 QTextStream in(&file);
 QString sql;
 while(!in.atEnd())
 {
  sql = sql +  in.readLine();
  if(sql.contains(";"))
  {
   QSqlQuery query = QSqlQuery(db);
   if(!query.exec(sql))
   {
    QSqlError err = query.lastError();
    //ui->lblHelp->setStyleSheet("QLabel {  color : red; }");
    setHelp(err.text(),"color:red");
    return false;
   }
   sql="";
  }
 }
 return true;
}
void EditConnectionsDlg::ontxtSqliteFileName_editingFinished()
{
    QSqlDatabase db = QSqlDatabase::database(_testCN);

    QString dbName = ui->txtSqliteFileName->text();
    if(ui->cbDbType->currentText() == "Sqlite")
    {
     if(ui->txtSqliteFileName->text().isEmpty())
         return;
    QFileInfo info;
    if(!ui->txtSqliteFileName->text().toLower().endsWith("sqlite3"))
    ui->txtSqliteFileName->setText(ui->txtSqliteFileName->text().append(".sqlite3"));
    if(ui->txtSqliteFileName->text().startsWith("/"))
    info.setFile(ui->txtSqliteFileName->text());
    else
    //#ifndef Q_OS_MACOS
    info.setFile("Resources/databases/" + ui->txtSqliteFileName->text());
    // #else
    //    info.setFile(config->macOSPublic + "/databases/" + ui->txtSqliteFileName->text());

    // #endif

//  if(info.isAbsolute())
//   ui->txtSqliteFileName->setText(info.absoluteFilePath());
//  else
    ui->txtSqliteFileName->setText(info.fileName());
    if(!info.exists())
    {
      QMessageBox::warning(this, "New file", tr("The file entered does not exist. If you coninue "
                                                " a new, empty, database will be created. "
                                                "If this is not what you wish, enter the name of "
                                                "an existing sqlite3 file!"));
    }
 }
 else if (ui->cbDbType->currentText() == "Msql")
 {
  populateDatabases();
  getDatabase();
 }
 else if(ui->cbDbType->currentText() == "MySql")
 {
  if(ui->cbConnect->currentText()== "ODBC")
   //handleOverrides(ui->txtSqliteFileName->text());
  if(databases.contains(dbName))
  {
   if(!verifyDatabase(dbName))
   {
    QMessageBox::critical(this, tr("Invalid database"), tr("Not a Mapper database!"));
   }
  }
  else
  {
    if(db.isOpen())
    {
       int ret = QMessageBox::question(this, tr("Create new database?"), tr("The database '") +dbName + tr("' does not exist on the server.<br>Do you wish to create it?"));
       if(ret == QMessageBox::Yes)
       {
        if(SQL::instance()->useDatabase("master",ui->cbDbType->currentText(), db))
        {
         SQL::instance()->createSqlDatabase(dbName, db, ui->cbDbType->currentText());
        }
       }
    }
  }
 }
}

bool EditConnectionsDlg::verifyDatabase(QString name)
{
    QSqlDatabase db = QSqlDatabase::database(_testCN);

    QStringList list = db.tables();
    if(!list.isEmpty())
    {
        if(list.count()< 12 )
        {
            qDebug() << name << " has only " << list.count() << " of 12 tables";
            return false;
        }
        if(!(list.contains("Parameters") && list.contains("Segments") && list.contains("Companies")
           && list.contains("Routes") && list.contains("altRoute")))
        {
            qDebug() << name << " missing key tables";
            return false;

        }
        return true;
    }
    if(list.isEmpty())
    {
        SQL::instance()->executeScript(":/databases/mySql_createDatabase.sql",db);
        SQL::instance()->executeScript(":/databases/CreateMySqlFunction.sql", db);
    }
    return true;
}

void EditConnectionsDlg::refreshCities()
{
    int index=0, i=0;
    ui->cbCities->clear();
    foreach(City* c, config->cityList())
    {
     ui->cbCities->addItem(c->name(), VPtr<City>::asQVariant(c));
        if(c->id() == config->currCity->id())
      index = i;
     i++;
    }
    ui->cbCities->setCurrentIndex(index);
}

void EditConnectionsDlg::setComboBoxItemEnabled(QComboBox * comboBox, int index, bool enabled)
{
    if (index < 0)
        return;
    auto * model = qobject_cast<QStandardItemModel*>(comboBox->model());
    assert(model);
    if(!model) return;

    auto * item = model->item(index);
    assert(item);
    if(!item) return;
    item->setEnabled(enabled);
}

// Parameters for new database;
void EditConnectionsDlg::setParameter(Parameters p)
{
 parms = p;
}

#if 0
// handle parameters (host, user, port, etc specified in ODBC )
void EditConnectionsDlg::handleOverrides(QString dbName)
{
 ui->lblHelp->clear();
 QList<QPair<QString,QString>> list = odbcPairMap.value(dbName);
 if(list.isEmpty())
  return;
 for(QPair<QString,QString> pair : list)
 {
  QString first = pair.first;
  if(first.toLower() == "host" || first.toLower() == "server")
  {
   ui->txtHost->setText(pair.second);
   ui->txtHost->setEnabled(false);
  }
  else if(first.toLower() == "port")
  {
   ui->txtPort->setText(pair.second);
   ui->txtPort->setEnabled(false);
  }
  else if(first.toLower() == "user" || first.toLower() == "uid")
  {
   ui->txtUserId->setText(pair.second);
   ui->txtUserId->setEnabled(false);
  }
  else if(first.toLower() == "password" || first.toLower() == "pwd")
  {
   ui->txtPWD->setText(pair.second);
   ui->txtPWD->setEnabled(false);
  }
  else if(first.toLower() == "database")
  {
   ui->txtDefaultDb->setText(pair.second);
   ui->txtDefaultDb->setEnabled(false);
  }
 }
}
#endif

int EditConnectionsDlg::findId(Connection* c)
{
 for(Connection connection : currCity->connections)
 {
  if(c->uniqueId() == connection.uniqueId())
   return connection.id();
 }
 return -1;
}

void EditConnectionsDlg::displayDbInfo(QSqlDatabase db)
{
    qDebug() << "QSqlDatabase parameters:";
    qDebug() <<(tr(" connection name: %1 ").arg(db.connectionName()));
    qDebug() <<(tr(" driverName: %1 ").arg(db.driverName()));
    qDebug() <<(tr(" DSN: %1 ").arg(db.databaseName()));
    qDebug() <<(tr(" hostName: %1; port: %2 ").arg(db.hostName()).arg(db.port()));
    qDebug() <<(tr(" userName: %1; pwd: %2 ").arg(db.userName(),db.password()));
    qDebug() <<(tr(" isOpen: %1; isValid: %2 ").arg(db.isOpen()?"true":"false", db.isValid()?"true":"false"));
    if(db.isOpen())
        qDebug() <<  tr("  has %1 tables").arg(db.tables().count());
    qDebug() <<(tr(" last error: %1 ").arg(db.lastError().text()));
    qDebug() << "error code: " << db.lastError().nativeErrorCode();
}

// bool EditConnectionsDlg::setupPostgreSQLDatabases(QString host, QString user, QString password)
// {
//     QFileInfo info("Resources/sql/PostgreSQL/allen_PostgreSQL_create_distance_function.sql");
//     qDebug() << "execute psql script " << info.filePath();
//     QFile file(info.filePath());
//     if(!file.open(QIODevice::ReadOnly | QIODevice::Text))
//     {
//         qCritical()<<file.errorString() + " '" + file.fileName()+"'";
//         QMessageBox::critical(nullptr, tr("error"), tr("Error opening file %1 %2").arg(file.fileName(), file.errorString()));
//         //setHelp(file.errorString() + " '" + file.fileName()+"'");
//         return false;
//     }
//     QString scriptName = info.fileName();
//     QTextStream* in = new QTextStream(&file);
//     QString data = in->readAll();

//     QString program = "psql";
//     QStringList arguments;
//     arguments << "-h" << host << "-U" << user  << "-d" << "postgres" << "-c" << data;
//     QProcess *psqlProcess = new QProcess(this);

//     QObject::connect(psqlProcess, &QProcess::started,this, [=](){
//         qDebug() << "psql process started!";

//     });

//     QObject::connect(psqlProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
//                      [](int exitCode, QProcess::ExitStatus exitStatus) {
//                          qDebug() << "Process finished with exit code:" << exitCode
//                                   << "and exit status:" << exitStatus;
//     });

//     QObject::connect(psqlProcess, &QProcess::errorOccurred, [=](QProcess::ProcessError error) {
//         qDebug() << "Process error occurred:" << error;
//     });
//     QObject::connect(psqlProcess, &QProcess::readyReadStandardOutput, [=](){
//         qDebug() << "psql output:" << psqlProcess->readAllStandardOutput();
//     });

//     QObject::connect(psqlProcess, &QProcess::readyReadStandardError, [=](){
//         QString msg = psqlProcess->readAllStandardError();
//         qDebug() << "psql error:" << msg;
//         if(msg.startsWith("Password for user"))
//             psqlProcess->write(password.toLocal8Bit());
//     });

//     psqlProcess->start(program, arguments);


//     psqlProcess->waitForFinished(-1); // -1 means wait indefinitely
//     return true;
// }

QString EditConnectionsDlg::getConnectionParameter(QSqlDatabase db, QString key)
{
    QString dbOrDSN = db.databaseName();
    QString rslt;
    if(dbOrDSN.startsWith("Driver"))
    {
        // this is a connection string
        if(dbOrDSN.contains(key))
        {
            int ix = dbOrDSN.indexOf(key,Qt::CaseInsensitive);
            int ixeq = dbOrDSN.indexOf("=",ix);
            int ixend = dbOrDSN.indexOf(";",ix);
            rslt = dbOrDSN.mid(ixeq+1, ixend - ixeq - 1);
            return rslt;
        }
        return "";
    }
    else
    {
        // using a DSN
        DSN* dsn = odbcUtil->getDsn(dbOrDSN);
        if(dsn == nullptr)
            return"";
        if(key == "Server")
        {
            if(db.hostName().isEmpty())
                return dsn->server;
            else
                return db.hostName();
        }
        if(key == "User Id")
        {
            if(db.userName().isEmpty())
                return dsn->userId;
            else
                return db.userName();
        }
        if(key == "Database")
            return dsn->database;
    }
    return "";
}

void EditConnectionsDlg::displayODBCConnection(QSqlDatabase db)
{
    QString odbcDsn = db.databaseName();
    QStringList tableList = db.tables();
    if(!odbcDsn.isEmpty())
    {
        QString user = getConnectionParameter(db, "User Id");
        QString currDb = getConnectionParameter(db, "Database");
        QString dsnName = connection->dsn();
        QString connector = ui->cbODBCDsn->currentData().toString();
        DSN* dsn = odbcUtil->getDsn(connector);
        QString server = dsn->server;
        //ui->lblHelp->setStyleSheet("QLabel {  color : green; }");
        setHelp(tr("Connection succeeded! Database <i><B>%1</B></i> on <i><B>%4</B></i>, user: <i><B>%5</B></i> has <B><i>%2</B></i> tables!<br> <i>%3</i>")
                                 .arg(currDb).arg(tableList.count()).arg(tableList.join(", "),server,user),"color:green");
        ui->txtDefaultDb->setText(currDb);
        //parms = SQL::instance()->getParameters(db);
        currCity->setCenter(LatLng(parms.lat, parms.lon));
        ui->txtDefaultDb->setText(currDb);
    }
}

void EditConnectionsDlg::createDescription()
{
    ui->btnSave->setEnabled(false);
    QString name = ui->cbCities->currentText();
    QString descr;
    descr.append(name.mid(0, name.indexOf(',')));
    descr.append(" ");
    descr.append(ui->cbConnect->currentText());
    if(ui->cbConnect->currentText()=="Sqlite")
    {
        descr.append(" ");
        descr.append("connection");
        ui->cbConnections->setCurrentText(descr);
        return;
    }
    descr.append(" ");
    // descr.append(ui->cbConnect->currentText());
    // descr.append(" ");
    if(!ui->txtUseDb->text().isEmpty())
    {
        descr.append("(");
        descr.append(ui->txtUseDb->text());
        descr.append(")");
    }
    descr.append(" on ");
    descr.append(ui->txtHost->text());
    descr.append(" ");
    descr.append(ui->txtUserId->text());
    ui->cbConnections->setCurrentText(descr);
}

void EditConnectionsDlg::cb_enable(QComboBox* box, bool bEnable)
{
    // if bEnable, all combo box items will be enabled. Otherwise only the currently selected
    // item will be enabled.
    if(bEnable)
    {
        for(int i = 0; i < box->count();i++)
            setComboBoxItemEnabled(box,i,true);
    }
    else
    {
        int ix = box->currentIndex();
        if(ix < 0)
            return;
        for(int i = 0; i < box->count();i++)
        {
            if(i != ix)
                setComboBoxItemEnabled(box,i,false);
        }
    }
}

void EditConnectionsDlg::setHelp(QString text, QString style)
{
    ui->lblHelp->setStyleSheet(style);
    ui->lblHelp->setText(text);
}

void EditConnectionsDlg::logonInBackground(QString database,QString driver, QString dsnName,QString dbType,
                                            QString connectType, QString server, QString uid,QString pwd, bool allowOk)
{
    // 2. Adjust visual indicators on the interface to denote background progress
    setCursor(Qt::WaitCursor);
    ui->lblHelp->setStyleSheet("color: blue;");
    ui->lblHelp->setText("Querying server for available databases...");
    //ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
    _lookupError.clear();

    // 3. Fire off the network query on a parallel worker thread context
    //QString database = dsn->database;

    //QString server = dsn->server;

    QFuture<LRSLT> future = QtConcurrent::run([database, driver, server, dsnName, dbType, connectType,uid, pwd,this]() {
        //QStringList databaseNames;
        LRSLT lrslt;
        _dbType = dbType;
        // Setup thread-unique name tracking to prevent cross-contamination
        threadConn = QString("bg_fetch_db_%1").arg(quintptr(QThread::currentThreadId()));
        QSqlDatabase db = QSqlDatabase::addDatabase(driver, threadConn);

        if(connectType == "ODBC")
        {
            if(dbType == "PostgreSQL")
            {
                //db.setDatabaseName(connection->connectString());
                _connstring = odbcUtil->connectString2("{" + _dsn->driverName() + "}",_dsn->server, _dsn->port,
                                                       _dsn->userId, _dsn->password(), _dsn->database );
                _connstring.append(QString("sslmode=%1;").arg(ui->cbSslMode->currentText()));
                db.setDatabaseName(_connstring);
            }
            else if(dbType != "MimerSql")
            {
                db.setDatabaseName(dsnName);

                // Limit timeout latency so the worker finishes rapidly on bad links
                db.setConnectOptions("SQL_ATTR_CONNECTION_TIMEOUT=3;SQL_ATTR_LOGIN_TIMEOUT=3");
            }
            else{
                QString connectString = odbcUtil->mimerConnectString(database,server,uid,pwd);
                db.setDatabaseName(connectString);
            }
        }
        else
        {
            if(dbType == "MimerSql")
            {
                // db.setDatabaseName(database);
                // db.setHostName(server);
                // db.setPort(1360);
                // db.setUserName(uid);
                // db.setPassword(pwd);
                // QString connStr = QString("Protocol=tcp;Node=%1;Service=%2;Database=%3")
                //                       .arg(server)
                //                       .arg(1360)
                //                       .arg(database);

                // db.setDatabaseName(connStr);
                // Build an absolute network path URI targeting the remote loopback
                // Syntax format: mimer://hostname:port/database_name
                // QString mimerUri = QString("mimer://%1:1360/%2")
                //                        .arg(server)
                //                        .arg(database);

                // db.setDatabaseName(mimerUri);// Clear out individual network setters to let the connection string take priority
                db.setDatabaseName(database);
                //db.setConnectOptions("PROTOCOL=TCP");
                db.setHostName(server);
                db.setPort(1360);

                db.setUserName(uid);
                db.setPassword(pwd); }
            else {

                db.setDatabaseName(database);
                db.setHostName(server);
                //db.setPort(1306);
                db.setUserName(uid);
                db.setPassword(pwd);
            }
        }
        bool bOpen;
        if(uid.isEmpty()) bOpen = db.open();
        else {
            bOpen =db.open(uid, pwd);
        }
        if (bOpen)
        {
            lrslt.tables = db.tables();
            QSqlQuery query(db);
            QString sqlString;
            // Pick query scheme matching active server environment
            if (dbType == "PostgreSQL") {
                sqlString = "SELECT datname FROM pg_database WHERE datistemplate = false;";
            } else if (dbType == "MySql") {
                sqlString = "SHOW DATABASES;";
            } else if (dbType == "MsSql") {
                sqlString = "SELECT name FROM sys.databases WHERE database_id > 4;";
            } else if (dbType == "MimerSql")
            {
                lrslt.databaseNames.append(database); //mimer has no way to select name so fake it!
            }

            if (!sqlString.isEmpty() && query.exec(sqlString)) {
                while (query.next()) {
                    QString name = query.value(0).toString();
                    if (name != "postgres" && name != "information_schema" && name != "mysql") {
                        lrslt.databaseNames.append(name);
                    }
                }
            }
            db.close();
        }
        else
        {
            QSqlError sqlError = db.lastError();
            _lookupError = sqlError.text();
            displayDbInfo(db);
        }
        // Clean up database link definitions prior to worker closure
        //QSqlDatabase::removeDatabase(threadConn);
        return lrslt;
    });

    // 4. Watch for completion of background thread task
    QFutureWatcher<LRSLT>* watcher = new QFutureWatcher<LRSLT>(this);

    connect(watcher, &QFutureWatcher<QStringList>::finished, this, [this, server, uid, watcher, database, dbType, allowOk]() {
        setCursor(Qt::ArrowCursor);
        LRSLT results = watcher->result();
        _available = QStringList(results.databaseNames);
        QSqlDatabase db = QSqlDatabase::database(threadConn,true);
        qDebug() << "watcher entered";
        displayDbInfo(db);

        if (!results.databaseNames.isEmpty()) {
            ui->lblHelp->setStyleSheet("color: green;");
            ui->lblHelp->setText(tr("Found %1 databases. Type to filter options.").arg(results.databaseNames.count()));
            // ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(true);

            // Clean old completers and safely update UI components on the main thread
            QCompleter* oldCompleter = ui->txtUseDb->completer();
            QCompleter* newCompleter = new QCompleter(results.databaseNames, this);
            newCompleter->setCaseSensitivity(Qt::CaseInsensitive);
            ui->txtUseDb->setText(database);

            ui->txtUseDb->setCompleter(newCompleter);
            if (oldCompleter) oldCompleter->deleteLater();

            // Automatically select the first option or drop it down for accessibility
            if(ui->txtUseDb->text().isEmpty())
                ui->txtUseDb->setText(results.databaseNames.first());
            else
            {
                if(!results.databaseNames.contains(ui->txtUseDb->text(),Qt::CaseInsensitive))
                {
                    ui->lblHelp->setStyleSheet("color:#ff8000");
                    ui->lblHelp->setText(tr("Database %1 not available").arg(ui->txtUseDb->text()));
                }
            }

            if(allowOk)
            {
                QStringList tables = db.tables();
                if(tables.contains("Parameters",Qt::CaseInsensitive))
                {
                    try {
                        if(!verifyDb(ui->txtUseDb->text(),db))
                        {
                            ui->lblHelp->setStyleSheet("color: #ff8000");
                            ui->lblHelp->setText(tr("connection OK but city name is not %1").arg(currCity->name()));
                            return;
                        }
                    }
                    catch (SQLException e){
                        ui->lblHelp->setStyleSheet("color:red");
                        ui->lblHelp->setText(e.msg);
                    }
                }
                ui->lblHelp->setStyleSheet("color: green");
                ui->lblHelp->setText(tr("The database is open on <B>%1</B> for user <B><I>%2</I></B>"
                                        " using database <B><I>%3</I></B>"
                                        "\nThere are %4 tables.")
                                         .arg(server, uid, database).arg(results.tables.count()));
                // ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(true);
                ui->btnTest->setEnabled(true);
            }
        } else {
            QString databaseName = db.databaseName();
            if(databaseName.isEmpty())
            {
                setHelp(tr("Need connection details and credentials"),"#ff8000");
                return;
            }
            DSN* dsn = nullptr;
            QMap<QString,QString> map;
            if(odbcUtil->dsnNames().contains(databaseName))
            {
                dsn = odbcUtil->getDsn(databaseName);
            }
            else
            {
                map = Connection::decodeConnectionString(databaseName);
            }

            if(dbType == "PostgreSQL")
            {

            }
            else if(dbType == "MimerSql")
            {

            }
            else
            {
                ui->lblHelp->setStyleSheet("color: red;");
                ui->lblHelp->setText("Could not fetch database listings. Verify credentials or connection state.");
            // ui->textEdit->setVisible(true);
            // ui->textEdit->setText(_lookupError);
            }
        }

        watcher->deleteLater();
    });

    watcher->setFuture(future);
}

// verify that we have connected to the correct database
bool EditConnectionsDlg::verifyDb(QString database,QSqlDatabase db)
{
    //QSqlDatabase db = QSqlDatabase::database(_testCN);
    if(_dbType == "MsSql" || _dbType == "MySql" || _dbType == "PostgreSQL" || _dbType =="MimerSql")
    {
        if(_dbType !="MimerSql")
        {
            if(!sql->useDatabase(database, _dbType, db))
                throw SQLException(tr("connection to server OK but unable to use database %1.")
                                       .arg(ui->txtUseDb->text()));
        }
        QString command;
        if(_dbType == "MySql")
            command = "Select database()";
        else if (_dbType == "PostgreSQL" || _dbType == "MimerSql")
            command = "select current_database()";
        else
            command = "Select DB_NAME()";
        QVariantList vl;
        if(sql->executeCommand(command, db, &vl))
        {
            qDebug() <<"current database: " << vl.at(0).toString();
            if(database.compare(vl.at(0).toString(),Qt::CaseInsensitive)!=0)
                throw SQLException(tr("current database(%1) is not %2").arg(database,vl.at(0).toString()) );
            return true;
        }
    }

    return false;
}