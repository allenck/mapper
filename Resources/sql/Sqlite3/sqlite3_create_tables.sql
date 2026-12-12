CREATE TABLE if not exists Parameters (
  key integer NOT NULL primary key asc AUTOINCREMENT,
  lat decimal(18,15) NOT NULL default (0),
  lon decimal(18,15) NOT NULL default (0),
  title varchar(50) NOT NULL,
  city varchar(50) NOT NULL,
  minDate date NOT NULL,
  maxDate date NOT NULL,
  alphaRoutes char(1) NOT NULL default ('Y'),
  abbreviationsList  varchar(200) NOT NULL DEFAULT '',
  versionString TEXT NOT NULL,
  dateFormat TEXT NOT NULL,
  lastUpdate timestamp NOT NULL DEFAULT (CURRENT_TIMESTAMP)
);

CREATE TABLE if not exists TractionTypes (
  tractionType integer NOT NULL primary key AUTOINCREMENT,
  description varchar(50) NOT NULL DEFAULT '',
  displayColor char(7) NOT NULL DEFAULT '#000000',
  routeType int(11) NOT NULL DEFAULT '0',
  icon varchar(10) NOT NULL DEFAULT '',
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE if not exists Companies (
  key integer NOT NULL primary key AUTOINCREMENT,
  mnemonic varchar(10) not null default '',
  Description nvarchar(100) NOT NULL default '',
  routePrefix varchar(10) not null default '',
  info varchar(60) not null default '',
  Url varchar(150),
  startDate date DEFAULT NULL,
  endDate date DEFAULT NULL,
  firstRoute int(11) DEFAULT NULL,
  lastRoute int(11) DEFAULT NULL,
  Selected int(1),
  lastUpdate timestamp DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE if not exists Comments (
  commentKey INTEGER primary key AUTOINCREMENT,
  tags varchar(1000) NOT NULL,
  routeList varchar(100) NOT NULL,
  date date ,
  jRouteList JSON,
  comments mediumtext NOT NULL,
  latitude decimal(15,5) NOT NULL DEFAULT '0.00000',
  longitude decimal(15,5) NOT NULL DEFAULT '0.00000',
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE if not exists Intersections (
  key integer NOT NULL primary key AUTOINCREMENT,
  Street1 varchar(50) NOT NULL,
  Street2 varchar(50) NOT NULL,
  Latitude decimal(15,13) NOT NULL,
  Longitude decimal(15,13) NOT NULL,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE if not exists altRoute (
  route integer NOT NULL primary key AUTOINCREMENT,
  routePrefix varchar(10) default '',
  routeAlpha varchar(10) NOT NULL,
  baseRoute int(11) NOT NULL DEFAULT 0,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT 'index' unique ( routePrefix, routeAlpha)
  );


CREATE TABLE if not exists Segments (
  SegmentId integer  primary key AUTOINCREMENT NOT NULL,
  Description varchar(100) NOT NULL,
  FormatOK int(1) NOT NULL DEFAULT FALSE,
  Tracks int(11) check(tracks in (1,2) )NOT NULL DEFAULT 1,
  Street varchar(60) not null default '',
  StreetId integer DEFAULT NULL,    StreetSeq integer DEFAULT 0,
  NewerName varchar(60) not null default '',
  Location varchar(30) not null default '',
  Type int(11) NOT NULL DEFAULT 0,
  StartLat decimal(15,13) NOT NULL DEFAULT 0.0,
  StartLon decimal(15,13) NOT NULL DEFAULT 0.0,
  EndLat decimal(15,13) NOT NULL DEFAULT 0.0,
  EndLon decimal(15,13) NOT NULL DEFAULT 0.0,
  Length decimal(15,5) NOT NULL DEFAULT 0,
  StartDate date NOT NULL DEFAULT '0000-00-00',
  DoubleDate date NOT NULL DEFAULT '0000-00-00',
  EndDate date NOT NULL DEFAULT '0000-00-00',
  Direction varchar(6) NOT NULL DEFAULT ' ',
  OneWay char(1) NOT NULL DEFAULT 'N',
  Points int(11) NOT NULL default 0,
  PointArray text,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  FOREIGN KEY (StreetId,StreetSeq) REFERENCES StreetDef (StreetId, Seq) ON UPDATE CASCADE
  );

CREATE TABLE if not exists LineSegment (
  Key integer NOT NULL primary key AUTOINCREMENT,
  StartLat decimal(15,13) NOT NULL,
  StartLon decimal(15,13) NOT NULL,
  EndLat decimal(15,13) NOT NULL,
  EndLon decimal(15,13) NOT NULL,
  StreetName varchar(50) NOT NULL,
  SegmentId int(11) NOT NULL,
  Sequence int(11) NOT NULL,
  Length decimal(15,5) NOT NULL DEFAULT '0.00000',
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  constraint  segment_sequence UNIQUE (SegmentId,Sequence),
  CONSTRAINT LineSegment_ibfk_1 FOREIGN KEY (SegmentId) REFERENCES Segments (SegmentId)
);

CREATE TABLE if not exists RouteName ( 
        RouteId integer NOT NULL primary key AUTOINCREMENT, 
        Name varchar(140) NOT NULL, 
        Description varchar(1000), 
        StartDate date, 
        EndDate date, 
        Stations TEXT,
        canonicalName varchar(140), 
        lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP, 
        UNIQUE (name, startDate)
);

CREATE TABLE if not exists Routes (
  Route int(11) NOT NULL,
  RouteId  int(11) NOT NULL DEFAULT -1,
  StartDate  date NOT NULL,
  EndDate date NOT NULL,
  LineKey int(11) NOT NULL,
  OneWay char(1) check(oneWay in ('Y','N',' ')) default ' ' NOT NULL,
  TrackUsage text check(TrackUsage in ('B', 'L', 'R', ' ')) default ' ' NOT NULL,
  CompanyKey int(11) NOT NULL DEFAULT 0,
  TractionType int(11) NOT NULL DEFAULT 0,
  Direction varchar(6) NOT NULL DEFAULT ' ',
  Next int(11) NOT NULL DEFAULT -1,
  Prev int(11) NOT NULL DEFAULT -1,
  NormalEnter int(11) NOT NULL DEFAULT 0,
  NormalLeave int(11) NOT NULL DEFAULT 0,
  ReverseEnter int(11) NOT NULL DEFAULT 0,
  ReverseLeave int(11) NOT NULL DEFAULT 0,
  NextR int(11) NOT NULL DEFAULT -1,
  PrevR int(11) NOT NULL DEFAULT -1,
  Sequence int(11) NOT NULL DEFAULT -1,
  ReverseSeq int(11) NOT NULL DEFAULT -1,
  LastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT pk PRIMARY key (Route,RouteId,CompanyKey,StartDate,EndDate,LineKey),
  CONSTRAINT Routes_ibfk_1 FOREIGN KEY (LineKey) REFERENCES Segments (SegmentId) ON UPDATE RESTRICT ON DELETE RESTRICT,
  CONSTRAINT Routes_ibfk_3 FOREIGN KEY (CompanyKey) REFERENCES Companies (key),
  CONSTRAINT Routes_ibfk_4 FOREIGN KEY (tractionType) REFERENCES TractionTypes (tractionType),
  CONSTRAINT Routes_ibfk_5 FOREIGN KEY (Route) REFERENCES AltRoute (route),
  CONSTRAINT Routes_ibfk_6 FOREIGN KEY (RouteId) REFERENCES RouteName (routeId)
);

CREATE TABLE if not exists RouteComments (
  route int(6) NOT NULL,
  date date NOT NULL,
  commentKey int(11) NOT NULL,
  companyKey int(11) NOT NULL,
  routeId integer NOT NULL DEFAULT -1,
  latitude decimal(15,5) NOT NULL DEFAULT '0.00000',
  longitude decimal(15,5) NOT NULL DEFAULT '0.00000',
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  constraint pk PRIMARY KEY (route,date)
);

CREATE TABLE if not exists Stations (
  stationKey integer NOT NULL primary key AUTOINCREMENT,
  routes varchar(250) NOT NULL DEFAULT '',
  jRouteList JSON,
  name varchar(75) NOT NULL,
  latitude decimal(15,13) NOT NULL DEFAULT 0.0,
  longitude decimal(15,13) NOT NULL DEFAULT 0.0,
  startDate date DEFAULT NULL,
  endDate date DEFAULT NULL,
  segmentId int(11) NOT NULL,
  segments varchar(100) NOT NULL DEFAULT '',
  infoKey int(11) NOT NULL DEFAuLT -1,
  markerType varchar(15) default '',
  routeType int(11) NOT NULL DEFAULT -1,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  constraint main unique (name,startDate,endDate),
  constraint stationKey UNIQUE (stationKey)
);

CREATE TABLE if not exists Terminals (
  Route int(11) NOT NULL,
  Name varchar(125) NOT NULL,
  StartDate date NOT NULL,
  EndDate date NOT NULL,
  StartSegment int(11) NOT NULL,
  StartWhichEnd char(1) NOT NULL,
  EndSegment int(11) NOT NULL,
  EndWhichEnd char(1) NOT NULL,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  constraint pk PRIMARY KEY (Route,Name,StartDate,EndDate)
);

CREATE TABLE IF NOT EXISTS StreetDef (
  StreetId INTEGER   AUTO_INCREMENT ,
  Street varchar(50) NOT NULL DEFAULT '' ,
  Location varchar(30),
  StartDate date NOT NULL DEFAULT '2050-01-01',
  EndDate date,
  StartLatLng text,
  EndLatLng text,
  Length decimal(15,5) NOT NULL DEFAULT 0,
  Bounds text,
  Segments text,
  Comment text,
  Seq INT NOT NULL DEFAULT 1,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY(StreetId, Seq),
  UNIQUE (Street, StartDate)
);


analyze;
