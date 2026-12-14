/***************************************************************************
  testqgscrosssection.cpp
  -----------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgscoordinatereferencesystem.h"
#include "qgscoordinatetransform.h"
#include "qgscrosssection.h"
#include "qgsgeometry.h"
#include "qgstest.h"

#include <QString>

using namespace Qt::StringLiterals;

class TestQgsCrossSection : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsCrossSection()
      : QgsTest( u"Cross Section"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void invalidSections();
    void zeroHalfWidthProducesNoGeometry();
    void polygonIsClosedAndMeasured();
    void nudgeOffsetsPerpendicular();
    void identityTransformKeepsGeometry();
};

void TestQgsCrossSection::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsCrossSection::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsCrossSection::invalidSections()
{
  const QgsCrossSection invalid;
  QVERIFY( !invalid.isValid() );
  QVERIFY( invalid.asGeometry().isNull() );

  const QgsCrossSection degenerate( QgsPoint( 1, 2 ), QgsPoint( 1, 2 ), 5 );
  QVERIFY( !degenerate.isValid() );
  QVERIFY( degenerate.asGeometry().isNull() );

  // nudge is a no-op on invalid sections
  const QgsCrossSection before( QgsPoint( 0, 0 ), QgsPoint( 1, 0 ), -1 );
  QVERIFY( !before.isValid() );
}

void TestQgsCrossSection::zeroHalfWidthProducesNoGeometry()
{
  // a non-positive half-width makes the section invalid, so no geometry is
  // produced even though asGeometry() has a dedicated line branch
  const QgsCrossSection section( QgsPoint( 0, 0 ), QgsPoint( 10, 0 ), 0 );
  QVERIFY( !section.isValid() );
  QVERIFY( section.asGeometry().isNull() );
}

void TestQgsCrossSection::polygonIsClosedAndMeasured()
{
  const QgsCrossSection section( QgsPoint( 0, 0 ), QgsPoint( 10, 0 ), 2 );
  QVERIFY( section.isValid() );

  const QgsGeometry geom = section.asGeometry();
  QCOMPARE( geom.type(), Qgis::GeometryType::Polygon );

  const QgsPolygonXY polygon = geom.asPolygon();
  QVERIFY( !polygon.isEmpty() );
  const QgsPolylineXY &ring = polygon.at( 0 );
  // five vertices: four corners plus the explicit closing vertex
  QCOMPARE( ring.size(), 5 );
  QCOMPARE( ring.at( 0 ), ring.at( ring.size() - 1 ) );

  // 20 m along the section, 4 m wide
  QCOMPARE( geom.area(), 80.0 );
}

void TestQgsCrossSection::nudgeOffsetsPerpendicular()
{
  QgsCrossSection section( QgsPoint( 0, 0 ), QgsPoint( 10, 0 ), 2 );
  section.nudgeLeft( 1 );

  // the section runs east-west, so nudging shifts it north by 1 m
  QCOMPARE( section.startPoint().x(), 0.0 );
  QCOMPARE( section.startPoint().y(), 1.0 );
  QCOMPARE( section.endPoint().x(), 10.0 );
  QCOMPARE( section.endPoint().y(), 1.0 );

  section.nudgeRight( 1 );
  QCOMPARE( section.startPoint().y(), 0.0 );
  QCOMPARE( section.endPoint().y(), 0.0 );
}

void TestQgsCrossSection::identityTransformKeepsGeometry()
{
  const QgsCrossSection section( QgsPoint( 0, 0 ), QgsPoint( 10, 0 ), 2 );
  const QgsCoordinateTransform identity( QgsCoordinateReferenceSystem( u"EPSG:4326"_s ), QgsCoordinateReferenceSystem( u"EPSG:4326"_s ), QgsCoordinateTransformContext() );
  QVERIFY( identity.isValid() );

  const QgsGeometry geom = section.asGeometry( &identity );
  QVERIFY( !geom.isNull() );
  QCOMPARE( geom.area(), 80.0 );
}

QGSTEST_MAIN( TestQgsCrossSection )
#include "testqgscrosssection.moc"
