/***************************************************************************
  testqgsglobeutils.cpp
  ---------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgsglobeutils_p.h"
#include "qgstest.h"

#include <QString>

using namespace Qt::StringLiterals;

class TestQgsGlobeUtils : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsGlobeUtils()
      : QgsTest( u"Globe Utils"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void nodeIdToLonLatRectCoversExpectedArea();
    void findSmallestContainingExtent();
    void findSmallestContainingExtentStaysWithinMaxLevel();
};

void TestQgsGlobeUtils::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsGlobeUtils::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsGlobeUtils::nodeIdToLonLatRectCoversExpectedArea()
{
  // level 0 covers the whole globe
  const QgsRectangle world = QgsGlobeUtils::nodeIdToLonLatRect( QgsChunkNodeId( 0, 0, 0 ) );
  QCOMPARE( world, QgsRectangle( -180, -90, 180, 90 ) );

  // level 1 splits it into western and eastern hemispheres
  const QgsRectangle west = QgsGlobeUtils::nodeIdToLonLatRect( QgsChunkNodeId( 1, 0, 0 ) );
  QCOMPARE( west, QgsRectangle( -180, -90, 0, 90 ) );
  const QgsRectangle east = QgsGlobeUtils::nodeIdToLonLatRect( QgsChunkNodeId( 1, 1, 0 ) );
  QCOMPARE( east, QgsRectangle( 0, -90, 180, 90 ) );

  // from level 2 onwards a traditional quadtree is used
  const QgsRectangle child = QgsGlobeUtils::nodeIdToLonLatRect( QgsChunkNodeId( 2, 1, 1 ) );
  QCOMPARE( child, QgsRectangle( -90, 0, 0, 90 ) );
}

void TestQgsGlobeUtils::findSmallestContainingExtent()
{
  const QgsRectangle extent( 10, 40, 12, 42 );
  const QgsChunkNodeId id = QgsGlobeUtils::findSmallestIdContainingExtent( extent );

  QVERIFY( id.d > 0 );
  QVERIFY( QgsGlobeUtils::nodeIdToLonLatRect( id ).contains( extent ) );

  // none of the children of the result contains the extent, otherwise the
  // search would have descended one level further
  if ( id.d < QgsGlobeUtils::MAX_LEVEL )
  {
    const QList<QgsChunkNodeId> children = id.d == 0 ? QList<QgsChunkNodeId> { QgsChunkNodeId( 1, 0, 0 ), QgsChunkNodeId( 1, 1, 0 ) }
                                                     : QList<QgsChunkNodeId> {
                                                         QgsChunkNodeId( id.d + 1, id.x * 2, id.y * 2 ),
                                                         QgsChunkNodeId( id.d + 1, id.x * 2 + 1, id.y * 2 ),
                                                         QgsChunkNodeId( id.d + 1, id.x * 2, id.y * 2 + 1 ),
                                                         QgsChunkNodeId( id.d + 1, id.x * 2 + 1, id.y * 2 + 1 )
                                                       };
    for ( const QgsChunkNodeId &child : children )
      QVERIFY( !QgsGlobeUtils::nodeIdToLonLatRect( child ).contains( extent ) );
  }

  // invalid extents stay at the root
  QCOMPARE( QgsGlobeUtils::findSmallestIdContainingExtent( QgsRectangle() ), QgsChunkNodeId( 0, 0, 0 ) );
}

void TestQgsGlobeUtils::findSmallestContainingExtentStaysWithinMaxLevel()
{
  // a near-degenerate extent would otherwise descend until the signed node
  // coordinates overflow
  const QgsRectangle pinpoint( 0.0, 0.0, 1e-12, 1e-12 );
  const QgsChunkNodeId id = QgsGlobeUtils::findSmallestIdContainingExtent( pinpoint );

  QVERIFY( id.d <= QgsGlobeUtils::MAX_LEVEL );
  QVERIFY( QgsGlobeUtils::nodeIdToLonLatRect( id ).contains( pinpoint ) );
}

QGSTEST_MAIN( TestQgsGlobeUtils )
#include "testqgsglobeutils.moc"
