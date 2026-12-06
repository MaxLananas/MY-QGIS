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

#include "qgsdemterraingenerator.h"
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

QGSTEST_MAIN( TestQgsDemTerrainGenerator )
#include "testqgsdemterraingenerator.moc"
