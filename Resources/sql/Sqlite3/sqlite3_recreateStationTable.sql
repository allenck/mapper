BEGIN;
CREATE TEMPORARY TABLE t1_stations (stationKey, routes, jRouteList, name, latitude, longitude,startDate,endDate,
    segmentId, segments,boardingPoints,infoKey,markerType,routeType,lastUpdate);
INSERT INTO t1_stations (stationKey, routes, jRouteList,name, latitude, longitude,startDate,endDate,
        segmentId, segments,boardingPoints,infoKey,markerType,routeType,lastUpdate)
    SELECT stationKey, routes, jRouteList,name, latitude, longitude,startDate,endDate,
        segmentId, segments,boardingPoints,infoKey,markerType,routeType,lastUpdate
    FROM Stations ;
DROP TABLE Stations;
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
  boardingPoints varchar(200) NOT NULL DEFAULT '',
  infoKey int(11) NOT NULL DEFAuLT -1,
  markerType varchar(15) default '',
  routeType int(11) NOT NULL DEFAULT -1,
  lastUpdate timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  constraint main unique (name,startDate,endDate),
  constraint stationKey UNIQUE (stationKey)
);
INSERT INTO Stations (stationKey, routes, jRouteList, name, latitude, longitude,startDate,endDate,
        segmentId, segments,boardingPoints,infoKey,markerType,routeType,lastUpdate)
    SELECT stationKey, routes, jRouteList, name, latitude, longitude,startDate,endDate,
        segmentId, segments,boardingPoints,infoKey,markerType,routeType,lastUpdate
    FROM t1_stations ;
DROP TABLE t1_stations;

COMMIT;