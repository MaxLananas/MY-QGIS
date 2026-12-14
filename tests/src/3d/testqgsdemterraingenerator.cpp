/***************************************************************************
  testqgsdemterraingenerator.cpp
  -------------------------------------
  Date                 : December 2026
  Copyright            : (C) 2026 by MaxLananas
 ***************************************************************************/
/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <memory>

#include "qgscoordinatereferencesystem.h"
#include "qgscoordinatetransformcontext.h"
#include "qgsdemterraingenerator.h"
#include "qgsrasterlayer.h"
#include "qgsrectangle.h"
#include "qgstest.h"

#include <QString>

using namespace Qt::StringLiterals;

class TestQgsDemTerrainGenerator : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsDemTerrainGenerator()
      : QgsTest( u"DEM Terrain Generator"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();
    void resolutionClampsToUsableMinimum();
    void invalidWhenExtentDoesNotOverlapLayer();
    void cloneCopiesConfiguration();
};

void TestQgsDemTerrainGenerator::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsDemTerrainGenerator::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsDemTerrainGenerator::resolutionClampsToUsableMinimum()
{
  QgsDemTerrainGenerator generator;
  QCOMPARE( generator.resolution(), 16 );

  generator.setResolution( 4 );
  QCOMPARE( generator.resolution(), 4 );

  // a single sample per side would divide by zero when building the tile grid
  generator.setResolution( 1 );
  QCOMPARE( generator.resolution(), 2 );

  generator.setResolution( 0 );
  QCOMPARE( generator.resolution(), 2 );

  generator.setResolution( -5 );
  QCOMPARE( generator.resolution(), 2 );
}

void TestQgsDemTerrainGenerator::invalidWhenExtentDoesNotOverlapLayer()
{
  QgsRasterLayer layer( QString( TEST_DATA_DIR ) + u"/3d/dtm.tif"_s, u"dtm"_s );
  QVERIFY( layer.isValid() );
  QVERIFY( layer.crs().isValid() );

  QgsDemTerrainGenerator generator;
  generator.setLayer( &layer );
  generator.setCrs( layer.crs(), QgsCoordinateTransformContext() );

  // an extent far away from the DEM cannot produce a usable tiling scheme
  generator.setExtent( QgsRectangle( 1e7, 1e7, 1e7 + 1000, 1e7 + 1000 ) );
  QVERIFY( !generator.isValid() );

  // the layer's own extent overlaps the data and is valid
  generator.setExtent( layer.extent() );
  QVERIFY( generator.isValid() );

  // a generator without a layer stays invalid
  QgsDemTerrainGenerator noLayer;
  noLayer.setCrs( layer.crs(), QgsCoordinateTransformContext() );
  QVERIFY( !noLayer.isValid() );
}

void TestQgsDemTerrainGenerator::cloneCopiesConfiguration()
{
  QgsRasterLayer layer( QString( TEST_DATA_DIR ) + u"/3d/dtm.tif"_s, u"dtm"_s );
  QVERIFY( layer.isValid() );

  QgsDemTerrainGenerator generator;
  generator.setLayer( &layer );
  generator.setCrs( layer.crs(), QgsCoordinateTransformContext() );
  generator.setExtent( layer.extent() );
  generator.setResolution( 8 );
  generator.setSkirtHeight( 42.f );
  QVERIFY( generator.isValid() );

  std::unique_ptr<QgsTerrainGenerator> clone( generator.clone() );
  QVERIFY( clone );
  QCOMPARE( clone->type(), QgsTerrainGenerator::Dem );
  QVERIFY( clone->isValid() );
  QCOMPARE( clone->rootChunkExtent(), generator.rootChunkExtent() );

  auto *demClone = dynamic_cast<QgsDemTerrainGenerator *>( clone.get() );
  QVERIFY( demClone );
  QCOMPARE( demClone->resolution(), 8 );
}

QGSTEST_MAIN( TestQgsDemTerrainGenerator )
#include "testqgsdemterraingenerator.moc"
