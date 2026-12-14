/***************************************************************************
  testqgsraycastresult.cpp
  ------------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgsapplication.h"
#include "qgsraycasthit.h"
#include "qgsraycastresult.h"
#include "qgstest.h"
#include "qgsvectorlayer.h"

#include <QString>

using namespace Qt::StringLiterals;

class TestQgsRayCastResult : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsRayCastResult()
      : QgsTest( u"Ray Cast Result Tests"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void emptyResult();
    void addAndQueryHits();
    void emptyAndNullHitsAreIgnored();
    void appendedHits();
    void terrainOnlyResults();
    void deletedLayerResultsAreHidden();

  private:
    static QgsRayCastHit makeHit( double distance );
    static QgsVectorLayer *makeLayer( const QString &name );
};

QgsRayCastHit TestQgsRayCastResult::makeHit( double distance )
{
  QgsRayCastHit hit;
  hit.setDistance( distance );
  hit.setMapCoordinates( QgsVector3D( distance, distance, distance ) );
  return hit;
}

QgsVectorLayer *TestQgsRayCastResult::makeLayer( const QString &name )
{
  return new QgsVectorLayer( u"Point"_s, name, u"memory"_s );
}

void TestQgsRayCastResult::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsRayCastResult::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsRayCastResult::emptyResult()
{
  const QgsRayCastResult results;
  QVERIFY( results.isEmpty() );
  QVERIFY( !results.hasLayerHits() );
  QVERIFY( !results.hasTerrainHits() );
  QVERIFY( results.layers().isEmpty() );
  QVERIFY( results.layerHits( nullptr ).isEmpty() );
  QVERIFY( results.terrainHits().isEmpty() );
  QVERIFY( results.allHits().isEmpty() );
}

void TestQgsRayCastResult::addAndQueryHits()
{
  QgsVectorLayer *layerA = makeLayer( u"a"_s );
  QgsVectorLayer *layerB = makeLayer( u"b"_s );
  QVERIFY( layerA->isValid() );
  QVERIFY( layerB->isValid() );

  QgsRayCastResult results;
  results.addLayerHits( layerA, { makeHit( 1 ), makeHit( 2 ) } );
  results.addLayerHits( layerB, { makeHit( 3 ) } );
  results.addTerrainHits( { makeHit( 4 ) } );

  QVERIFY( !results.isEmpty() );
  QVERIFY( results.hasLayerHits() );
  QVERIFY( results.hasTerrainHits() );
  QCOMPARE( results.layers().size(), 2 );
  QVERIFY( results.layers().contains( layerA ) );
  QVERIFY( results.layers().contains( layerB ) );
  QCOMPARE( results.layerHits( layerA ).size(), 2 );
  QCOMPARE( results.layerHits( layerB ).size(), 1 );
  QCOMPARE( results.terrainHits().size(), 1 );
  QCOMPARE( results.allHits().size(), 4 );

  delete layerA;
  delete layerB;
}

void TestQgsRayCastResult::emptyAndNullHitsAreIgnored()
{
  QgsVectorLayer *layer = makeLayer( u"a"_s );
  QVERIFY( layer->isValid() );

  QgsRayCastResult results;

  results.addLayerHits( layer, {} );
  QVERIFY( results.isEmpty() );
  QVERIFY( !results.hasLayerHits() );
  QVERIFY( results.layers().isEmpty() );
  QVERIFY( results.layerHits( layer ).isEmpty() );
  QVERIFY( results.allHits().isEmpty() );

  results.addLayerHits( nullptr, { makeHit( 1 ) } );
  QVERIFY( results.isEmpty() );
  QVERIFY( results.layers().isEmpty() );
  QVERIFY( results.allHits().isEmpty() );

  // an empty addition must neither register nor erase existing hits
  results.addLayerHits( layer, { makeHit( 2 ) } );
  results.addLayerHits( layer, {} );
  QVERIFY( results.hasLayerHits() );
  QCOMPARE( results.layerHits( layer ).size(), 1 );

  delete layer;
}

void TestQgsRayCastResult::appendedHits()
{
  QgsVectorLayer *layer = makeLayer( u"a"_s );
  QVERIFY( layer->isValid() );

  QgsRayCastResult results;
  results.addLayerHits( layer, { makeHit( 1 ) } );
  results.addLayerHits( layer, { makeHit( 2 ), makeHit( 3 ) } );

  QCOMPARE( results.layers().size(), 1 );
  QCOMPARE( results.layerHits( layer ).size(), 3 );
  QCOMPARE( results.allHits().size(), 3 );

  delete layer;
}

void TestQgsRayCastResult::terrainOnlyResults()
{
  QgsRayCastResult results;
  results.addTerrainHits( { makeHit( 1 ) } );

  QVERIFY( !results.isEmpty() );
  QVERIFY( !results.hasLayerHits() );
  QVERIFY( results.layers().isEmpty() );
  QCOMPARE( results.allHits().size(), 1 );
}

void TestQgsRayCastResult::deletedLayerResultsAreHidden()
{
  QgsVectorLayer *layerA = makeLayer( u"a"_s );
  QgsVectorLayer *layerB = makeLayer( u"b"_s );
  QVERIFY( layerA->isValid() );
  QVERIFY( layerB->isValid() );

  QgsRayCastResult results;
  results.addLayerHits( layerA, { makeHit( 1 ) } );
  results.addLayerHits( layerB, { makeHit( 2 ) } );
  results.addTerrainHits( { makeHit( 3 ) } );
  QCOMPARE( results.layers().size(), 2 );

  delete layerA;

  QCOMPARE( results.layers().size(), 1 );
  QVERIFY( results.layers().contains( layerB ) );
  QVERIFY( results.hasLayerHits() );
  QVERIFY( !results.isEmpty() );
  QVERIFY( results.layerHits( layerA ).isEmpty() );
  QCOMPARE( results.layerHits( layerB ).size(), 1 );
  QCOMPARE( results.allHits().size(), 2 );

  delete layerB;

  QVERIFY( results.layers().isEmpty() );
  QVERIFY( !results.hasLayerHits() );
  QVERIFY( !results.isEmpty() );
  QVERIFY( results.hasTerrainHits() );
  QCOMPARE( results.allHits().size(), 1 );
  QCOMPARE( results.terrainHits().size(), 1 );
}

QGSTEST_MAIN( TestQgsRayCastResult )
#include "testqgsraycastresult.moc"
